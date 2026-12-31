use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Mutex;

use tauri::{Emitter, Manager, WebviewUrl, WebviewWindowBuilder};
use tauri_plugin_fs::FsExt;

/// Files waiting for a window's web UI, which may still be loading when they arrive: those the
/// system asked the app to open (a double-click, `open -a`, the command line), for whichever
/// window takes them, and those a new window was made for, by its label.
#[derive(Default)]
struct Opened {
    any: Mutex<Vec<String>>,
    for_window: Mutex<HashMap<String, Vec<String>>>,
}

/// The event a running window's web UI gets when the system opens a file with the app. The web
/// UI takes the file (`opened_files`) and opens it in that window when it holds nothing yet, or
/// in a new window (`open_window`).
const OPEN_FILE_EVENT: &str = "open-file";

/// The label of each window after the first (`main`), counted up.
static NEXT_WINDOW: AtomicUsize = AtomicUsize::new(1);

/// Locks `m`, also after a panic elsewhere while it was held.
fn lock<T>(m: &Mutex<T>) -> std::sync::MutexGuard<'_, T> {
    m.lock().unwrap_or_else(|e| e.into_inner())
}

/// Hands a window's web UI the files waiting for it, oldest first, and forgets them: those its
/// window was made for, then those the system opened.
#[tauri::command]
fn opened_files(window: tauri::WebviewWindow, opened: tauri::State<'_, Opened>) -> Vec<String> {
    let mut files = lock(&opened.for_window)
        .remove(window.label())
        .unwrap_or_default();
    files.append(&mut lock(&opened.any));
    files
}

/// Lets the web UI read, write and watch the file at `path` again: a recent file, or the one a
/// window's working copy came from, since the permission does not outlast the app. Fails when
/// there is no such file.
#[tauri::command]
fn allow_path(app: tauri::AppHandle, path: String) -> Result<(), String> {
    let path = Path::new(&path);
    if !path.is_file() {
        return Err(format!("{} is not there any more", path.display()));
    }
    allow(&app, path).map(|_| ()).map_err(|e| e.to_string())
}

/// Sign-ins waiting for the browser to come back to the app, by the loopback port each listens on.
#[derive(Default)]
struct SignIns(Mutex<HashMap<u16, std::net::TcpListener>>);

/// Starts listening on a free loopback port for a cloud sign-in's redirect (the system browser
/// is sent back to `http://127.0.0.1:<port>/`) and returns the port.
#[tauri::command]
fn sign_in_listen(sign_ins: tauri::State<'_, SignIns>) -> Result<u16, String> {
    let listener = std::net::TcpListener::bind(("127.0.0.1", 0)).map_err(|e| e.to_string())?;
    let port = listener.local_addr().map_err(|e| e.to_string())?.port();
    lock(&sign_ins.0).insert(port, listener);
    Ok(port)
}

/// Waits (up to five minutes) for the browser to come back to the port `sign_in_listen` gave,
/// answers it with a page saying the sign-in is done, and returns the URL it came back to.
#[tauri::command]
async fn sign_in_wait(sign_ins: tauri::State<'_, SignIns>, port: u16) -> Result<String, String> {
    let listener = lock(&sign_ins.0)
        .remove(&port)
        .ok_or_else(|| "No sign-in is waiting on that port".to_string())?;
    tauri::async_runtime::spawn_blocking(move || wait_for_redirect(&listener, port))
        .await
        .map_err(|e| e.to_string())?
}

/// The page the browser shows once it has handed the sign-in back.
const SIGNED_IN_PAGE: &str = "<!doctype html><meta charset=utf-8><title>DiaDraw</title>\
<body style=\"font:16px system-ui;margin:3em\">DiaDraw has the answer. You can close this tab and go back to DiaDraw.";

/// Waits up to five minutes for the browser to come back to `port`, answers it with
/// [`SIGNED_IN_PAGE`], and returns the address it asked for, which holds the sign-in's answer.
fn wait_for_redirect(listener: &std::net::TcpListener, port: u16) -> Result<String, String> {
    use std::io::{BufRead, BufReader, Write};
    use std::time::{Duration, Instant};
    let deadline = Instant::now() + Duration::from_secs(5 * 60);
    listener.set_nonblocking(true).map_err(|e| e.to_string())?;
    loop {
        match listener.accept() {
            Ok((mut stream, _)) => {
                stream.set_nonblocking(false).map_err(|e| e.to_string())?;
                stream
                    .set_read_timeout(Some(Duration::from_secs(10)))
                    .map_err(|e| e.to_string())?;
                let mut line = String::new();
                BufReader::new(&stream)
                    .read_line(&mut line)
                    .map_err(|e| e.to_string())?;
                // `GET /?code=…&state=… HTTP/1.1`: anything else (a favicon) is not the answer.
                let target = line.split_whitespace().nth(1).unwrap_or("");
                if !target.starts_with("/?") {
                    let _ =
                        stream.write_all(b"HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n");
                    continue;
                }
                let _ = write!(
                    stream,
                    "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{}",
                    SIGNED_IN_PAGE.len(),
                    SIGNED_IN_PAGE
                );
                return Ok(format!("http://127.0.0.1:{port}{target}"));
            }
            Err(e) if e.kind() == std::io::ErrorKind::WouldBlock => {
                if Instant::now() > deadline {
                    return Err("Sign-in timed out".to_string());
                }
                std::thread::sleep(Duration::from_millis(100));
            }
            Err(e) => return Err(e.to_string()),
        }
    }
}

/// Opens a new window, with the file at `path` when there is one, else an empty diagram.
#[tauri::command]
async fn open_window(app: tauri::AppHandle, path: Option<String>) -> Result<(), String> {
    new_window(&app, path).map_err(|e| e.to_string())
}

/// Opens a window. With a `path`, lets its web UI read, write and watch that file, and keeps the
/// path for the UI to fetch once it has loaded (`opened_files`).
fn new_window(app: &tauri::AppHandle, path: Option<String>) -> tauri::Result<()> {
    let label = format!("doc-{}", NEXT_WINDOW.fetch_add(1, Ordering::Relaxed));
    if let Some(path) = path {
        let path = allow(app, Path::new(&path))?;
        lock(&app.state::<Opened>().for_window).insert(label.clone(), vec![path]);
    }
    WebviewWindowBuilder::new(app, &label, WebviewUrl::App("index.html".into()))
        .title("DiaDraw")
        .inner_size(1280.0, 800.0)
        .min_inner_size(720.0, 480.0)
        .build()?;
    Ok(())
}

/// Lets the web UI read, write and watch `path` (the file scope otherwise covers only home,
/// Documents and Desktop) and returns it in full: on Windows as `C:\…`, not the `\\?\C:\…`
/// that `canonicalize` gives, since the web UI shows and keeps it.
fn allow(app: &tauri::AppHandle, path: &Path) -> tauri::Result<String> {
    let path = dunce::canonicalize(path).unwrap_or_else(|_| path.to_path_buf());
    app.fs_scope().allow_file(&path)?;
    Ok(path.to_string_lossy().into_owned())
}

/// The window a file the system opens goes to: the focused one, else the first, else any.
fn target_window(app: &tauri::AppHandle) -> Option<tauri::WebviewWindow> {
    let windows = app.webview_windows();
    windows
        .values()
        .find(|w| w.is_focused().unwrap_or(false))
        .or_else(|| windows.get("main"))
        .or_else(|| windows.values().next())
        .cloned()
}

/// The files named on a command line: the arguments after the program that are existing files,
/// relative ones taken from `cwd`. Flags (`-psn_…` from older macOS, anything starting with `-`)
/// are left out.
fn files_in_args(args: impl IntoIterator<Item = String>, cwd: &Path) -> Vec<PathBuf> {
    args.into_iter()
        .skip(1)
        .filter(|a| !a.starts_with('-'))
        .map(|a| cwd.join(a))
        .filter(|p| p.is_file())
        .collect()
}

/// Queues `path` for the web UI and tells the window it goes to about it.
fn open_path(app: &tauri::AppHandle, path: &Path) {
    match allow(app, path) {
        Ok(path) => lock(&app.state::<Opened>().any).push(path),
        Err(e) => {
            eprintln!("DiaDraw: cannot open {}: {e}", path.display());
            return;
        }
    }
    if let Some(window) = target_window(app) {
        let _ = window.emit_to(window.label(), OPEN_FILE_EVENT, ());
    }
}

/// A second launch (a double-click while the app runs, on Windows and Linux) hands its command
/// line to this one: its files open, and with none it opens a new window.
fn second_launch(app: &tauri::AppHandle, args: Vec<String>, cwd: String) {
    let files = files_in_args(args, Path::new(&cwd));
    if files.is_empty() {
        if let Err(e) = new_window(app, None) {
            eprintln!("DiaDraw: cannot open a window: {e}");
        }
    }
    for path in files {
        open_path(app, &path);
    }
}

/// The desktop shell: the web UI plus native dialogs and file access (including watching the open
/// file, so edits made in another editor refresh the diagram), and the files the system opens with
/// it. All app logic lives in the web UI.
#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    let app = tauri::Builder::default()
        // First, so that a second launch hands over its files before it builds anything.
        .plugin(tauri_plugin_single_instance::init(|app, args, cwd| {
            second_launch(app, args, cwd)
        }))
        .plugin(tauri_plugin_dialog::init())
        .plugin(tauri_plugin_http::init())
        .plugin(tauri_plugin_opener::init())
        .plugin(tauri_plugin_fs::init())
        .manage(Opened::default())
        .manage(SignIns::default())
        .invoke_handler(tauri::generate_handler![
            opened_files,
            open_window,
            allow_path,
            sign_in_listen,
            sign_in_wait
        ])
        .setup(|app| {
            // Windows and Linux pass a double-clicked file on the command line, and so does
            // `open --args` on macOS.
            let cwd = std::env::current_dir().unwrap_or_default();
            for path in files_in_args(std::env::args(), &cwd) {
                open_path(app.handle(), &path);
            }
            Ok(())
        })
        .build(tauri::generate_context!())
        .expect("error while building DiaDraw");
    app.run(|_app, _event| {
        // macOS hands over double-clicked and dropped files as an event, at launch and later.
        #[cfg(any(target_os = "macos", target_os = "ios"))]
        if let tauri::RunEvent::Opened { urls } = &_event {
            for path in urls.iter().filter_map(|u| u.to_file_path().ok()) {
                open_path(_app, &path);
            }
        }
    });
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn files_in_args_keeps_existing_files_only() {
        let file = std::env::temp_dir().join("diadraw-files-in-args-test.draw");
        std::fs::write(&file, "model {}\n").unwrap();
        let args = vec![
            "diadraw-desktop".to_string(),
            "-psn_0_12345".to_string(),
            file.to_string_lossy().into_owned(),
            "/no/such/file.draw".to_string(),
        ];
        assert_eq!(files_in_args(args, Path::new("/")), vec![file.clone()]);
        std::fs::remove_file(file).unwrap();
    }

    #[test]
    fn files_in_args_skips_the_program() {
        let exe = std::env::current_exe().unwrap();
        assert!(files_in_args(vec![exe.to_string_lossy().into_owned()], Path::new("/")).is_empty());
    }

    #[test]
    fn files_in_args_reads_relative_paths_from_cwd() {
        let dir = std::env::temp_dir();
        let file = dir.join("diadraw-relative-test.draw");
        std::fs::write(&file, "model {}\n").unwrap();
        let args = vec![
            "diadraw-desktop".to_string(),
            "diadraw-relative-test.draw".to_string(),
        ];
        assert_eq!(files_in_args(args, &dir), vec![file.clone()]);
        std::fs::remove_file(file).unwrap();
    }
}
