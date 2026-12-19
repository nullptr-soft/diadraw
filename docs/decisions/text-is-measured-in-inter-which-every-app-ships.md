# Text is measured in Inter, which every app ships

- **Layout measures text with a real font's widths.** `dd::text_ems` (base/text_metrics.hpp) adds
  up the advance widths of Inter 4.1, compiled into the core from the font
  (`src/base/src/inter_metrics.inc`, made by `tools/gen/inter.py`), in the weight the text is
  drawn in: names and titles in SemiBold, the rest in Regular. Before, every glyph was one of five
  estimated widths, which was up to 16% off for a name full of capitals or digits, and a bold name
  got 10% of slack in some places and none in others.
- **The tables are compiled in, not read from the system.** The CLI, the apps and the WebAssembly
  build lay a document out the same way with no font file and no text engine at hand, as before.
- **Every app draws with the font it is measured in.** The default theme's font is Inter, which
  most systems lack, so each drew in its own fallback (San Francisco, Segoe UI, DejaVu Sans) and
  text ran past its box or left gaps. Now the apps ship Inter (`assets/fonts/Inter.ttc`, its four
  faces in one collection, under the SIL Open Font License) and draw with it: macOS from the
  bundle's `Resources/Fonts` (`ATSApplicationFontsPath`), GTK through Pango (or fontconfig before
  Pango 1.56) from `share/diadraw/fonts`, Windows through a Win2D file URI to `fonts\Inter.ttc`
  beside the app, and the web and desktop apps through `@font-face` with the WOFF2 faces.
- **draw.io's labels are measured in Helvetica,** which draw.io draws them in, with the same AFM
  widths PDF export uses (now in base), in place of the estimate scaled by 0.9.
- **What is left approximate.** Kerning is left out, so a line measures a few per cent wider than
  it is drawn, never narrower; italics are measured as upright (Inter's italics are within 0.2%);
  characters Inter lacks count 1 em when East Asian wide and 0.6 em otherwise; a `fontFamily`
  other than Inter is measured as Inter. Exported SVG names Inter without embedding it, so a viewer
  without the font draws a fallback, and PNG export (lunasvg) draws in the system's fonts until
  the hosts hand it the bundled file (`lunasvg_add_font_face_from_file`). The Windows app installed
  in a folder whose path has a `#` draws with an installed Inter or Segoe UI, as Win2D cannot load
  a font file from such a path.
- **Sequence views and decorations without a renderer** are measured the same way, at the sizes
  they are drawn in or above, in place of 7px a character.
- **Revisit** by measuring through each platform's text engine, which would make layout differ
  between the CLI and the apps, or by embedding a subset of Inter in exported SVG.
