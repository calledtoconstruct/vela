# Vela Engine roadmap

[Build and test](README.md) · [Browser roadmap](../ROADMAP.md)

The current milestone is a standalone engine. The desktop beta will continue to use Qt WebEngine while the experimental path is being validated. These milestones describe acceptance criteria, not release dates.

## Working in the standalone shell

- Subresource filtering with bundled EasyList and EasyPrivacy rules, including redirects.
- Cross-site beacon controls that can be tested independently of list filtering.
- Opt-in Global Privacy Control for HTTP requests, windows and workers.
- Rendering checks at two viewport sizes and a toolchain check for Android ARM64.

## Next: two parallel targets

### Experimental desktop tab

Open a local test page in a Vela tab backed by Vela Engine. Verify the renderer identity, URL, title, back, forward, reload and close behavior. Show a visible failure if the engine stops. A silent fallback to Qt does not count as a pass.

### Android ARM64

Verify the required toolchain, build an APK and launch it on a physical device. Test touch scrolling, keyboard input, rotation, navigation and returning from the background. Record the device, Android version and engine revision.

## Before broader use

| Area | Evidence required |
| --- | --- |
| Web compatibility | Repeatable tests for forms, layout, JavaScript, media and storage, with unsupported cases listed. |
| Privacy | Verify redirect handling, origin boundaries, permissions, private storage and deletion across restarts. |
| Site appearance | Check contrast, images and forms on light pages and preserve sites that already supply a dark theme. |
| Performance | Compare startup, idle CPU, memory and scrolling with the same pages and hardware. Report regressions as well as improvements. |
| Upstream maintenance | Apply the patch and overlay to a fresh pinned checkout, review upstream security changes and rerun the engine suite before updating the pin. |

A change to the default renderer requires an explicit decision after these checks. A successful build alone is insufficient.
