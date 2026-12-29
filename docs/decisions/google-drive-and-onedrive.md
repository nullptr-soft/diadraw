# Google Drive and OneDrive

(Note, December 2026: the native apps and their C++ cloud client are retired for the desktop app
([the desktop app decision](the-desktop-app-is-the-web-app-in-tauri.md)), which signs in with the
web app's code through the system browser.)

- **One dialog for every place a diagram can live.** The web app's browser library and the two
  clouds are tabs of one Storage dialog behind one `StorageLocation` interface; the native apps
  have the same dialog with the cloud tabs (they already keep diagrams in files).
- **The narrowest scopes.** Google's `drive.file` (files DiaDraw created) and OneDrive's
  `Files.ReadWrite.AppFolder` (Apps/DiaDraw): neither needs a security review, and DiaDraw never
  sees other files. Both the web and native apps use the same scopes and folders, so a diagram
  saved in one opens in the others.
- **Browser sign-in without libraries.** A popup and a static `oauth.html` that hands the redirect
  back through `postMessage` and a `BroadcastChannel` (providers' Cross-Origin-Opener-Policy can
  cut the popup off from its opener). Google uses the token flow, since a "Web application"
  client cannot redeem a code without its secret; Microsoft uses the code flow with PKCE as a
  single-page app. Tokens stay in the tab's sessionStorage.
- **Native sign-in in shared C++.** `host/cloud.hpp` follows RFC 8252: the system browser, a
  one-shot listener on 127.0.0.1 and PKCE, then plain REST over the platform's HTTPS client
  (libcurl on macOS and Linux, WinHTTP on Windows), so each shell only adds its dialog. Calls block
  on a background thread and post their result to the UI thread; tokens stay in memory.
- **Client IDs are configuration.** Whoever ships DiaDraw registers it with Google and Microsoft
  and builds the IDs in (`VITE_*` for the web app, CMake cache variables for the native apps); a
  build without them shows the service as not set up.
