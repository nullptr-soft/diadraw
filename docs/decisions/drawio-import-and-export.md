# draw.io import and export

- **Geometry is kept by default.** draw.io drawings are freeform, so each page becomes a view with
  `layout fixed`: every shape gets `pin … at X, Y size W, H` with its position (in a container,
  from [its corner](a-nested-pin-counts-from-its-container.md)), and every connector with bend points or fixed exit/entry points gets a
  `route` hint. The page's drawing is moved to the origin by whole steps of its grid
  (`gridSize`, 10 by default, so its shapes stay on the grid), so a drawing made in the middle of
  a large sheet does not open with most of the view empty. Its extent takes in the text of a label
  drawn outside a shape (`labelPosition=left`, `verticalLabelPosition=top` or `bottom`), where its
  alignment and, off a corner, spacing, which may be negative there, put it (not the whole box of the shape's size that
  draw.io aligns it in, which for a large container was mostly empty), and leaves out hidden cells. A shape with relative geometry on
  its container (an icon on a component's corner) is an adornment instead: `anchor` and `anchorOffset` in its style and a `size`, so the fixed
  layout keeps it on that spot of its container through every move and resize, and the exporter
  writes it back as relative geometry. A UML message (`edgeStyle=sequenceEdgeStyle`) is routed
  once at import as draw.io routes it, horizontal at the y its fixed end or its one waypoint
  gives, a self-call as a loop out to the right, and kept as a `route` hint whose ends are
  fractions of the activation bars or lifelines; its label's spot on the line becomes `labelAt`. A
  label dragged off the middle is a cell of its own on the line (`edgeLabel`): when it is the line's
  only text, its spot, font and side of the line are the label's; two or more such cells join into one label in the middle. A labelled draw.io edge
  keeps its `align` and `verticalAlign` too; with either, or with a label spot off the middle, a
  fixed view puts its label where draw.io does (measured along the line by length) instead of on
  the longest segment. `--geometry drop` (CLI) or `{ geometry: 'drop' }` imports only the content and
  lets the layered layout redo it, in the direction the drawing's connectors mostly point.
- **A page that is only a sequence diagram is a scenario.** When a page holds nothing but UML
  lifelines (`shape=umlLifeline`), the activation bars (plain boxes) and destructions on them and
  messages between them, it is read as a scenario and a view `of` it (`layout sequence`), as the
  PlantUML importer reads a sequence diagram: the lifelines are its participants, left to right,
  of the same kinds (an actor lifeline a `person`, any other a `component`, with its `shape` on its
  declaration as on every draw.io item), and the steps run down the page. A message is a reply
  when dashed, otherwise asynchronous when its head is open; one with no source is found and one
  with no target lost; one into the head of a lifeline drawn lower than its sender, before that
  lifeline takes part, creates it. A bar is `activate` after the message into its top and
  `deactivate` after the one out of its foot. A destruction is `destroy` when nothing but its
  bar's end follows it on its lifeline, and is reported otherwise. The layout is the sequence
  layout's, not draw.io's: the report says which looks (colours, fonts, widths, end marks) were
  not kept, and a message, bar or destruction keeps no draw.io id. A page with anything else (a
  frame, a note, a caption, a marker on a lifeline, a bar with a label, a label at a message's
  end, custom data on a message, a repeated id) keeps its shapes where draw.io put them, each
  message routed as draw.io routes it (above). The draw.io export does not write a scenario's
  steps yet, so such a page does not survive a round trip.
- **The model grew three things for this**, all general: `style` and `prop` on elements and
  relationships, sizes on `pin … at`, and the `route` hint. The fixed engine is a layout
  algorithm like any other, so freeform views still render in the CLI, the web app, Markdown and
  VS Code. `layout()` uses it for `layout fixed` whatever engine the caller passes.
- **Shapes map to a small set of base shapes** the renderer draws (29 of them). A catalogue maps
  the general, flowchart, UML, ER, BPMN and basic names. Whole stencil families (AWS, Azure, GCP,
  Cisco, network, Kubernetes, P&ID, …, and any other `mxgraph.*` stencil) are drawn as icon boxes
  in the stencil's colour with the label where draw.io puts it. The `perimeter` style tells round
  and diamond shapes apart when the name alone does not. A name that matches nothing becomes a
  rectangle and is listed in the report's `unknownShapes`.
- **The iOS push pin is drawn flat** (`mxgraph.ios.iPin`, the base shape `pushpin`): draw.io
  shades its head from `fillColor2` to `fillColor3`, and the owner asked for no shading. The head
  takes `fillColor2` as its `fill`, and the needle the `stroke`: its own `pinStemColor` is not
  read. It is not called `pin`, which is the statement that places an element (principle 3). A pin
  made in DiaDraw is exported with one colour in both of draw.io's keys and its needle's in
  `pinStemColor`. An imported one keeps draw.io's shading in `drawio.style`.
- **Passthrough for round trips.** Every imported cell keeps its draw.io id, original style
  string and (for HTML labels) the label HTML as `drawio.*` properties; custom data, tooltips and
  links from `object`/`UserObject` wrappers become plain properties. `exportDrawio` writes those
  back (except a property named `label` or `id`, which are the wrapper's own attributes), so
  draw.io → DiaDraw → draw.io keeps everything DiaDraw does not understand but where the drawing
  sat on the sheet, which it moves to the sheet's top left corner (and a sequence page
  read as a scenario, above, and a note or free text read as the view's, see
  [Imported notes are the view's notes](imported-notes-are-the-views-notes.md)). Elements that did not come from draw.io get a style made from their
  shape and style.
- **A view of a scenario exports as draw.io's sequence diagram.** Each participant is a
  `umlLifeline` as tall as the view's lifelines (an imported participant keeps its draw.io id and
  lifeline style, any other takes its colours, line and font from its look, and each keeps its
  custom data, tooltip and link), its activation bars and destructions are cells inside it, and each
  message is a `sequenceEdgeStyle` edge from and to the bar it starts or ends on (else the
  lifeline), with its y in one waypoint (a self-call's loop in two): a reply dashed with an open
  head, an asynchronous message with an open head, a call with a filled one, a found message from a
  dot at a loose point and a lost one to a dot. Frames and refs are `umlFrame`s, their guards text
  beside the tab and their sections dashed lines; notes are draw.io notes. The sequence layout's
  positions are the page's. Dividers, delays, continuations, state invariants, time and duration
  constraints, general orderings and coregions are not written yet, and an `autonumber` is in the
  messages' text. The page carries the view's sequence geometry (`DrawioPage::sequence`, and
  `sequence` in the web app's export pages).
- **Importing without draw.io properties.** For a document that will be edited as DiaDraw text
  rather than sent back to draw.io, the import can leave the bookkeeping out
  (`DrawioOptions::keep_properties`, `--drawio-properties drop`, the MCP import's
  `drawio_properties: "drop"`, and File › Import Without draw.io Properties… in the apps, or
  File › Import… on the web, with **Keep draw.io properties** turned off in its dialog): every
  `drawio.*` property goes, `drawio.id` too. The look is the `drawio` theme's (see "A draw.io
  import is drawn with the drawio theme"), so nothing in how the diagram draws depends on them.
  The cell's own data (custom properties, tooltips, links) stays. This serves principle 6:
  draw.io's internal strings leave the text when nobody needs them. The diagram draws the same;
  the export then gives each cell a new id and writes each item's style from its look, as for an
  item made in DiaDraw (a line with a look of its own and no `edgeStyle` as `edgeStyle=none`,
  straight, as draw.io's default line is), and writes anchors and made-up elements
  (`drawio.anchor`, `drawio.derived`) as ordinary cells. What only draw.io's string said does not
  survive a trip back to draw.io: a stencil comes back as a rounded box, and an HTML label with
  only its bold, italic, underlined and struck-through text. What DiaDraw itself keeps does: a
  name's `fontRuns` and `lineFontStyles` are written as the label's HTML, a route's fixed ends as
  `exitX` and `entryX`, a line's label with its font's size, colour and style, and a box holding
  only an icon on its corner is no `container` (draw.io would give it a button that folds it), with
  its text where its `verticalAlign` puts it. It is a separate command rather than a setting, so that an import never changes silently
  (principle 4). `drawio.id` used to stay, as the marker that kept an item's look draw.io's; the
  owner ruled that a diagram must draw the same with or without it, and the marker became the
  theme. The C API and the Rust binding do not
  have the option yet; the Node and Python bindings do.
- **Taking import properties out later.** The same can be done to a document that was imported
  with them: `diadraw strip`, the MCP `strip` tool, and Diagram ▸ Remove import properties in the
  web and desktop apps. It deletes the `prop` clauses from the text
  (`dsl::remove_import_properties`) and prints nothing anew, so comments and layout stay, a
  text with mistakes works too, and one undo restores them. What goes is what only records what
  draw.io or Structurizr wrote: every `drawio.*`, `drawio.id` with the rest, as at import time,
  and `structurizr.style`. The other importers' properties stay. `bpmn.*` is BPMN content that the
  BPMN export writes and lowering checks. `dmn.id` and `cmmn.id` are the source's ids, one short
  property each. C4-PlantUML's `sprite`, `type`, `order` and `tags` are the diagram's own data
  under plain names, and nothing tells them from properties a person wrote. The command is a verb
  of its own, as `format` is, and the menu, which has room, says what it takes out.
- **Style blocks come last in an import.** Every importer's text (the CLI, the apps, MCP, the
  bindings) is printed with the style blocks after the model and its views
  (`dsl::PrintOptions::styles_last`): a draw.io page can carry dozens of blocks, and the reader
  wants the diagram first, with its look after it, as principle 1 separates what a diagram is
  from how it looks. The owner asked for it for imports; the canonical order is unchanged.
  Format Document reorders nothing, so the blocks stay last, and a block added from the canvas
  joins them. Every whole-file reprint in canonical order moves them back to the top:
  `diadraw format`, the MCP `format` tool, the bindings' `print` and `format`, and a canvas
  edit the patcher cannot make in place ("Reformatted the file to apply that change").
- **Structure:** containers, swimlanes, tables and `group` cells nest their children as child
  elements (groups are drawn invisible), except a class box's rows, which become its members (see
  below). Layers are recorded as a `drawio.layer` property when
  there is more than one. Shapes on hidden layers and inside collapsed containers are imported
  but left out of the page's view (and so not exported again). Labels on connectors (child
  cells) join the connector's label. HTML labels become text with line breaks; `%placeholders%`
  are filled from the cell's data.
- **Loose connector ends** (a `sourcePoint`/`targetPoint` instead of a shape) get an invisible
  zero-size anchor element, so the connector is still drawn where it was. With geometry dropped
  they are reported instead.
- **File forms:** `.drawio`/`.xml` with plain or compressed pages (base64 + raw deflate +
  URI-encoding), several pages, `.drawio.svg` (the `content` attribute, escaped or URL-encoded),
  `.drawio.png` (`tEXt`, `zTXt` or `iTXt` chunk named `mxfile`). Visio `.vsdx` is not cheap to
  support (a zip of a different XML vocabulary) and is reported as unsupported; draw.io shape
  libraries (`<mxlibrary>`) are reported as "not a diagram".
- **draw.io's own defaults for what a style leaves out.** An item with an imported style is drawn
  with draw.io's defaults, not the theme's: 12px Helvetica that wraps 2px in from each side
  (Helvetica runs about a tenth narrower than the renderer's estimate), 1px outlines and lines,
  and dashes 3px on and 3px off times the width. A `text` cell that sets a fill or a line colour is a
  box (draw.io's `text` style is only a box without either). A line keeps `rounded` and `curved`,
  and a dashed line its `dashPattern` (a pattern on a solid line draws nothing in either app, so
  it stays out). draw.io's double line (`shape=link`) becomes `double true` with no arrowheads,
  as draw.io draws it whatever ends its style names; on an er line it is total participation,
  which the notation draws, and a BPMN conversation link is its kind's line
  (`bpmn:conversationlink`).
  An imported right-angled line through waypoints bends as draw.io's SegmentConnector bends it: each
  waypoint sets one segment, the segments alternate, and the first waypoint against the source
  (or the last against the target) says whether the first runs across or down; where a floating
  end's box spans the next bend, the line leaves straight across or down from it. Other lines
  still pass through each of their `via` points, as the canvas writes a dragged bend. One with no
  waypoints, whose fixed entry is on the side facing its source, leaves the facing side and bends
  halfway between the boxes, as draw.io's OrthConnector does.
- **Label font styles as style keys.** An HTML label's `<b>`, `<i>`, `<u>` and `<s>`/`<strike>` become
  draw.io's own `fontStyle` bits (1, 2, 4, 8): the element's `fontStyle` when the whole label has
  one, `lineFontStyles` when each line has one, and `fontRuns` (code-point runs over the name)
  when they change within a line. The name stays plain text, so search, editing and every other
  reader of it are unaffected; runs that no longer add up to an edited name stay in the style but
  are ignored when drawing. The renderer writes the runs as `<tspan>`s, and the display list carries them to the native canvases
  and the PDF writer. lunasvg (native PNG export) draws bold and italic but no text-decoration.
- **UML is read as the uml library's kinds, and drawn as draw.io drew it.** A page is a UML page
  when it has one of draw.io's UML shapes (`uml*`, `mxgraph.uml25.*`, start and end states,
  interface lollipops), a class box that is certainly a class, or a UML «keyword» on a shape
  (`«interface»`, `«device»`, `«precondition»`, …). A component, a list, a pool or a stray «x»
  alone does not make one, so architecture sketches, lists and kanban boards import as before;
  across the corpus only the UML files change. On a UML page:
  - A shape from the UML palettes becomes its kind (`uml.initial`, `uml.state`, `uml.package`,
    `uml.node`, `uml.comment`, …) and keeps draw.io's `shape` and style, so the drawing looks the
    same and exports back the same; generic shapes are read by what the page draws (a small dark
    ellipse is an initial node or a junction, an empty diamond on a state or activity page a
    decision or a merge, a thin dark bar a fork or a join). An id comes from the name, or from
    the kind when there is none (`initial`, not draw.io's `ellipse`).
  - On a UML page with a component (a component shape or a `«component»` box) that is no state or
    activity page, a small empty square on a
    shape's edge is that shape's `port`, and a small circle that lines end at in a socket
    (`halfCircle`) or a hollow ball (`oval`), or that a plain line ends at, is a `uml:interface`, as
    draw.io's own component templates draw them by hand. The circle may be unpainted there, a joint
    whose lines' ends draw the ball and the socket; the kind draws them instead. A port straddles
    its shape's edge in DiaDraw, so one drawn beside the edge moves by half its size. Small shapes
    on other pages stay plain shapes.
  - A class box (draw.io's stacked swimlane) becomes a class: its rows above the first divider
    are `attribute`s and below it `method`s, an italic header the classifier `abstract`, an
    underlined one an object, and a header «keyword» the kind where the uml library has one for
    it (`«enumeration»` is `uml.enumeration`, `«dataType»` `uml.datatype`); `«interface»` stays a
    class's classifier, as the PlantUML importer writes it. A box whose only evidence is a divider
    or a `name: value` row could be a list, so it is a class only on a page that is UML by other
    evidence. Classes and objects are drawn by their kind. The keywords are the uml library's own
    table (`uml_keyword_kind`), shared with the PlantUML importer and the lowering.
  - A line's kind comes from its ends and its «keyword»: hollow triangle `inherits` (dashed
    `realizes`), dashed arrow `depends`, or what the keyword names (`includes`, `extends`,
    `imports`, `deploys`, `binds`, …), solid arrows `transition`, `controlflow` or `objectflow` by
    the page. Diamonds and crossed ends are an association's ends, read as relationship ends.
    Lines on a sequence page are messages and keep their own form.
  - A «keyword» is never lost. It leaves the name or label (with its line's font styles), and
    either is the kind, which draws it (`«device»` is `uml.device`, `«include»` is
    `uml.includes`), or stays a classifier, which the kind draws after its own (`«create»`,
    `«instanceOf»`, a second keyword). draw.io's boundary, entity and control icons are classes
    with that classifier.
  - The report notes how many shapes and connectors were read as uml kinds.
    The exporter writes a class's members back as class box rows under a header with its
    «keywords», italic when abstract and underlined when an object, so the import reads it back.
- **BPMN is read as the bpmn library's kinds and facts, and drawn by the kind.** A page is a
  BPMN page when it has one of draw.io's BPMN shapes (`mxgraph.bpmn.*`) other than a start or
  end event, and is neither a UML nor an entity relation page: draw.io's UML activity template borrows BPMN's end event for
  its final node and keeps its partitions. Those shapes become
  their kind wherever they are; on a BPMN page draw.io's pools and lanes (swimlanes), data
  stores, envelopes, annotations and dash-dot groups do too. The mapping follows the BPMN keys
  draw.io writes (`outline`, `symbol`, `taskMarker`, `bpmnShapeType`, `gwType`, the `isLoop*`
  flags, `bpmnTransferType`, `isCollection`, `bpmnConversationType`): each is a kind or a fact.
  - Unlike the UML importer, draw.io's `shape` is dropped: draw.io's BPMN shapes draw their
    notation from those keys, which DiaDraw reads as facts, and the bpmn kind draws the same
    notation from the facts. Keeping draw.io's shape would draw a generic box. The colours stay.
  - A lane's flow nodes are its pool's children and `in` the lane, as BPMN's own importer
    writes them, however draw.io nests them: as on a flowchart page, a swimlane in a swimlane
    on a BPMN page is a lane. On a pinned page a line crosses a lane it does not end in, as it
    crosses a container's outline, instead of going round it.
  - A boundary event drawn inside its activity, or over its edge, sits beside the activity
    (with the activity's parent) and is `on` it, as BPMN's own importer writes it. One that
    sits on no activity stays unattached, and the report lists it.
  - An event sub-process's corner marker is its start event: a child `bpmn.start` with that
    trigger, in the corner, marked `prop "drawio.derived" "1"` (spelled like `drawio.anchor`)
    so the draw.io export leaves it to the corner marker unless a line is drawn to it.
  - draw.io's choreography activity (a stack of participant bands around a task) is one
    element: the bands and the task are not elements, a line drawn to one of them is drawn to
    the activity, the task's label is its name and its markers its facts, and the bands are its
    `party` facts, the white band its `initiator`. A party is the page's pool of that name; one
    drawn only as a band is added as a pool that no view shows, and the report counts them.
  - A data object's `Name [state]` label is its name and its `state` fact.
  - Lines: a dashed line with an oval start is a `messageflow`, one with a data end a
    `dataassociation`, any other dashed one an `association` (`towards` from its arrows; drawn
    with its arrow at the start, it runs the other way), draw.io's `link` a
    `conversationlink`. Any other line from a bpmn kind is a sequence flow, a plain `->`: with
    a mini-diamond start it states `condition` (draw.io has no expression, so its label is the
    condition, and stays the line's label, which layout places and BPMN shows), with a slash
    start `default true`. Those ends are notation, drawn by the kind or the fact and so left out
    of the line's own style (an edit to `towards` or `default` shows), and none of these lines is
    written `<->`.
  - A gateway with a marker BPMN does not define is BPMN's plain diamond, `bpmn.exclusive`
    with `gatewayMarker 0`, and the report lists it; draw.io's plain diamond is the same gateway,
    as BPMN's own importer writes a hidden marker. The report notes how many shapes and
    lines were read as bpmn kinds.
- **Never fail.** Every problem becomes an entry in the report: dropped connectors, unknown
  shapes and unknown style keys (with counts), plus `stats` (pages, shapes, connectors,
  relationships, anchors, hidden, stencils).
- **Corpus:** `corpus/drawio` holds 308 real files (the jgraph/drawio templates, CC BY 4.0, and
  a quarter of jgraph/drawio-diagrams under 100 KB, Apache-2.0); see its README. Every file must
  import without throwing, match the shape and connector counts of the source XML, and render
  every page; three are snapshot-tested.
- **Limits:** stencil graphics are not drawn (icon boxes instead); the gap of a double
  line is DiaDraw's, not the link's `width`; rotation, gradients, shadows, sketch style, images' pixels
  and rich text other than bold, italic, underline and strike-through (colours, fonts and sizes
  of parts of a label) are kept only in the passthrough copy; edge label offsets are not
  applied (labels sit on the longest segment).
- **A UML frame keeps its tab and body** (`shape=umlFrame`): draw.io's `width` and `height` size
  the name tab, so they become the `tabWidth` and `tabHeight` a folder's tab already uses rather
  than a second pair (principle 2), and `swimlaneFillColor` becomes `bodyFill`, a name in the
  user's words that maps both ways (principle 6). draw.io's `default` body is white, so the
  importer writes `#ffffff`; in DiaDraw `default` means unset for every colour key (principle 3),
  and `bodyFill default` exports as `none`. Without a `width` or `height` the tab still fits the
  name, as before. Once every boxed back-layer item is in, a frame written in the DSL with a
  filled body goes just after the last item that encloses it (a container, group or box, whatever
  order they were written in), and the items it encloses that were before that move to just after
  it (an item with exactly the frame's box counts as enclosing it); every other item keeps its
  place, so a `bodyFill` line moves nothing it does not touch.
  Imported frames keep draw.io's stacking. The keys size the tab only, never past the frame: a
  container frame keeps the room layout gives every container above its children, and measuring
  does not read `tabWidth`, so a wider tab needs a `size` line on a frame without children.
  Connectors from notes are drawn over the back layer, so no filled frame or container hides them.
