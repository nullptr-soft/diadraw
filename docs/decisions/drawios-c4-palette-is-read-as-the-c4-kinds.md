# draw.io's C4 palette is read as the C4 kinds

The draw.io importer reads what draw.io's C4 palette draws as C4's kinds: the built-in `person`,
`system`, `container`, `component`, `database` and `queue`, and the c4 library's `c4.browserapp`,
`c4.mobileapp`, `c4.node`, `c4.infrastructure` and `c4.instance`. It keeps each cell's draw.io
look (`drawio.style`, pins, under the `drawio` theme) and its id (`drawio.id`). The export writes them back as the palette's cells. This
is stream 5 of "Semantic C4 model for DiaDraw".

- **The data says what a cell is, not its drawing** (principles 1 and 6): every C4 entry is an
  `<object>` with `c4Type`, `c4Name`, `c4Technology` and `c4Description`, and its label is a
  template that draws them (`%c4Name%`). So the kind comes from `c4Type` and the outline, the
  name from `c4Name`, the classifier from `c4Technology` (one, `Java, Spring` included, as the
  PlantUML and Structurizr importers read a technology) and the description from
  `c4Description`. Those keys and the filled label are not kept as properties,
  since the model says them now. No page is "a C4 page": a cell is C4 when its data says so,
  wherever it is.
- **A label of its own stays** (principle 4): only a label that says what the data says, the
  palette's placeholders of the keys its kind reads or their values written out as whole words,
  with markup, brackets and a node count's `x`, gives way to the data (a placeholder of a key the
  kind does not read, `%c4Instances%` on a container, is the cell's own). A box labelled by hand
  (`web01 (Ubuntu)`), or a template with a line or a placeholder of its own (`%c4Owner%`), keeps
  its label as the name, and its `c4*` data stays as properties beside it, so nothing it showed
  or said is lost; the import says how many. It still gets its kind, its `external` tag and its
  place in a boundary. A label longer than any template (4 KiB of text) is always the cell's
  own. On the way back the importer's own reading decides: data that never read as a C4 element
  (a diagram title, a type this does not read) goes as it came, and so does data that still reads
  as the element's kind and `external` tag. When the kind or the tag changed in DiaDraw, the
  kind's `c4Type` and `c4Application` are written instead, and a kind with no C4 type (a `note`)
  leaves both out; its other `c4*` data stays. An enterprise's own application (`Division`) is
  kept. The look still speaks on the next import: a cell drawn with draw.io's
  external fill reads as external, and a cylinder as a database, whatever the type says. Its
  technology and description stay the kept data: only its type follows the model. A line
  labelled by hand stays as it was.
- **Kinds by type and outline:** a system, container or component drawn as a cylinder is a
  `database`, and one on its side (draw.io's message bus) is a `queue`, as the PlantUML importer
  makes a database or a queue its own kind at any level. Draw.io's browser and phone are
  `c4.browserapp` and `c4.mobileapp`. A microservice's hexagon is a container with the hexagon as
  its look. The external person and system are `tag "external"`: draw.io tells them apart only by
  their grey fill, or a `c4Type` that starts with `External`.
- **A scope boundary is the system or the container it outlines** (its `c4Application`). The
  boxes inside its outline are its children, since draw.io draws a boundary over them rather than
  as their parent. A boundary for anything else (an enterprise) is a `group`, and what is inside
  it is `in` it rather than its child, as PlantUML's `Enterprise_Boundary` puts its elements in a
  group without owning them: drawing or removing it does not change their ids. It keeps its
  `c4Application`, which no kind says, and goes back as the palette's boundary. Pins stay where
  draw.io had the boxes. A box of no finite size is in no boundary.
- **Deployment, typed by hand:** draw.io has no deployment entries, so people set `c4Type` on
  their own boxes. `Deployment Node` (with `c4Instances`, `x3` or `3`) is a `c4.node` holding what
  is inside its outline, `Deployment Environment` is a `c4.environment` holding its nodes,
  `Infrastructure Node` is a `c4.infrastructure`, and a `Container Instance`
  or `Software System Instance` is a `c4.instance` `of` the one element of its name and kind
  elsewhere in the document. If several pages draw that box, it is the one inside another
  element (a system, on the container page). An instance that names no single element stays a
  box of its kind, and the import says how many. The PlantUML and Structurizr importers move to
  these kinds in stream 4, so one C4 concept has one form.
- **A person keeps draw.io's person**, a filled head and body with its text inside, as the c4
  library's `c4.person` shape on the built-in `person` kind. The kind stays the built-in one, as
  for every other C4 abstraction, so `person` selectors and the PlantUML import's people match it;
  only the look is the library's. The built-in stick figure would hide draw.io's white text.
- **Lines:** a `Relationship` line's description is its label and its technology its classifier.
- **The way back:** a cell imported from the palette (its style says `metaEdit=1`), or an
  imported c4 library kind, is exported as the palette's `<object>` (with `html=1`, since the
  template is HTML): the palette's label template, with `c4Name`, `c4Type`, `c4Technology` and
  `c4Description` filled from the model. The type is one the import reads back as the element:
  an `external` tag on a cell without draw.io's grey fill goes back in it (`External Container`),
  and a database or a queue not drawn as a cylinder says `Database` or `Queue`. The kept look
  still speaks on the next import: a cylinder reads as a database, draw.io's browser or phone as
  those apps (which have no type of their own, so off their artwork they come back as
  containers), and the grey fill as external. A boundary drawn with the palette's style and made
  a `group` in DiaDraw goes back as an enterprise's. An edit in DiaDraw shows in draw.io, and
  draw.io's "Edit Data" still edits it. A line from the palette goes back the same way.
- **Not yet:** draw.io's diagram titles stay the text boxes they are, until the importer can write
  `text` decorations. The kinds draw `[Container: Java]` and a node's `x3` once the c4 library's
  kinds land (stream 1). Until then, `diadraw check` warns about the c4 kinds the library does
  not have yet.
