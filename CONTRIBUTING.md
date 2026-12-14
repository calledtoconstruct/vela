# Contributing to Vela

Use English for documentation, code comments, UI text, diagnostics, issues, commits and pull requests. Keep upstream licenses, names and third-party data intact.

Start a focused branch from the latest `main` and submit a pull request. For a bug fix, include a case that fails on the previous version.

| Area | Start here | Verification |
| --- | --- | --- |
| Linux browser | `desktop/src/main.rs`, `desktop/qt.cpp` | [Desktop tests](docs/TESTING.md) |
| UI and accessibility | `desktop/*.hpp`, `desktop/tests/` | Check wide and narrow windows, keyboard focus and the resulting state after each action. |
| Vela Engine | `engine/servo.patch`, `engine/overlay/` | [Build and test against the pinned Servo revision](engine/README.md) |

## Before opening a pull request

1. Review `git status`, `git diff --check` and the staged diff. Exclude local paths, private URLs, browser profiles, credentials and build directories.
2. In `desktop/`, run `cargo fmt --check`, `cargo test --locked` and `cargo build --release --locked`. For UI changes, run the relevant isolated GUI test. For engine changes, run both positive and negative checks against the engine binary.
3. Describe the user-visible change, what you tested and what remains unverified. Use synthetic data. Report sensitive problems according to [SECURITY.md](SECURITY.md).

## Merging

Review the diff against `main`. Check that CI passed for the latest PR commit and resolve outstanding review requests. Repeat verification after code changes. Do not bypass required checks. After merging, verify the resulting commit on `main`.
