# Libraries

- **Documents name libraries; hosts resolve them.** `use "name@range" as alias` is part of the
  model (`Model.libraries`), so it prints, round-trips, patches in place and undoes like any
  other edit (`useLibrary`/`unuseLibrary` operations). `shape alias.id` stays a string on the
  element: the model does not depend on a library being present, and an unresolved reference
  draws as the element kind's shape.
- **Offline by construction.** Resolution reads the lockfile, the cache and the built-ins only;
  `@diadraw/library` keeps everything that touches the file system or network in its `./node`
  entry. `lib add` and `lib install` are the only network users, for URLs given to `add` or
  pinned in the lockfile, with sha256 integrity checks. No registry: a library is a folder, a
  `.ddlib` file or a URL, so nothing is published anywhere.
- **One bundle format.** A built library is one JSON object (SVG inline and sanitised, fragments
  inline); `.ddlib` is that JSON gzipped. Integrity hashes cover the canonical JSON, so a
  re-serialised bundle keeps its hash.
- **Semver subset written in-house** (caret, tilde, x-ranges, comparators, hyphen ranges, `||`,
  pre-releases) instead of a dependency: the package must also run in the browser.
- **Composites and fragments.** A composite is drawn, not modelled: one element whose drawing
  places other shapes in a box. A fragment is source text with `${param}` placeholders,
  expanded when inserted, so the document never depends on the fragment afterwards.
- **Licence checks gate shipping.** Libraries are `allowed` (permissive allow-list, or the
  project's own work), `restricted` (allowed licence plus extra terms), `disallowed` or
  `unknown`. Only `allowed` ones become built-in. draw.io's stencils (Apache-2.0 plus a
  restriction on Atlassian products, plus vendor trademark terms) are `restricted`: DiaDraw
  converts them on request (`lib build --drawio`) but does not ship them. (Superseded: they
  now ship as restricted built-ins; see "draw.io stencils as built-in libraries".)
- **Mappings live in libraries.** The PlantUML importer's icon-library recognition (include
  patterns, vendored paths) is read from the built-in `plantuml-*` libraries, and icon macros
  import as `shape <set>.<Macro>` with a `use`. The `c4` library maps the C4-PlantUML macros
  and Structurizr shapes to its shapes for tools; the C4 importers keep emitting C4 kinds
  (`person`, `system`, `container`, …) so imported C4 diagrams keep their box style.
- **Library drawings render as icons**: the drawing at the top of the node, the label
  underneath, sized from the library's width and height (at most 96×64). Base-shape library
  entries draw as that base shape with the label inside.
