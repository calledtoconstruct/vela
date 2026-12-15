# Vela roadmap

[Desktop beta](README.md) · [Engine milestones](engine/ROADMAP.md) · [How to contribute](CONTRIBUTING.md)

These are development priorities, not release dates. Desktop and mobile work run in parallel. Each milestone below includes a way to tell when it is ready.

## Available in the Linux beta

- Restore a session, search unloaded tabs and load a page on selection.
- Pin tabs, manage bookmarks and history, and export a page as Markdown.
- Filter requests with bundled EasyList and EasyPrivacy rules, opt into Global Privacy Control and darken light websites.
- Use a subset of extension APIs. Compatibility varies by extension.

## In development

| Work | Current state | Next checkpoint |
| --- | --- | --- |
| Vela Engine | [Experimental tab](engine/README.md#live-tab) with local navigation, manual restart, wheel scrolling and basic form input | Verify touch scrolling and field focus without accidental link activation. |
| Mobile | Android ARM64 toolchain checks and narrow desktop rendering tests | Build an APK and exercise navigation, text input and tab switching on a device. |
| Desktop reliability | Automated builds and local GUI tests | Reproduce restore, navigation and extension behavior on a clean installation with a published compatibility matrix. |

## Planned

- **Performance on older hardware.** Publish cold startup time, memory use and idle CPU for the same pages and restored sessions on the same machine. Include hardware, software versions and raw measurements.
- **Desktop and mobile sync.** Start with bookmarks. Define encryption, key recovery and deletion semantics before exchanging personal data. Test two-way edits, offline changes and conflicts across isolated profiles.
- **Dark mode on both platforms.** Test bright pages, sites with their own dark themes, forms, images and per-site exceptions. Check text contrast on each platform.
- **Extension compatibility.** Track supported APIs, permissions and known failures against reproducible fixtures. Keep unsupported extensions clearly identified.
- **Interface polish.** Validate keyboard navigation, focus, touch targets, text scaling and responsive layouts after each feature settles.

A successful desktop build does not count as a mobile release or an engine integration test. Update this page when a change ships and link to the evidence in its pull request.
