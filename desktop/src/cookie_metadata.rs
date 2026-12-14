use rusqlite::{Connection, OpenFlags};
use std::{
    ffi::{c_char, c_void, CStr, CString},
    time::Duration,
};

// Read metadata only; Chromium owns all mutations. Never select cookie values.
fn rows(db: &Connection, host: &str) -> rusqlite::Result<Vec<serde_json::Value>> {
    let mut stmt = db.prepare(
        "SELECT host_key,name,path,is_secure,is_httponly FROM cookies
 WHERE host_key IN (?1, '.' || ?1) AND top_frame_site_key='' AND is_persistent=1
 AND expires_utc > (unixepoch()+11644473600)*1000000",
    )?;
    let result = stmt.query_map([host], |r| {
        Ok(serde_json::json!([
            r.get::<_, String>(0)?,
            r.get::<_, String>(1)?,
            r.get::<_, String>(2)?,
            r.get::<_, bool>(3)?,
            r.get::<_, bool>(4)?
        ]))
    })?;
    result.collect()
}
#[no_mangle]
unsafe extern "C" fn cookie_metadata(
    path: *const c_char,
    host: *const c_char,
    ctx: *mut c_void,
    emit: extern "C" fn(*mut c_void, *const c_char),
) -> bool {
    let (Ok(path), Ok(host)) = (CStr::from_ptr(path).to_str(), CStr::from_ptr(host).to_str())
    else {
        return false;
    };
    let Ok(db) = Connection::open_with_flags(
        path,
        OpenFlags::SQLITE_OPEN_READ_ONLY | OpenFlags::SQLITE_OPEN_NO_MUTEX,
    ) else {
        return false;
    };
    if db.busy_timeout(Duration::from_millis(40)).is_err() {
        return false;
    }
    let Ok(data) = rows(&db, host) else {
        return false;
    };
    let Ok(json) = CString::new(serde_json::Value::Array(data).to_string()) else {
        return false;
    };
    emit(ctx, json.as_ptr());
    true
}
#[test]
fn exact_domain_unpartitioned_persistent_only() {
    let db = Connection::open_in_memory().unwrap();
    db.execute_batch("CREATE TABLE cookies(host_key,name,path,is_secure,is_httponly,top_frame_site_key,is_persistent,expires_utc);").unwrap();
    for (host, part, persistent, expiry) in [
        ("a.test", "", 1, 20_000_000_000_000_000i64),
        (".a.test", "", 1, i64::MAX),
        ("b.a.test", "", 1, i64::MAX),
        ("a.test", "x", 1, i64::MAX),
        ("a.test", "", 0, i64::MAX),
        ("a.test", "", 1, 1),
    ] {
        db.execute(
            "INSERT INTO cookies VALUES (?1,'fixture','/',0,1,?2,?3,?4)",
            (host, part, persistent, expiry),
        )
        .unwrap();
    }
    assert_eq!(rows(&db, "a.test").unwrap().len(), 2);
    assert!(rows(&db, "test").unwrap().is_empty());
}
