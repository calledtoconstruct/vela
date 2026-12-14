use super::{Browser, APP};
use std::{
    collections::HashSet,
    ffi::{c_char, CStr, CString},
    fs, io,
    os::unix::fs::OpenOptionsExt,
};
impl Browser {
    pub(super) fn history_lock(&self) -> io::Result<fs::File> {
        if self.private {
            return Err(io::ErrorKind::PermissionDenied.into());
        }
        let lock = fs::OpenOptions::new()
            .create(true)
            .truncate(false)
            .read(true)
            .write(true)
            .mode(0o600)
            .open(self.dir.join("history.lock"))?;
        lock.try_lock().map_err(io::Error::other)?;
        Ok(lock)
    }
    pub(super) fn refresh_history(&mut self) -> io::Result<()> {
        self.history.clear();
        if self.private {
            return Ok(());
        }
        match fs::read(self.dir.join("history")) {
            Ok(data) => self.history = serde_json::from_slice(&data)?,
            Err(e) if e.kind() == io::ErrorKind::NotFound => (),
            Err(e) => return Err(e),
        };
        Ok(())
    }
    fn edit_history(
        &mut self,
        durable: bool,
        change: impl FnOnce(&mut Vec<String>),
    ) -> io::Result<()> {
        let _lock = self.history_lock()?;
        self.refresh_history()?;
        let mut updated = std::mem::take(&mut self.history);
        change(&mut updated);
        let tmp = self
            .dir
            .join(format!(".history-{}.tmp", std::process::id()));
        let mut file = fs::OpenOptions::new()
            .write(true)
            .create_new(true)
            .mode(0o600)
            .open(&tmp)?;
        let result = (|| -> io::Result<()> {
            use io::Write;
            file.write_all(&serde_json::to_vec(&updated)?)?;
            if durable {
                file.sync_data()?;
            }
            fs::rename(&tmp, self.dir.join("history"))
        })();
        if let Err(e) = result {
            let _ = fs::remove_file(tmp);
            return Err(e);
        }
        self.history = updated;
        Ok(())
    }
    pub(super) fn visit(&mut self, url: &str) -> io::Result<()> {
        self.edit_history(false, |rows| {
            rows.retain(|v| v != url);
            rows.insert(0, url.into());
            rows.truncate(100_000)
        })
    }
    fn remove_history(&mut self, selected: &HashSet<String>) -> io::Result<()> {
        if selected.is_empty() {
            return Err(io::ErrorKind::InvalidInput.into());
        }
        self.edit_history(true, |rows| rows.retain(|v| !selected.contains(v)))?;
        self.closed.retain(|v| !selected.contains(v));
        Ok(())
    }
}
// Caller supplies a JSON array of explicitly confirmed addresses and copies the result synchronously.
#[no_mangle]
unsafe extern "C" fn history_remove(
    input: *const c_char,
    context: *mut std::ffi::c_void,
    receive: extern "C" fn(*mut std::ffi::c_void, *const c_char),
) -> bool {
    if input.is_null() {
        return false;
    }
    let Ok(selected) =
        serde_json::from_slice::<HashSet<String>>(unsafe { CStr::from_ptr(input) }.to_bytes())
    else {
        return false;
    };
    let result = APP.with(|app| {
        let mut b = app.borrow_mut();
        b.remove_history(&selected).ok()?;
        CString::new(serde_json::to_vec(&b.history).ok()?).ok()
    });
    if let Some(json) = result {
        receive(context, json.as_ptr());
        true
    } else {
        false
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    fn window(label: &str) -> Browser {
        let dir = std::env::temp_dir().join(format!("vela-test-{}-{}", label, std::process::id()));
        fs::create_dir(&dir).unwrap();
        Browser {
            dir,
            ..Default::default()
        }
    }
    #[test]
    fn stale_window_cannot_resurrect() {
        let mut a = window("stale");
        let mut b = Browser {
            dir: a.dir.clone(),
            ..Default::default()
        };
        a.visit("https://a.test").unwrap();
        b.visit("https://b.test").unwrap();
        a.remove_history(&HashSet::from(["https://a.test".into()]))
            .unwrap();
        b.visit("https://c.test").unwrap();
        assert_eq!(b.history, ["https://c.test", "https://b.test"]);
        fs::remove_dir_all(a.dir).unwrap();
    }
    #[test]
    fn refuse_corrupt_private_or_locked() {
        let mut a = window("locked");
        let path = a.dir.join("history");
        let lock = a.history_lock().unwrap();
        assert!(a.visit("url").is_err());
        drop(lock);
        fs::write(&path, b"invalid").unwrap();
        assert!(a.visit("url").is_err());
        assert_eq!(fs::read(&path).unwrap(), b"invalid");
        a.private = true;
        assert!(a.history_lock().is_err());
        fs::remove_dir_all(a.dir).unwrap();
    }
}
