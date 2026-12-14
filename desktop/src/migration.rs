use super::*;
use rusqlite::{Connection, OpenFlags};
use serde_json::json;
use std::{collections::HashSet, path::Path};
#[derive(Default)]
struct Preview {
    marks: Vec<String>,
    history: Vec<String>,
    font: Option<u64>,
    engine: Option<usize>,
    zoom: Option<u64>,
}
thread_local! {static PREVIEW:RefCell<Option<Preview>>=const{RefCell::new(None)};}
fn read_json(path: &Path) -> Result<Value, String> {
    if !path.is_file()
        || path.is_symlink()
        || path.metadata().map_or(true, |m| m.len() > 64 * 1024 * 1024)
    {
        return Err("Missing, linked or oversized profile file".into());
    }
    serde_json::from_slice(&fs::read(path).map_err(|_| "Cannot read profile file")?)
        .map_err(|_| "Invalid profile JSON".into())
}
fn unique(items: &mut Vec<String>, current: &[String]) {
    let mut seen: HashSet<String> = current.iter().cloned().collect();
    items.retain(|s| {
        s.len() <= 8192 && !s.chars().any(char::is_control) && web(s) && seen.insert(s.clone())
    });
}
fn rows(path: &Path, query: &str) -> Result<Vec<String>, String> {
    if !path.is_file() || path.is_symlink() {
        return Err("History database not found. Select a browser profile folder.".into());
    }
    let db = Connection::open_with_flags(
        path,
        OpenFlags::SQLITE_OPEN_READ_ONLY | OpenFlags::SQLITE_OPEN_NO_MUTEX,
    )
    .map_err(|_| "Cannot open history read-only")?;
    db.execute_batch("PRAGMA trusted_schema=OFF; PRAGMA query_only=ON;")
        .map_err(|_| "Unable to restrict history access")?;
    let mut stmt = db
        .prepare(query)
        .map_err(|_| "History unavailable. Close the source browser and try again.")?;
    let rows = stmt
        .query_map([], |r| r.get::<_, String>(0))
        .map_err(|_| "Unsupported history format")?;
    rows.collect::<Result<Vec<_>, _>>()
        .map_err(|_| "Cannot read history. Close the source browser and retry.".into())
}
fn inspect(path: &Path, flags: i32, b: &Browser) -> Result<Preview, String> {
    let mut p = Preview::default();
    let fx = path.join("places.sqlite").is_file();
    if flags & 1 != 0 {
        if fx {
            p.marks=rows(&path.join("places.sqlite"),"SELECT p.url FROM moz_places p JOIN moz_bookmarks b ON p.id=b.fk WHERE b.type=1 ORDER BY b.dateAdded DESC LIMIT 50000")?
        } else {
            let j = read_json(&path.join("Bookmarks"))?;
            let mut stack: Vec<_> = j["roots"]
                .as_object()
                .ok_or("Missing bookmark roots")?
                .values()
                .collect();
            while let Some(n) = stack.pop() {
                if let Some(u) = n["url"].as_str() {
                    p.marks.push(u.into())
                }
                if let Some(v) = n["children"].as_array() {
                    stack.extend(v.iter().rev())
                }
            }
        }
        unique(&mut p.marks, &b.marks);
    }
    if flags & 2 != 0 {
        p.history = if fx {
            rows(&path.join("places.sqlite"),"SELECT url FROM moz_places WHERE last_visit_date>0 AND hidden=0 ORDER BY last_visit_date DESC LIMIT 50000")?
        } else {
            rows(&path.join("History"),"SELECT url FROM urls WHERE last_visit_time>0 AND hidden=0 ORDER BY last_visit_time DESC LIMIT 50000")?
        };
        unique(&mut p.history, &b.history);
    }
    if flags & 4 != 0 && !fx {
        let j = read_json(&path.join("Preferences"))?;
        p.font = j
            .pointer("/webkit/webprefs/default_font_size")
            .and_then(Value::as_u64)
            .filter(|n| (9..=32).contains(n));
        let zoom = j
            .pointer("/partition/default_zoom_level")
            .and_then(Value::as_object)
            .and_then(|o| {
                if o.len() == 1 {
                    o.values().next()
                } else {
                    None
                }
            })
            .or_else(|| j.get("default_zoom_level"));
        p.zoom = zoom
            .and_then(Value::as_f64)
            .map(|n| (100. * 1.2f64.powf(n)).round() as u64)
            .filter(|n| (50..=200).contains(n));
        if let Some(host) = j
            .pointer("/default_search_provider_data/template_url_data/url")
            .and_then(Value::as_str)
            .and_then(|s| Url::parse(s).ok())
            .and_then(|u| u.host_str().map(str::to_owned))
        {
            p.engine = ENGINES.iter().position(|(_, url)| {
                Url::parse(url)
                    .ok()
                    .and_then(|x| x.host_str().map(str::to_owned))
                    == Some(host.clone())
            })
        }
    }
    Ok(p)
}
fn store(dir: &Path, key: &str, v: &[String]) -> Result<(), String> {
    let tmp = dir.join(format!(".import-{}-{key}", std::process::id()));
    let bytes = serde_json::to_vec(v).map_err(|_| "Invalid data")?;
    fs::write(&tmp, bytes)
        .and_then(|_| fs::rename(tmp, dir.join(key)))
        .map_err(|_| "Could not save library".into())
}
fn commit(p: Preview, b: &mut Browser) -> Result<Value, String> {
    let _guard = b.history_lock().map_err(|_| "History is busy")?;
    b.refresh_history().map_err(|_| "Cannot read history")?;
    let stamp = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .map_err(|_| "Clock error")?
        .as_nanos();
    let backup = b.dir.join(format!("before-import-{stamp}"));
    fs::create_dir(&backup).map_err(|_| "Could not create backup")?;
    let mut m = p.marks;
    let mut h = p.history;
    unique(&mut m, &b.marks);
    unique(&mut h, &b.history);
    let counts = (m.len(), h.len());
    let mut changes = Vec::new();
    if !m.is_empty() {
        let mut list = b.marks.clone();
        list.extend(m);
        changes.push(("marks", list))
    }
    if !h.is_empty() {
        let mut list = b.history.clone();
        list.extend(h);
        changes.push(("history", list))
    }
    if let Some(e) = p.engine {
        changes.push(("engine", vec![ENGINES[e].0.into()]))
    }
    for (key, _) in &changes {
        let orig = b.dir.join(key);
        if orig.exists() {
            fs::copy(orig, backup.join(key)).map_err(|_| "Could not back up library")?;
        }
    }
    for (n, (key, data)) in changes.iter().enumerate() {
        if store(&b.dir, key, data).is_err() {
            for (k, _) in &changes[..n] {
                let old = backup.join(k);
                let target = b.dir.join(k);
                let restore = if old.exists() {
                    fs::copy(old, target).map(|_| ())
                } else {
                    fs::remove_file(target)
                };
                if restore.is_err() {
                    return Err("Rollback incomplete. Check the before-import folder.".into());
                }
            }
            return Err("Import failed. Library restored.".into());
        }
    }
    for (k, v) in changes {
        match k {
            "marks" => b.marks = v,
            "history" => b.history = v,
            _ => {}
        }
    }
    if let Some(e) = p.engine {
        b.engine = e;
    }
    Ok(json!({"marks":counts.0,"history":counts.1,"engine":p.engine,"font":p.font,"zoom":p.zoom}))
}
fn request(op: i32, flags: i32, path: &str) -> Result<Value, String> {
    APP.with(|app|{let mut b=app.borrow_mut();if b.private{return Err("Import is unavailable in private windows".into())}PREVIEW.with(|cell|{let mut state=cell.borrow_mut();let old=state.take();match op{
 1=>{b.refresh_history().map_err(|_|"Cannot read history")?;let p=inspect(Path::new(path),flags,&b)?;let result=json!({"marks":p.marks.len(),"history":p.history.len(),"font":p.font,"zoom":p.zoom,"engine":p.engine});*state=Some(p);Ok(result)},
 2=>commit(old.ok_or("Preview first")?,&mut b),_=>Ok(Value::Null)}})})
}
#[no_mangle]
pub unsafe extern "C" fn migration(
    op: i32,
    flags: i32,
    path: *const c_char,
    out: *mut c_char,
    len: usize,
) {
    let path = CStr::from_ptr(path).to_string_lossy();
    let result = request(op, flags, &path)
        .unwrap_or_else(|e| json!({"error":e}))
        .to_string();
    if result.len() < len {
        std::ptr::copy_nonoverlapping(result.as_ptr(), out.cast(), result.len());
        *out.add(result.len()) = 0;
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    struct Temp(PathBuf);
    impl Drop for Temp {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }
    fn fixture() -> Temp {
        let p = std::env::temp_dir().join(format!(
            "vela-test-{}-{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        fs::create_dir(&p).unwrap();
        Temp(p)
    }
    #[test]
    fn chromium() {
        let root = fixture();
        let p = &root.0;
        let dir = p.join("vela");
        fs::create_dir(&dir).unwrap();
        let mut b = Browser {
            dir,
            marks: vec!["https://kept.test/".into()],
            history: vec!["https://recent.test".into()],
            ..Default::default()
        };
        b.save("marks", &b.marks);
        b.save("history", &b.history);
        fs::write(p.join("Bookmarks"),json!({"roots":{"a":{"children":[{"url":"https://added.test/"},{"url":"file:///private"},{"url":"https://kept.test/"},{"url":"https://added.test/"}]}}}).to_string()).unwrap();
        fs::write(p.join("Preferences"),json!({"webkit":{"webprefs":{"default_font_size":18}},"partition":{"default_zoom_level":{"x":1}},"default_search_provider_data":{"template_url_data":{"url":"https://search.brave.com/search?q={searchTerms}"}}}).to_string()).unwrap();
        Connection::open(p.join("History")).unwrap().execute_batch("create table urls(url text,last_visit_time int,hidden int);insert into urls values ('https://b.org',1,0),('https://a.org',2,0),('https://recent.test',4,0),('https://h.org',9,1),('javascript:foo',5,0);").unwrap();
        let before = fs::read(p.join("History")).unwrap();
        let x = inspect(p, 7, &b).unwrap();
        assert_eq!(x.font, Some(18));
        assert_eq!(x.zoom, Some(120));
        assert_eq!(x.engine, Some(1));
        assert_eq!(x.marks.len(), 1);
        assert_eq!(x.history, vec!["https://a.org", "https://b.org"]);
        assert_eq!(b.history.len(), 1);
        commit(x, &mut b).unwrap();
        assert_eq!(b.marks.len(), 2);
        assert_eq!(b.history.len(), 3);
        assert_eq!(b.history[0], "https://recent.test");
        assert_eq!(before, fs::read(p.join("History")).unwrap());
        let again = inspect(p, 3, &b).unwrap();
        assert!(again.history.is_empty() && again.marks.is_empty());
        let bak = fs::read_dir(&b.dir)
            .unwrap()
            .flatten()
            .find(|f| f.path().is_dir())
            .unwrap()
            .path();
        assert_eq!(
            fs::read_to_string(bak.join("marks")).unwrap(),
            r#"["https://kept.test/"]"#
        );
    }
    #[test]
    fn firefox() {
        let root = fixture();
        let p = &root.0;
        let b = Browser::default();
        Connection::open(p.join("places.sqlite")).unwrap().execute_batch("CREATE TABLE moz_places(id,url,last_visit_date,hidden);CREATE TABLE moz_bookmarks(fk,type,dateAdded);INSERT INTO moz_places VALUES(1,'https://docs.test/',1,0),(2,'https://books.test/',0,0);INSERT INTO moz_bookmarks VALUES(2,1,1);").unwrap();
        let x = inspect(p, 3, &b).unwrap();
        assert_eq!(x.marks, vec!["https://books.test/"]);
        assert_eq!(x.history, vec!["https://docs.test/"]);
        assert!(inspect(p, 2, &b).unwrap().marks.is_empty());
    }
    #[test]
    fn bad_input() {
        let root = fixture();
        let b = Browser::default();
        fs::write(root.0.join("Bookmarks"), "{bad").unwrap();
        assert!(inspect(&root.0, 1, &b).is_err());
        assert!(inspect(&root.0, 2, &b).is_err());
        assert!(request(2, 0, "").is_err());
    }
}
