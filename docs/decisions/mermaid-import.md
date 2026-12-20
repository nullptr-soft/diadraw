# Mermaid import

- **The header picks the reader.** Front matter (its `title:` names the view), `%%{init}%%`
  directives, `%%` comments, `accTitle` and `accDescr` are read the same way for every type; the
  first line that is none of these is the header, as Mermaid requires. A file without one imports
  nothing, and the report says which line it read instead.
- **Flowcharts** (`flowchart`, `graph`, `flowchart-elk`) are read as before: nodes and shapes,
  links with labels, chains and `&`, the chart's direction, and subgraphs as `group` elements
  with their own direction (see [A container can flow its own way](a-container-can-flow-its-own-way.md)).
- **A sequence diagram is a scenario** in a sequence view, read by a Mermaid reader of its own,
  since Mermaid writes participants, activations (`->>+`) and frames differently from PlantUML.
  Participants get the kinds the PlantUML import gives the same keywords (`actor` a person,
  `database` a database, `participant` a component), including a type set in the participant's
  configuration (`db@{ "type": "database" }`). `->>` is a synchronous message, `-)` an
  asynchronous one and a dotted arrow a reply; `loop`, `alt`/`else`, `opt`, `par`/`and`,
  `critical`/`option` and `break` are frames; `create participant` and `destroy` start and end a
  lifeline, the destroy after the next message the participant takes part in. What the language
  cannot draw is reported, and the message is kept: an arrow both ways (drawn one way), a cross at
  the end, a dotted asynchronous arrow, `rect` highlights (their steps are kept), participant boxes
  and links, and `autonumber`'s start and step. A message line is split at its arrow by a scan,
  not a pattern, so a long line costs time in proportion to its length.
- **Class, state and C4 diagrams go through the PlantUML reading.** Mermaid writes these almost
  as PlantUML does, so the few spellings that differ are rewritten line by line (`Shape~T~` as
  `Shape<T>`, `class A["Label"]` as `class "Label" as A`, `<<interface>> A` and an annotation
  inside a body as a stereotype, `note for A "…"`, `RelIndex` as `Rel`) and PlantUML's parser
  does the rest. A class diagram then has the same uml kinds, members, associations and
  multiplicities a PlantUML file gets; a C4 diagram the same kinds, boundaries and, for
  `C4Dynamic`, numbered steps. A state diagram's transitions become `uml:transition` and a
  `<<choice>>` `uml:decision`, where the PlantUML import still writes plain lines with an open
  arrow and a `decision`; changing that for PlantUML is its own change. A `--` between a composite
  state's concurrent regions is reported, and the regions are drawn as one state's contents.
- **An ER diagram is the er library's kinds.** An entity holds its attributes as `er:attribute`
  elements, the type as the classifier and the comment as the description; `PK` is `key`, `FK`
  `foreign`, and each `UK` attribute an alternate key of its own (`AK1`, `AK2`, … in its entity),
  since Mermaid does not say which unique attributes go together. A relationship is `er:relates`,
  each crow's foot (or its words, `zero or more`) the multiplicity at its end; `--` (and `to`) is
  identifying, `..` (and `optionally to`) not, as Mermaid defines them: most Mermaid files write
  `--` by habit, so most imported relationships are identifying, and their targets drawn as weak
  entities.
- **Mindmaps, requirement and architecture diagrams have small readers.** A mindmap is a tree of
  `process` elements joined by lines without arrowheads, each shape as Mermaid draws it, laid out
  to the right, as the PlantUML import reads a mindmap. A requirement or an element of a
  requirement diagram is a `uml:class` with its keyword as the classifier (`«requirement»`, as
  SysML draws one) and its fields as attributes; `satisfies`, `traces` and the other relations
  are `uml:depends` lines with SysML's keyword as the classifier (`classifier "satisfy"`, drawn
  «satisfy»); `contains`, which SysML draws as nesting, is reported and kept as a dependency too.
  An architecture diagram's services are
  components (a `database` icon a database, `cloud` and `internet` a cloud, `disk` a cylinder; the
  icon kept as a property), its groups groups and its junctions unnamed small circles. The report
  says what is left out: the side an edge leaves from (`L`, `R`, `T`, `B`, left to the layout), a
  group's icon, and an edge from a `{group}`, which starts at the service.
- **Charts are refused by name.** Pie, gantt, git graph, journey, timeline, quadrant, XY, sankey,
  block, packet, kanban, radar, treemap and the other types draw no elements and lines between
  them; the report says the type is not supported, and nothing is imported.
- **Content detection is careful.** A file with an unknown extension is Mermaid when a line starts
  with `flowchart` or `graph`, as before, or when its first line is another type's header that no
  other text starts with (`sequenceDiagram`, `erDiagram`, `C4Context`, `xychart-beta`, `gantt`),
  not a plain word such as `pie` or `info`.
- **A late or repeated declaration is kept or reported.** A requirement block after a relation
  that named it still gives it its keyword; a service or an ER attribute named twice, and a group
  declared after a service was put in it, are reported.
- **Styling is reported.** `classDef`, `class`, `style`, `:::` classes, `click`, `link` and the
  C4 `Update…Style` calls are listed in the report and not applied.
