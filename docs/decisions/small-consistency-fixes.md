# Small consistency fixes

Seven small fixes from the DSL consistency review, each for a principle the language broke in a
corner.

- **A list of names ends with its line** (principle 5): after `include`, `exclude`, `align`,
  `order` and `around`, a name on the next line starts a statement of its own, so a mistyped
  `pinn a below b` is not read as three names. Names written on as if the list went on get an
  error that says so. On its line, the first name after `include` or `exclude` is always a
  name, so an element called `layout` can be listed (principle 3).
- **A note named after an element warns** (principle 4): `note customer "VIP"` is a free note
  named `customer`, and the warning shows `note "VIP" below customer`.
- **A label outside its shape is drawn on the canvas colour** (principle 4): an actor's, a stick
  figure's or an icon's label takes the theme's `labelText`, since a theme's `fontColor` is
  picked for the fill it no longer sits on; the document's `fontColor` still wins.
- **The look-on-declaration error suggests text that parses** (principle 6): the string's
  `key: value` parts are read as well as `key=value`, `true` stays `true`, draw.io's `fillColor`
  and `strokeColor` become `fill` and `stroke`, an on/off key alone (`rounded;`) is on, a base
  shape's name (`ellipse;`, `shape=cylinder`) becomes `shape`, and what DiaDraw does not draw
  (`html`, a draw.io stencil) is left out of the rule it shows, with a note that names it.
- **A note or a ref in the old order gets one error** (principle 4): `note over a b "…"` is read
  whole and the error shows the step to write, not a second error for a name `over`.
- **A built-in library's kind has an outline family of its own** (principle 3): `shape person`
  on a `uml.state` is a warning, as on a `decision`. Libraries on disk are not checked yet: the
  core does not read them, and the host has no such check.
