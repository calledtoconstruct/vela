use std::process::Command;

#[test]
fn informational_flags_work_without_a_profile_or_display() {
    for (flag, expected) in [
        ("--help", "--private"),
        ("-h", "vela agent --help"),
        ("--version", env!("CARGO_PKG_VERSION")),
        ("-V", "Qt WebEngine"),
    ] {
        let output = Command::new(env!("CARGO_BIN_EXE_vela"))
            .env_clear()
            .arg(flag)
            .output()
            .unwrap();
        assert!(output.status.success(), "{flag}: {output:?}");
        assert!(String::from_utf8_lossy(&output.stdout).contains(expected));
    }
}
