# Testing Vela Desktop

Run these commands from `desktop/` on Linux. GUI tests use a separate Sway compositor, D-Bus, `grim`, `wtype`, `at-spi2-core` and system Python with `python-gobject` and `python-pillow`. Install `desktop-file-utils` for launcher validation. Paths assume Arch Linux. Never run these tests as root or against a personal profile.

```sh
set -e
cargo fmt --check
cargo test --locked
cargo build --release --locked
desktop-file-validate vela.desktop
target/release/vela --version
mkdir -p ../port
for t in quick network tabsearch find pins night markdown styles history addons; do
  /usr/bin/python3 tests/headless.py /usr/bin/python3 "tests/release_$t.py" "$PWD/target/release/vela"
done
/usr/bin/python3 tests/headless.py /usr/bin/python3 tests/release_bar.py "$PWD/target/release/vela" "$PWD/../port/home-"
/usr/bin/python3 tests/headless.py /usr/bin/python3 tests/release_bar.py "$PWD/target/release/vela" "$PWD/../port/empty-" empty
```

## What to check

Run `/usr/bin/python3 tests/headless.py /usr/bin/python3 tests/release_touch.py "$PWD/target/release/vela"` from `desktop/` to compare desktop and touch layouts. The test resizes the window to simulate reduced space, navigates between two local pages, goes back and opens a tab. It does not emulate a physical touchscreen or launch a virtual keyboard.

- **Isolation:** Confirm `HEADLESS-1`, a successful exit code and the expected assertions. Opening a window alone does not count as a pass.
- **New tab:** The test uses a loopback server. Clearing the input and pressing Escape must not send requests. Submitting the test address must load `/read`.
- **Network:** Check Global Privacy Control, pausing filters and the start of a TLS handshake after restart. The handshake alone does not prove DNS resolution.
- **Markdown:** Check cancellation, Unicode preservation, dynamic text and exclusion of private fields.
- **Extensions:** The sample extension tests selected APIs, not the entire Chrome Web Store.

Compare the 420, 760, 799, 800 and 1280 px screenshots and the short window. Check the search field, lighthouse, layout transition and active tab outline. Never publish personal bookmarks or profile data.

The desktop workflow builds the app and runs Rust tests. Run GUI checks separately. For the standalone renderer, follow the [Vela Engine test guide](../engine/README.md#verify-the-engine).
