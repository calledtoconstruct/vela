/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

use std::path::PathBuf;

use adblock::lists::{FilterSet, ParseOptions, RuleTypes};

fn main() {
    let mut rules = FilterSet::new(false);
    for path in [
        "../../vela/filters/easylist.txt",
        "../../vela/filters/easyprivacy.txt",
    ] {
        println!("cargo:rerun-if-changed={path}");
        let source = std::fs::read_to_string(path).expect("missing Vela filters");
        assert!(
            source.starts_with("[Adblock Plus") && source.lines().count() > 10000,
            "invalid {path}"
        );
        rules.add_filter_list(
            source,
            ParseOptions {
                rule_types: RuleTypes::NetworkOnly,
                ..Default::default()
            },
        );
    }
    let engine = adblock::Engine::new_with_filter_set(rules);
    let out = PathBuf::from(std::env::var_os("OUT_DIR").unwrap());
    std::fs::write(out.join("vela-network.dat"), engine.serialize()).unwrap();
}
