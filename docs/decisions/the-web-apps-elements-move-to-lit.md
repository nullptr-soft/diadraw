# The web app's elements move to Lit

- **Andriy's decision (2026-12-11), after an evaluation.** The web app's custom elements move to
  [Lit](https://lit.dev) one at a time, starting with the inspector's Tags and Properties controls
  (`tags-control.ts`, `properties-control.ts`), then the rest of the field controls
  (`controls.ts`: colour, arrow, style editor, style blocks and theme keys), then the Theme and
  styles, Steps, Help and About panels, then the inspector and the Storage dialog, then the
  palette, then `<dd-app>`'s template (its session, file and storage logic stay plain methods).
  Each further step is its own pull request. `<dd-canvas>` and `<dd-text>` stay as they are: they
  wrap the core's SVG and CodeMirror, which Lit would not improve.
- **Why.** Lit escapes every value put into a template, where the elements now build HTML strings
  and escape by hand. It updates only what changed, so a list does not lose the focus or the caret
  while it is typed in. Markup sits next to the state it shows instead of being built once and
  found again by selectors. The elements already take properties from `<dd-app>` and send events
  up, which is how Lit elements work. Lit adds about 6 KB to the gzipped JavaScript.
- **How the elements are written** (`lit-field.ts`): they render into themselves, not a shadow
  root, so `styles.css` and datalists shared by id keep working; reactive properties are declared
  in `static properties` and with `declare`, never as plain class fields, which would hide Lit's
  accessors; code that sets a property and then reads the element's DOM awaits `updateComplete`,
  because Lit renders on the next microtask.
- **Not moved:** `<dd-canvas>` (the core's SVG and hand-drawn overlays) and `<dd-text>`
  (CodeMirror), which Lit would not improve.
- Only the web and desktop apps are affected; the native apps do not use these elements.
- Revisit if the pilot does not make the code shorter or easier to change: the fallback is to keep
  the plain elements and use only `lit-html`'s `render()` in them.
