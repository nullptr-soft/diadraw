# Structurizr import

- **A workspace IR, then one builder.** The DSL parser and the workspace JSON reader both produce
  the same intermediate workspace (elements, relationships, views, styles), and one function
  turns it into a DiaDraw model. Element keys follow Structurizr identifiers (hierarchical
  `a.b.c` keys, flat or hierarchical `!identifiers` for lookups, case-insensitive like
  Structurizr; canonical names such as `Container://S.C` also resolve).
- **The DSL as published, without running code.** Constants and variables, `!include` of files
  and directories, `workspace extends` (DSL or JSON), groups (nested, identified, and `group`
  inside an element), archetypes (named, chained and per-type defaults, for elements and
  relationships), `!element`/`!ref`/`!extend`, `!elements` bulk blocks, `instanceOf`, tags,
  properties, perspectives, url, `!docs`/`!adrs` (kept as properties) and text blocks are
  handled. `!script` and `!plugin` are reported, never run; `!relationships` bulk blocks and
  `-/>` are reported.
- **Nothing is fetched.** Remote `!include`, `workspace extends <url>` and themes are reported as
  unresolved. Local includes go through a resolver supplied by the caller (the CLI reads files
  relative to the including file; the web app has none).
- **Elements map by type**: person → `person`, softwareSystem → `system`, container →
  `container` (or `database` for a cylinder), component → `component`, deployment and
  infrastructure nodes → `system` with `shape cube`, instances → copies of what they instantiate
  with an `instanceOf` property, nested in their node. Instances inherit the relationships of
  what they are instances of within their environment (the DSL's default), marked
  `replicated`. Structurizr shapes map to DiaDraw shapes where one exists.
- **Implied relationships are not stored.** DiaDraw already lifts relationships of hidden
  descendants to their visible ancestors when it resolves a view, which is what Structurizr's
  default implied-relationship strategy produces. `!impliedRelationships false` is therefore not
  honoured: views still show lifted edges.
- **Every view type becomes a view.** systemLandscape and custom views cover the model;
  systemContext, container and component views are scoped to their subject; filtered views
  copy their base view with tag filtering applied; deployment views select their environment.
  `include`/`exclude` expressions cover `*`, identifiers, group identifiers,
  `element.tag==`/`element.type==` and `->x->`.
- **Dynamic views become sequence views.** Structurizr renders dynamic views as collaboration
  diagrams, but DiaDraw's sequence view is the closest view type that keeps the numbered,
  ordered steps: each step is a message, `autonumber` is on, and parallel blocks (or JSON orders
  such as `1.1`) become `par` frames. The relationships stay in the model.
- **Workspace JSON keeps its layout.** Element positions become a `layout fixed` view with
  `pinAt` hints (sizes from the style's width/height or Structurizr's defaults) and relationship
  vertices become `route` hints, unless the view uses automatic layout or the import is run with
  `geometry: 'drop'` (`--geometry drop`). `autoLayout` direction maps to the view direction and
  rank/node separation to spacing.
- **Styles apply by tag**, including the implicit type tags (`Element`, `Person`,
  `Software System`, …), in Structurizr's order: background, colour, stroke, border, opacity,
  font size, shape and icon for elements; colour, thickness, dashed/dotted style, routing and
  opacity for relationships. The raw style is kept as a `structurizr.style` property and every
  unmapped property is counted in the report. Light/dark colour-scheme styles merge with the
  default ones.
- **Never fail.** Anything not understood is reported with its line number and a `construct`
  name; image views, animation steps and themes are reported, not imported.
