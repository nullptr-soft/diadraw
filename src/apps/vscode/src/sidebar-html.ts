/** The page of the sidebar. The nonce and the content policy let only its own script run. */
export function sidebarHtml(nonce: string, cspSource: string, assets: string) {
  return `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src data:; style-src ${cspSource}; script-src 'nonce-${nonce}';">
<meta name="viewport" content="width=device-width, initial-scale=1">
<link rel="stylesheet" href="${assets}/sidebar.css">
</head>
<body>
<details open>
  <summary>Views</summary>
  <div id="views"></div>
  <button id="open" hidden>Open Preview to the Side</button>
  <p id="empty">Open a .draw file to add shapes.</p>
</details>
<details id="shapes" open>
  <summary>Shapes</summary>
  <div class="filters">
    <input id="query" type="search" aria-label="Search all shapes" placeholder="Search all shapes…" autocomplete="off" spellcheck="false">
    <select id="library" aria-label="Shape library"></select>
  </div>
  <div id="gallery">
    <div id="results"></div>
    <button id="more" hidden>Show more…</button>
    <p id="status" role="status">Loading shapes…</p>
  </div>
</details>
<script nonce="${nonce}" src="${assets}/sidebar-webview.js"></script>
</body>
</html>`;
}
