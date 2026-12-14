# Vela Engine

Vela Engine is an experimental browser engine based on [Servo at `de9da00dea`](https://github.com/servo/servo/tree/de9da00dea77dee45444a07f1091dc27a291379a). It runs in a standalone shell. The [Linux beta](../README.md) still uses Qt WebEngine for every tab.

[Engine roadmap](ROADMAP.md) · [Desktop roadmap](../ROADMAP.md) · [MPL 2.0](LICENSE)

## What changes in the engine

- **Network filtering:** The build compiles EasyList and EasyPrivacy into a network index. The HTTP loader checks subresources before service workers and CORS preflights, including redirect targets. Top-level documents skip this filter.
- **Beacon control:** A separate policy blocks cross-site `sendBeacon` requests by default. EasyPrivacy also includes `*$ping,third-party`, so turning off only the beacon policy may still block the request.
- **Global Privacy Control:** An opt-in preference controls the `Sec-GPC` request header and the JavaScript signal in windows and workers.

## Build on Linux

`servo.patch` modifies upstream files. `overlay/` holds new source files and tests. The build reuses the [bundled filter lists](../desktop/filters/NOTICE.md) without a second download.

Install the [Servo build dependencies](https://book.servo.org/building/building.html). Start at the root of the Vela repository. Use a fresh sibling directory named `vela-engine-lab` so you do not overwrite an existing checkout.

```sh
set -e
repo=$PWD
git clone --filter=blob:none --no-checkout https://github.com/servo/servo.git ../vela-engine-lab
cd ../vela-engine-lab
git checkout --detach de9da00dea77dee45444a07f1091dc27a291379a
git apply --check "$repo/engine/servo.patch" && git apply "$repo/engine/servo.patch"
cp -R "$repo/engine/overlay/." .
cp "$repo/desktop/filters/easylist.txt" "$repo/desktop/filters/easyprivacy.txt" vela/filters/
CARGO_PROFILE_DEV_DEBUG=0 CARGO_INCREMENTAL=0 cargo build --locked -p servoshell --bin servoshell -j3
```

## Verify the engine

From `vela-engine-lab`, use Python 3 and ImageMagick (`magick`) to run the tests against `target/debug/servoshell`:

```sh
for suite in filters beacons gpc render; do
  python3 "vela/test_$suite.py" || exit 1
done
```

| Test | Expected result |
| --- | --- |
| `filters` | The server receives the control script but not the blocked scripts or the blocked redirect target. Disabling the filter restores all requests. |
| `beacons` | Same-site beacons and the control fetch work. Cross-site beacons reach the test server only when both blocking mechanisms are off. |
| `gpc` | The HTTP header and JavaScript values agree with the selected preference in the page and worker. |
| `render` | The 960 × 480 and 390 × 480 outputs match the expected responsive layout at the sampled pixels. |

## Runtime preferences

Pass `--pref=name=value` to `servoshell`. These are engine flags, not options for the desktop beta.

| Preference | Default |
| --- | --- |
| `vela_network_filters` | `true` |
| `vela_block_cross_site_beacons` | `true` |
| `vela_global_privacy_control` | `false` |

## Android readiness

Run `python3 vela/android_preflight.py --help` with Python 3.11 or later. Run it without arguments to inspect the local SDK, NDK, JDK and Rust target. A missing dependency results in a nonzero exit code. This check does not build an APK. A narrow desktop render is not an Android device test.
