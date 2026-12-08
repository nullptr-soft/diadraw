# A theme's body is style rules

A theme coloured kinds with `node kind { fill stroke fontColor }`, the lines with `edge` and
`edgeText`, and tagged elements only through `node external`: a second language for what `style`
rules already say, with three keys, one tag and no relationship kinds.

- **A theme's body is its keys and `style` rules,** written as the document's are:
  `style *`, `style person`, `style tag "external"`, `style relationship`,
  `style relationship uml.inherits`, a kind with a tag. One selector language reads the same in a
  theme and in a document (principles 2 and 3), and a theme can now colour a library's kind
  (`style uml.class`), which a `node` name could not. The library manifest's `"nodes"` became
  `"rules"`, objects as model JSON writes a rule, a kind there being built in, the library's own
  (read under its alias) or `dep.kind`.
- **The theme keys are what no rule says:** `background`, `fontFamily`, `fontSize`,
  `smallFontSize`, `boundary`, `boundaryText`, `surface`, `dividerFill` and `labelText`.
- **A theme's rule names kinds and tags, never an element or a line, and sets no `shape`.** A
  theme serves any document and cannot know its ids, and the shape is what the document draws;
  each is an error. A kind nothing has is a warning, as in the document, and the host checks a
  library's kind against the library.
- **The theme is the lowest layer.** An element's look is, from the bottom: the theme's rules,
  its declared kind's look, then the document's rules (`*`, kind, tag, kind and tag, id, id and
  tag). A theme's `fill`, `stroke` and `fontColor` are the element's colours, as the `node` colours
  were, so a person's stick-figure label stays in `labelText` unless the document sets a colour.
- **`style note` in a theme also colours the note decorations,** as `node note` did; there is no
  other place a theme could say it.
- **`node`, `edge` and `edgeText` are errors that show the rule to write** (principle 9, before
  1.0): `node default` is `style *`, `node external` is `style tag "external"`.
- **The inspectors show a theme's rules as the style blocks are shown**, one list with a selector
  and the style editor per rule, in every app, in place of the node colour rows.
