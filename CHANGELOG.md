# Changelog

## Unreleased

- Added an opt-in [Vela Engine tab](engine/README.md#live-tab) for trusted local test pages on Linux. It supports clicks, back, forward and reload. Regular tabs still use Qt WebEngine.

- Updated the new tab page with a full-color lighthouse, a sunset skyline and blue reflections on the water.

- Added `vela --help` and `vela -h`. Both work without a display or a user profile.
- Added separate [browser](ROADMAP.md) and [engine](engine/ROADMAP.md) roadmaps and English contributor documentation.

## 0.1.0-beta.1

First Linux desktop beta, built from source. Run `vela --version` to identify a build. There is no automatic updater.

- The new tab page includes a lighthouse illustration, clear and submit controls, and a narrow layout. A line marks the active tab and a separate outline shows keyboard focus.
- Search sleeping tabs, pin pages and manage bookmarks and history.
- Darken light websites, export pages as Markdown, filter requests with EasyList and EasyPrivacy, and optionally send Global Privacy Control.

### Known limitations

Extension support is partial. Only use extensions you trust. DRM, codecs and sign-in flows may vary by system and website. The DNS test verifies the start of a TLS handshake, not a complete DNS lookup. There has been no independent security audit or comparative memory benchmark. Keep backups of important data.
