/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

//! Headless persistent Servo WebView helper for Vela live engine tabs.
//!
//! Communicates with the host exclusively via NDJSON lines on stdin/stdout.
//! All diagnostics go to stderr.

mod protocol;

use std::cell::{Cell, RefCell};
use std::io::{self, BufRead, Cursor};
use std::rc::Rc;
use std::sync::{Arc, Condvar, Mutex};
use std::thread;
use std::time::Duration;

use crossbeam_channel::{Receiver, bounded};
use dpi::PhysicalSize;
use euclid::Scale;
use image::{DynamicImage, ImageFormat, RgbaImage};
use servo::{
    AllowOrDenyRequest, Code, ConsoleLogLevel, CreateNewWebViewRequest, DeviceIntPoint,
    DeviceIntRect, DeviceIntSize, DevicePoint, EventLoopWaker, InputEvent, Key, KeyState,
    KeyboardEvent, LoadStatus, Location, Modifiers, MouseButton, MouseButtonAction,
    MouseButtonEvent, MouseMoveEvent, NamedKey, NavigationRequest, Opts, PermissionRequest,
    Preferences, RenderingContext, ScreenGeometry, ServoBuilder, ServoDelegate, ServoError,
    SoftwareRenderingContext, WebResourceLoad, WebResourceResponse, WebView, WebViewBuilder,
    WebViewDelegate, WebViewPoint, WheelDelta, WheelEvent, WheelMode,
};
use url::Url;

use crate::protocol::{
    DEFAULT_VIEWPORT_HEIGHT, DEFAULT_VIEWPORT_WIDTH, HostCommand, KeyInput, ProtocolWriter,
    encode_base64, is_loopback_url, parse_command_line, parse_loopback_url,
};

const EVENT_LOOP_WAIT_MS: u64 = 10;

enum StdinMessage {
    Command(HostCommand),
    Error(String),
    Eof,
}

#[derive(Default)]
struct WakerState {
    woken: Mutex<bool>,
    condvar: Condvar,
}

#[derive(Clone, Default)]
struct HeadlessWaker {
    state: Arc<WakerState>,
}

impl HeadlessWaker {
    fn wait_timeout(&self, timeout: Duration) {
        let Ok(mut woken) = self.state.woken.lock() else {
            return;
        };
        if *woken {
            *woken = false;
            return;
        }
        if let Ok((mut guard, _)) = self.state.condvar.wait_timeout(woken, timeout) {
            *guard = false;
        }
    }
}

impl EventLoopWaker for HeadlessWaker {
    fn clone_box(&self) -> Box<dyn EventLoopWaker> {
        Box::new(self.clone())
    }

    fn wake(&self) {
        if let Ok(mut woken) = self.state.woken.lock() {
            *woken = true;
            self.state.condvar.notify_all();
        }
    }
}

struct VelaTabServoDelegate {
    writer: ProtocolWriter,
}

impl ServoDelegate for VelaTabServoDelegate {
    fn request_devtools_connection(&self, request: AllowOrDenyRequest) {
        request.deny();
    }

    fn notify_error(&self, error: ServoError) {
        self.writer.emit_error(&format!("servo error: {error:?}"));
    }

    fn show_console_message(&self, level: ConsoleLogLevel, message: String) {
        log::log!(level.into(), "{message}");
        eprintln!("[vela-tab console] {message}");
    }
}

struct VelaTabState {
    rendering_context: Rc<SoftwareRenderingContext>,
    writer: ProtocolWriter,
    needs_repaint: Cell<bool>,
    closed: Cell<bool>,
    current_url: RefCell<String>,
    last_emitted_state: RefCell<Option<(String, String)>>,
}

impl VelaTabState {
    fn new(rendering_context: Rc<SoftwareRenderingContext>, writer: ProtocolWriter) -> Self {
        Self {
            rendering_context,
            writer,
            needs_repaint: Cell::new(false),
            closed: Cell::new(false),
            current_url: RefCell::new(String::new()),
            last_emitted_state: RefCell::new(None),
        }
    }

    fn take_needs_repaint(&self) -> bool {
        self.needs_repaint.replace(false)
    }

    fn request_repaint(&self) {
        self.needs_repaint.set(true);
    }

    fn is_closed(&self) -> bool {
        self.closed.get()
    }

    fn set_pending_url(&self, url: &Url) {
        *self.current_url.borrow_mut() = url.as_str().to_owned();
    }

    fn emit_state_from_webview(&self, webview: &WebView, force: bool) {
        let url = webview
            .url()
            .map(|u| u.to_string())
            .unwrap_or_else(|| self.current_url.borrow().clone());
        let title = webview.page_title().unwrap_or_default();

        *self.current_url.borrow_mut() = url.clone();

        let should_emit = if force {
            true
        } else {
            self.last_emitted_state.borrow().as_ref() != Some(&(url.clone(), title.clone()))
        };

        if should_emit {
            *self.last_emitted_state.borrow_mut() = Some((url.clone(), title.clone()));
            self.writer.emit_state(&url, &title);
        }
    }
}

impl WebViewDelegate for VelaTabState {
    fn screen_geometry(&self, _webview: WebView) -> Option<ScreenGeometry> {
        let size = self.rendering_context.size();
        let int_size = DeviceIntSize::new(size.width as i32, size.height as i32);
        Some(ScreenGeometry {
            size: int_size,
            available_size: int_size,
            window_rect: DeviceIntRect::from_origin_and_size(DeviceIntPoint::new(0, 0), int_size),
        })
    }

    fn notify_url_changed(&self, webview: WebView, url: Url) {
        *self.current_url.borrow_mut() = url.to_string();
        self.emit_state_from_webview(&webview, false);
    }

    fn notify_page_title_changed(&self, webview: WebView, _title: Option<String>) {
        self.emit_state_from_webview(&webview, false);
    }

    fn notify_history_changed(&self, webview: WebView, _entries: Vec<Url>, _current: usize) {
        self.emit_state_from_webview(&webview, false);
    }

    fn notify_load_status_changed(&self, webview: WebView, status: LoadStatus) {
        if matches!(status, LoadStatus::Complete | LoadStatus::Stopped) {
            self.emit_state_from_webview(&webview, true);
            self.request_repaint();
        }
    }

    fn notify_new_frame_ready(&self, _webview: WebView) {
        self.request_repaint();
    }

    fn notify_closed(&self, _webview: WebView) {
        self.closed.set(true);
    }

    fn notify_crashed(&self, _webview: WebView, reason: String, backtrace: Option<String>) {
        if let Some(bt) = backtrace {
            eprintln!("[vela-tab crash] {reason}\n{bt}");
        } else {
            eprintln!("[vela-tab crash] {reason}");
        }
        self.writer
            .emit_error(&format!("webview crashed: {reason}"));
    }

    fn request_navigation(&self, _webview: WebView, navigation_request: NavigationRequest) {
        if is_loopback_url(&navigation_request.url) {
            navigation_request.allow();
        } else {
            let blocked_url = navigation_request.url.clone();
            navigation_request.deny();
            self.writer
                .emit_error(&format!("blocked non-loopback navigation: {blocked_url}"));
        }
    }

    fn load_web_resource(&self, _webview: WebView, load: WebResourceLoad) {
        let url = load.request().url.as_url().clone();
        if !is_loopback_url(&url) {
            eprintln!("[vela-tab] blocked non-loopback subresource: {url}");
            load.intercept(WebResourceResponse::new(url)).cancel();
        }
    }

    fn request_create_new(&self, _parent_webview: WebView, _request: CreateNewWebViewRequest) {
        // Single-tab helper: dropping the request denies auxiliary WebView creation.
    }

    fn request_permission(&self, _webview: WebView, request: PermissionRequest) {
        request.deny();
    }

    fn show_console_message(&self, _webview: WebView, level: ConsoleLogLevel, message: String) {
        log::log!(level.into(), "{message}");
        eprintln!("[vela-tab console] {message}");
    }
}

fn spawn_stdin_reader(waker: HeadlessWaker) -> Receiver<StdinMessage> {
    let (sender, receiver) = bounded(256);
    let _ = thread::Builder::new()
        .name("vela-tab-stdin".to_owned())
        .spawn(move || {
            let stdin = io::stdin();
            let mut reader = stdin.lock();
            let mut line = String::new();

            loop {
                line.clear();
                match reader.read_line(&mut line) {
                    Ok(0) => {
                        let _ = sender.send(StdinMessage::Eof);
                        waker.wake();
                        break;
                    },
                    Ok(_) => match parse_command_line(&line) {
                        Ok(Some(cmd)) => {
                            let is_close = matches!(cmd, HostCommand::Close);
                            if sender.send(StdinMessage::Command(cmd)).is_err() {
                                break;
                            }
                            waker.wake();
                            if is_close {
                                break;
                            }
                        },
                        Ok(None) => {},
                        Err(err) => {
                            if sender.send(StdinMessage::Error(err)).is_err() {
                                break;
                            }
                            waker.wake();
                        },
                    },
                    Err(err) => {
                        let _ = sender.send(StdinMessage::Error(format!(
                            "failed to read stdin command: {err}"
                        )));
                        let _ = sender.send(StdinMessage::Eof);
                        waker.wake();
                        break;
                    },
                }
            }
        });
    receiver
}

fn code_for_char(ch: char) -> Code {
    match ch {
        'a' | 'A' => Code::KeyA,
        'b' | 'B' => Code::KeyB,
        'c' | 'C' => Code::KeyC,
        'd' | 'D' => Code::KeyD,
        'e' | 'E' => Code::KeyE,
        'f' | 'F' => Code::KeyF,
        'g' | 'G' => Code::KeyG,
        'h' | 'H' => Code::KeyH,
        'i' | 'I' => Code::KeyI,
        'j' | 'J' => Code::KeyJ,
        'k' | 'K' => Code::KeyK,
        'l' | 'L' => Code::KeyL,
        'm' | 'M' => Code::KeyM,
        'n' | 'N' => Code::KeyN,
        'o' | 'O' => Code::KeyO,
        'p' | 'P' => Code::KeyP,
        'q' | 'Q' => Code::KeyQ,
        'r' | 'R' => Code::KeyR,
        's' | 'S' => Code::KeyS,
        't' | 'T' => Code::KeyT,
        'u' | 'U' => Code::KeyU,
        'v' | 'V' => Code::KeyV,
        'w' | 'W' => Code::KeyW,
        'x' | 'X' => Code::KeyX,
        'y' | 'Y' => Code::KeyY,
        'z' | 'Z' => Code::KeyZ,
        '0' | ')' => Code::Digit0,
        '1' | '!' => Code::Digit1,
        '2' | '@' => Code::Digit2,
        '3' | '#' => Code::Digit3,
        '4' | '$' => Code::Digit4,
        '5' | '%' => Code::Digit5,
        '6' | '^' => Code::Digit6,
        '7' | '&' => Code::Digit7,
        '8' | '*' => Code::Digit8,
        '9' | '(' => Code::Digit9,
        ' ' => Code::Space,
        '-' | '_' => Code::Minus,
        '=' | '+' => Code::Equal,
        '[' | '{' => Code::BracketLeft,
        ']' | '}' => Code::BracketRight,
        '\\' | '|' => Code::Backslash,
        ';' | ':' => Code::Semicolon,
        '\'' | '"' => Code::Quote,
        '`' | '~' => Code::Backquote,
        ',' | '<' => Code::Comma,
        '.' | '>' => Code::Period,
        '/' | '?' => Code::Slash,
        _ => Code::Unidentified,
    }
}

fn key_input_to_servo(key: KeyInput) -> (Key, Code) {
    match key {
        KeyInput::Character(ch) => (Key::Character(ch.to_string()), code_for_char(ch)),
        KeyInput::Enter => (Key::Named(NamedKey::Enter), Code::Enter),
        KeyInput::Backspace => (Key::Named(NamedKey::Backspace), Code::Backspace),
        KeyInput::Delete => (Key::Named(NamedKey::Delete), Code::Delete),
        KeyInput::ArrowLeft => (Key::Named(NamedKey::ArrowLeft), Code::ArrowLeft),
        KeyInput::ArrowRight => (Key::Named(NamedKey::ArrowRight), Code::ArrowRight),
        KeyInput::ArrowUp => (Key::Named(NamedKey::ArrowUp), Code::ArrowUp),
        KeyInput::ArrowDown => (Key::Named(NamedKey::ArrowDown), Code::ArrowDown),
        KeyInput::Home => (Key::Named(NamedKey::Home), Code::Home),
        KeyInput::End => (Key::Named(NamedKey::End), Code::End),
    }
}

fn encode_png_base64(image: RgbaImage) -> Result<String, String> {
    let mut png_bytes = Vec::new();
    DynamicImage::ImageRgba8(image)
        .write_to(&mut Cursor::new(&mut png_bytes), ImageFormat::Png)
        .map_err(|err| err.to_string())?;
    Ok(encode_base64(&png_bytes))
}

fn paint_and_emit_frame(
    webview: &WebView,
    rendering_context: &SoftwareRenderingContext,
    writer: &ProtocolWriter,
) {
    if let Err(err) = rendering_context.make_current() {
        writer.emit_error(&format!("failed to make rendering context current: {err:?}"));
        return;
    }

    webview.paint();

    let size = rendering_context.size();
    if size.width == 0 || size.height == 0 {
        rendering_context.present();
        return;
    }

    let rect = DeviceIntRect::from_origin_and_size(
        DeviceIntPoint::new(0, 0),
        DeviceIntSize::new(size.width as i32, size.height as i32),
    );
    let image = rendering_context.read_to_image(rect);
    rendering_context.present();

    let Some(image) = image else {
        writer.emit_error("failed to read rendered frame from software rendering context");
        return;
    };

    match encode_png_base64(image) {
        Ok(png_b64) => writer.emit_frame(&png_b64),
        Err(err) => writer.emit_error(&format!("failed to encode PNG frame: {err}")),
    }
}

fn main() {
    let writer = ProtocolWriter::new();

    if let Err(err) = rustls::crypto::aws_lc_rs::default_provider().install_default() {
        writer.emit_error(&format!("failed to install crypto provider: {err:?}"));
        std::process::exit(1);
    }

    let initial_size = PhysicalSize::new(DEFAULT_VIEWPORT_WIDTH, DEFAULT_VIEWPORT_HEIGHT);
    let rendering_context = match SoftwareRenderingContext::new(initial_size) {
        Ok(ctx) => Rc::new(ctx),
        Err(err) => {
            writer.emit_error(&format!(
                "failed to create SoftwareRenderingContext: {err:?}"
            ));
            std::process::exit(1);
        },
    };

    let waker = HeadlessWaker::default();
    let stdin_rx = spawn_stdin_reader(waker.clone());

    let mut opts = Opts::default();
    opts.hard_fail = false;
    opts.multiprocess = false;

    let mut preferences = Preferences::default();
    preferences.devtools_server_enabled = false;

    let servo = ServoBuilder::default()
        .opts(opts)
        .preferences(preferences)
        .event_loop_waker(Box::new(waker.clone()))
        .build();
    servo.setup_logging();
    servo.set_delegate(Rc::new(VelaTabServoDelegate {
        writer: writer.clone(),
    }));

    let state = Rc::new(VelaTabState::new(rendering_context.clone(), writer.clone()));
    let mut webview: Option<WebView> = None;

    'main_loop: loop {
        // Keep pumping Servo even during a continuous stream of input.
        for msg in stdin_rx.try_iter().take(64) {
            match msg {
                StdinMessage::Error(message) => {
                    writer.emit_error(&message);
                },
                StdinMessage::Eof => {
                    break 'main_loop;
                },
                StdinMessage::Command(cmd) => match cmd {
                    HostCommand::Close => {
                        break 'main_loop;
                    },
                    HostCommand::Load(raw_url) => match parse_loopback_url(&raw_url) {
                        Ok(url) => {
                            state.set_pending_url(&url);
                            if let Some(active) = webview.as_ref() {
                                active.load(url);
                            } else {
                                let created =
                                    WebViewBuilder::new(&servo, rendering_context.clone())
                                        .url(url)
                                        .hidpi_scale_factor(Scale::new(1.0))
                                        .delegate(state.clone())
                                        .build();
                                created.show();
                                created.set_focused(true);
                                webview = Some(created);
                            }
                        },
                        Err(err) => {
                            writer.emit_error(&err);
                        },
                    },
                    HostCommand::Back => {
                        if let Some(active) = webview.as_ref() {
                            if active.can_go_back() {
                                active.go_back(1);
                            }
                        } else {
                            writer.emit_error("cannot go back before loading a page");
                        }
                    },
                    HostCommand::Forward => {
                        if let Some(active) = webview.as_ref() {
                            if active.can_go_forward() {
                                active.go_forward(1);
                            }
                        } else {
                            writer.emit_error("cannot go forward before loading a page");
                        }
                    },
                    HostCommand::Reload => {
                        if let Some(active) = webview.as_ref() {
                            active.reload();
                        } else {
                            writer.emit_error("cannot reload before loading a page");
                        }
                    },
                    HostCommand::Resize { width, height } => {
                        let new_size = PhysicalSize::new(width, height);
                        if let Some(active) = webview.as_ref() {
                            active.resize(new_size);
                        } else {
                            rendering_context.resize(new_size);
                        }
                    },
                    HostCommand::Click { x, y } => {
                        if let Some(active) = webview.as_ref() {
                            let point = WebViewPoint::Device(DevicePoint::new(x, y));
                            active.notify_input_event(InputEvent::MouseMove(MouseMoveEvent::new(
                                point,
                            )));
                            active.notify_input_event(InputEvent::MouseButton(
                                MouseButtonEvent::new(
                                    MouseButtonAction::Down,
                                    MouseButton::Primary,
                                    point,
                                ),
                            ));
                            active.notify_input_event(InputEvent::MouseButton(
                                MouseButtonEvent::new(
                                    MouseButtonAction::Up,
                                    MouseButton::Primary,
                                    point,
                                ),
                            ));
                        } else {
                            writer.emit_error("cannot click before loading a page");
                        }
                    },
                    HostCommand::Wheel { x, y, dx, dy } => {
                        if let Some(active) = webview.as_ref() {
                            // Protocol uses DOM WheelEvent pixel deltas (+y scrolls down, +x scrolls right),
                            // whereas Servo's WheelDelta uses +y for scrolling up and +x for scrolling left.
                            let delta = WheelDelta {
                                x: -dx,
                                y: -dy,
                                z: 0.0,
                                mode: WheelMode::DeltaPixel,
                            };
                            let point = WebViewPoint::Device(DevicePoint::new(x, y));
                            active.notify_input_event(InputEvent::Wheel(WheelEvent::new(
                                delta,
                                point,
                                Modifiers::empty(),
                            )));
                        } else {
                            writer.emit_error("cannot scroll before loading a page");
                        }
                    },
                    HostCommand::Key { key, shift } => {
                        if let Some(active) = webview.as_ref() {
                            let (logical_key, code) = key_input_to_servo(key);
                            let modifiers = if shift {
                                Modifiers::SHIFT
                            } else {
                                Modifiers::empty()
                            };
                            active.notify_input_event(InputEvent::Keyboard(
                                KeyboardEvent::new_without_event(
                                    KeyState::Down,
                                    logical_key.clone(),
                                    code,
                                    Location::Standard,
                                    modifiers,
                                    false,
                                    false,
                                ),
                            ));
                            active.notify_input_event(InputEvent::Keyboard(
                                KeyboardEvent::new_without_event(
                                    KeyState::Up,
                                    logical_key,
                                    code,
                                    Location::Standard,
                                    modifiers,
                                    false,
                                    false,
                                ),
                            ));
                        } else {
                            writer.emit_error("cannot send key before loading a page");
                        }
                    },
                },
            }
        }

        servo.spin_event_loop();

        if state.take_needs_repaint()
            && let Some(active) = webview.as_ref()
        {
            paint_and_emit_frame(active, &rendering_context, &writer);
        }

        if state.is_closed() {
            break 'main_loop;
        }

        waker.wait_timeout(Duration::from_millis(EVENT_LOOP_WAIT_MS));
    }

    // Drop WebView and Servo before the SoftwareRenderingContext so all GL/WebRender
    // resources are torn down while the context is still alive.
    drop(webview);
    drop(state);
    drop(servo);
    let _ = rendering_context.make_current();
    drop(rendering_context);
}
