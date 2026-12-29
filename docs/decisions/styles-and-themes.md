# Styles and themes

- **Blocks restyle the theme, inline styles replace it.** A `style` block changes only the keys
  it sets, so a `container` block that sets `fill` keeps the theme's stroke, text colour and bold
  label. A draw.io import's look, first an inline `style "…"` and now the block of its tag under
  the `drawio` theme (see "A draw.io import is drawn with the drawio theme"), switches the item to
  draw.io's defaults for what it leaves out. That way imported drawings render as before. Under
  any other theme a block never makes an element look imported, and under `drawio` one that only
  names an item does not either.
- **Specificity, not only order.** `*` < kind < tag < kind and tag, then document order within a
  step, then the inline style; close to CSS, and independent of where a block sits in the file.
- **Themes are built in and named.** `default`, `dark`, `mono` and fourteen more (light ones such as
  `ocean`, `pastel` and `contrast`, dark ones such as `blueprint` and `terminal`); a document picks
  one with `theme`, a view may override it. The theme travels with the resolved view, so every host
  (CLI, WebAssembly, the editor session, native shells) draws it without new render options.
  Documents without `theme` or `style` render byte for byte as before (checked on every corpus
  view). Each built-in has a background of its own, so it reads the same in a light or a dark app,
  and the ones after `mono` keep every label at 4.5:1 contrast or better against what it sits on (a
  test checks it). A library theme that extends a name its library also declares gets the library's
  theme, so a new built-in does not change libraries written before it. A new built-in name takes
  that name from documents, which then have to rename a theme they declared with it, so new ones are
  plain words unlikely to be someone's brand.
- **Values are words, numbers or strings.** `endArrow open`, `strokeWidth 2`, `fill "#438dd5"`;
  colours need quotes because `#` is not a token. `true`/`false` are stored as `1`/`0` so the
  renderer and the draw.io exporter read one form.
- **Themes users declare are data, not code.** `theme brand extends dark { … }` and a library's
  `themes` share one shape (keys plus `style` rules), stored in the model and in
  bundles and turned into a renderer theme only when drawing. Library themes resolve through the
  host, like library shapes, so documents stay offline-safe. Built-in names cannot be redeclared:
  a document that says `theme dark` always means the same thing.
- **Font sizes in a theme change layout.** Hosts measure a view with its theme, so a theme with
  a larger `fontSize` gets larger boxes, not overflowing labels.
