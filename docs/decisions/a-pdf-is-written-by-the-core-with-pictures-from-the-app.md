# A PDF is written by the core, with pictures from the app

- **The web app writes the PDF file itself.** Export used to open the browser's print dialog, which
  put each view on a sheet of paper and left the saving to the user. The core's PDF writer, which the
  CLI already used, is now in the WebAssembly module, and Export saves its file like any other. Each
  page is the size of its view. The desktop app no longer needs the permission to print.
- **Text is in Inter, embedded.** The standard Helvetica faces need no font in the file, but have no
  Cyrillic or Greek. The writer reads `assets/fonts/Inter.ttc`, which the app fetches on the first
  PDF export, and puts the glyphs a document uses in the file, with the characters they stand for,
  so the text can be selected and searched. The native apps' collection serves because it holds
  plain TrueType outlines; the app's own WOFF2 files would need a Brotli decoder in the core.
  Text in draw.io's Helvetica stays in the standard faces.
- **What the writer cannot draw is a picture the app draws.** Library art with a gradient, a filter,
  an image or a clip path, and a label in a font the document has not (Chinese, Arabic, emoji, a
  `fontFamily`) go to the app as small SVG documents, and come back as pixels. The browser has the
  fonts and the renderer; everything else in the view stays a drawing. The other ways were a page
  that is one picture (as the VS Code extension does), which loses the text and the sharp lines, and
  a PDF library in JavaScript, which would be a second renderer to keep like the first.
- **Pictures have a limit together** (32 million pixels), because a small file can ask for many large
  ones and the module's memory never shrinks. They are drawn at 288 dots to the inch, or at less
  when that would pass the limit. One the browser cannot draw is left to the core, and the app says
  so.
- **Without pictures the writer does what it can**, as before: a flat colour for a gradient, a
  question mark for a letter. The CLI and the bindings give neither font nor pictures yet.
- **Kerning is left out**, as in layout, so a line is as wide as layout measured it. A label with a
  combining accent is a picture, because the writer does not read the font's tables that place it.
- **Revisit** by drawing gradients and images in the writer, which would make their pictures sharper
  and smaller, or by embedding Inter in exported SVG with the same subset.
