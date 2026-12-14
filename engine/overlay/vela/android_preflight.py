"""Read-only Android ARM64 checks for mach on Linux (Python 3.11+, rustup)."""

import argparse
import os
import platform
import shutil
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TARGET = "aarch64-linux-android"


def property_value(path, key):
    try:
        if path.is_file():
            for line in path.read_text(encoding="utf-8").splitlines():
                name, sep, value = line.partition("=")
                if sep and name.strip() == key:
                    return value.strip().strip('"')
    except (OSError, UnicodeError) as error:
        print(error)
    return ""


def executable(path):
    return path.is_file() and os.access(path, os.X_OK)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, help="Check this directory instead of ANDROID_SDK_ROOT")
    args = parser.parse_args()
    missing = []

    def check(ok, label):
        print("OK:" if ok else "MISSING:", label)
        if not ok:
            missing.append(label)

    # Both Gradle modules compile against 37.2; CI's setup step only preloads 34.
    versions = ROOT / "support/android/apk/gradle/libs.versions.toml"
    api = tomllib.loads(versions.read_text())["versions"]["android-sdk-min"]
    print(f"Android ARM64: {TARGET}, minSdk {api}, compileSdk 37.2")
    sdk = args.sdk or os.getenv("ANDROID_SDK_ROOT")
    if sdk and Path(sdk).is_dir():
        check((Path(sdk) / "platforms/android-37.2/android.jar").is_file(), "SDK android-37.2")
        check(executable(Path(sdk) / "build-tools/36.0.0/aapt2"), "Build Tools 36.0.0 (README)")
    else:
        check(False, f"SDK: {sdk or 'ANDROID_SDK_ROOT is not set'}")

    # python/servo/platform/build_target.py checks Pkg.Revision, not the directory name.
    ndk = os.getenv("ANDROID_NDK_ROOT")
    if ndk:
        root = Path(ndk)
        revision = property_value(root / "source.properties", "Pkg.Revision")
        check(revision.startswith("29."), f"NDK r29 (detected: {revision or 'unknown version'})")
        check(executable(root / "ndk-build"), "ndk-build")
        tools = root / "toolchains/llvm/prebuilt/linux-x86_64/bin"
        check(executable(tools / f"{TARGET}{api}-clang"), f"Clang ARM64 API {api}")
    else:
        check(False, "ANDROID_NDK_ROOT (NDK r29, e.g. 29.0.14206865)")

    home = os.getenv("JAVA_HOME")
    javac = shutil.which("javac")
    jdk = Path(home) if home else Path(javac).resolve().parents[1] if javac else None
    java = property_value(jdk / "release", "JAVA_VERSION") if jdk else ""
    major = java.partition(".")[0]
    check(jdk and executable(jdk / "bin/javac") and executable(jdk / "bin/java")
          and major.isdigit() and int(major) >= 17, f"JDK >= 17 (CI: 17, local: {java or '?'})")

    channel = tomllib.loads((ROOT / "rust-toolchain.toml").read_text())["toolchain"]["channel"]
    rustup = Path(os.getenv("RUSTUP_HOME") or Path.home() / ".rustup")
    rust = rustup / "toolchains" / f"{channel}-{platform.machine()}-unknown-linux-gnu"
    check(executable(rust / "bin/rustc"), f"Rust {channel}")
    check(any((rust / "lib/rustlib" / TARGET / "lib").glob("libstd-*.rlib")), f"rust-std {TARGET}")
    print("NOT READY" if missing else "OK: all checked components are available")
    return int(bool(missing))


if __name__ == "__main__":
    raise SystemExit(main())
