# A draw.io ER page is imported in its notation

Once the er library had Chen's, IDEF1X's and Barker's notations, an imported Chen page still drew
in crow's foot notation until `notation er.chen` was written by hand, and then drew its attribute
ovals in a row along the bottom, since nothing placed them. The importer now writes the view's
notation where the page says it clearly, keeps each Chen oval where draw.io had it, and reads
EER's specialization circles and Barker's nested subtypes as the er library's kinds.

- **The notation goes in the view** (principle 1): how a page was drawn is presentation, as a
  `pin` is, so the import writes `notation er.chen` or `notation er.barker` in the page's view and
  nothing in the model; the model is the same either way.
- **Only on clear evidence, as the entity relation page itself** (principles 3 and 4): Chen's when
  the page has a diamond, an associative entity, a tied attribute ellipse or EER's specialization
  circle, and nothing another notation draws: no table, stacked Entity or List, no crow's foot,
  and no line straight between two entities (which Chen's notation would draw a diamond on that
  draw.io did not). Barker's when the page has Barker's nested subtypes and no table and nothing
  of Chen's. A page with marks of two (a Chen diagram with one table) gets no notation and draws
  in the library's own, as before; adding `notation` by hand still works. EER's circles are Chen's
  notation's, whose description covers the EER symbols. A page of crow's feet, the library's own
  drawing, never gets one: `notation er.crowsfoot` does not exist (principle 2).
- **A Chen oval keeps its place**: on a page that gets Chen's notation, an attribute tied to its
  owner by a line gets a `pin` with draw.io's position and size, which the notation uses where it
  draws the attribute outside its owner. In the library's own drawing the attribute is a row its
  table places, and the layout says it could not honour a row's pin, so on a page without the
  notation (and for a table row) the import writes none. Removing the notation by hand leaves the
  pins, which then say so.
- **EER's specialization circle is a category set** (principle 2: `er.category` is the one construct
  for it, #135). A draw.io ellipse marked `d`, `o`, `U` or `∪` whose lines are all plain or double
  and end on plain labelled boxes (no picture, nothing inside) beside it in the same container, one
  above it and one or more below (a union: two or more above, one below), is read as one; a lettered
  circle between arrows is a flowchart's connector, and a circle level with its boxes says nothing
  of which is the supertype, so neither is. Such a circle also makes its page an entity relation
  page, unless something on the page is another library's: a swimlane, a picture (`image`), a
  flowchart symbol, or a `shape` other than the ER palette's (`mxgraph.er.*`) and these plain ones:
  `ext`, `rect`, `rectangle`, `ellipse`, `note`, `document`, `cloud`, `cylinder`, `cylinder3`,
  `triangle`, `trapezoid`, `card`, `tape`, `callout`, `step`, `cube` and `link` (not `process`,
  `parallelogram` or `hexagon`, which beside a diamond make a flowchart page). An org chart's
  ellipse with a letter in it is no circle. The circle becomes an `er.category`: `o` is `overlap
overlapping`, a double line to the supertype (or to a union's subtype) is `complete true`, and `d`
  and a single line are the kind's defaults, so they are not written (principle 7).
- **A set's lines** (principles 3 and 4). The line to the supertype (a union's, to its subtype) is
  the set's stem, which the set draws, so it is no relationship: its label is the discriminator, the
  set's name, or without one of its own, the first label along it. Any other label on it becomes the
  set's `description`, and the import says so; a subset mark on it is no name and is counted as one
  on a subtype line is. The stem keeps no draw.io cell (the language cannot style a line the set
  draws), and the import says how many stems it read. Each line to a subtype is that subtype's
  `er.subtype` line to the supertype, `in` the set (a union's, the subtype's line to each
  supertype), keeping its labels (the discriminator's value, wherever along the line it sits) and
  its draw.io id and style. Its draw.io route is not kept, as it runs to the circle the layout
  places, and neither is where along draw.io's line its label sat (`labelAt`), which says nothing of
  the line the set draws. A subset mark as a label (`⊂` or `⊃`, its own or one along it or at an
  end) says only that the line is a subtype's, which its kind says: it is not kept as a label, and
  the import says how many it read, as no notation draws one yet. A cup (`∪`) marks a union's
  circle, not a line, so on a line it stays its label. The set's id is its stem entity's with `Set`
  (`EMPLOYEESet`; `category` when that is its name), never its name, which the kind would hide as a
  name not written; without a discriminator its name is its id, hidden.
- **Barker's nested subtypes are subtype lines** (principle 1: the model says what a subtype is;
  Barker's notation draws it inside its supertype, #154). draw.io's ER palette draws a supertype as
  an unlabelled box holding one labelled `mxgraph.er.anchor` (the name, on the left) and its
  subtypes, boxes with nothing inside them or such supertypes in turn. The box is the supertype
  entity, named by the anchor. The anchor is no element of its own, so it has no id or look to keep:
  the import says how many anchors it read so (principle 4), and keeps nothing of where the anchor
  sat, which would be a position written into the model (principle 1). Each subtype is an entity
  beside its supertype in the model, with an `er.subtype` line to it, which Barker's notation draws
  as the nesting again. The lines have no draw.io cell, so the draw.io export, which writes the
  library's own drawing for this notation, draws them as lines.
- **A container's name stays clear of children placed in its header** (principle 1: where the name
  goes is the renderer's, worked out from the boxes, so nothing of it is written in the model). This
  is the renderer's, for every named container drawn as a styled shape or a boundary, in any view
  with pins: the layouts leave a header clear, but children pinned by hand or by an import can reach
  into it. When one covers the name, the name moves along the header row to the gap between children
  nearest where it was that holds it; failing that, to the top of the room below the children. A
  child that does not reach the name (a corner badge) leaves it where it is. An imported Barker page
  shows its supertype's name beside its subtypes this way. UML containers (packages, nodes, states)
  draw their names in their own notation and are not moved.
- **draw.io's `inherit` colour is no colour** (principle 4): `fillColor=inherit` and
  `strokeColor=inherit` (and `fontColor`) mean the container's, which the import now looks up, and
  leaves to the default where no container sets one; before, `inherit` was kept as the colour and
  drawn black.
- **Not done**: IDEF1X pages are not read as entity relation pages yet, so they get no notation:
  their marks are composed of plain draw.io parts (oval line ends with `P`, `Z` or a number as a
  label, the key area as a row's bottom border, `(FK)` and `(AK1)` in a row's name, a category's
  circle with one or two separate line shapes under it), and reading them is a change of its own.
  The draw.io export writes a category set's circle and its lines to the supertype directly, not
  the circle draw.io had.
