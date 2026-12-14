/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

use std::sync::LazyLock;

use adblock::Engine;
use net_traits::request::{Destination, Initiator, Origin, Request};

// Only the compiled network index ships in the engine, shared by all tabs.
static FILTERS: LazyLock<Engine> = LazyLock::new(|| {
    let mut engine = Engine::default();
    engine
        .deserialize(include_bytes!(concat!(
            env!("OUT_DIR"),
            "/vela-network.dat"
        )))
        .expect("invalid embedded Vela network index");
    engine
});

pub(crate) fn blocks(request: &Request) -> bool {
    let kind = match request.destination {
        Destination::Document => return false,
        Destination::Frame | Destination::IFrame => "subdocument",
        Destination::Script
        | Destination::Worker
        | Destination::ServiceWorker
        | Destination::SharedWorker
        | Destination::AudioWorklet
        | Destination::PaintWorklet => "script",
        Destination::Image => "image",
        Destination::Font => "font",
        Destination::Style => "stylesheet",
        Destination::Audio | Destination::Video | Destination::Track => "media",
        Destination::Object | Destination::Embed => "object",
        Destination::Report => "csp_report",
        Destination::None if request.initiator == Initiator::Beacon => "beacon",
        Destination::None => "xmlhttprequest",
        _ => "other",
    };
    let source = match &request.origin {
        Origin::Origin(origin) if !request.origin.is_opaque() => {
            origin.ascii_serialization().to_string()
        },
        _ => String::new(),
    };
    let url = request.current_url();
    adblock::request::Request::new(url.as_str(), &source, kind, request.method.as_str())
        .is_ok_and(|query| FILTERS.check_network_request(&query).should_block())
}
