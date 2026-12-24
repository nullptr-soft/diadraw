# A category set and an exclusive arc are shapes drawn from the lines `in` them

ER's specialization (an EER circle, an IDEF1X category cluster) and Barker's exclusive arc group
lines, not elements: a category set holds the lines between its subtypes and their supertype, an
arc the lines of which one holds for each instance. Both use `in` on the lines, as a UML
generalization set does, and each is an element (`er.category`, `er.arc`), so it has a name,
facts and an id that the lines name.

- **Two base shapes, not two kinds the core knows by name** (principle 8): `category` and `arc`
  say how such an element is drawn, and a library kind (the er library's) or a document's kind
  picks them, as `swimlane` makes a group a lane.
- **The element the set's lines share decides how it is drawn** (`shared_end` in the model): the
  end most of them have in common, a target before a source, the first written before a later
  one, so the same lines always give the same drawing whatever a view shows (principle 5). Lines
  that share their target are a specialization, the supertype above; lines that share their
  source are a union (EER's category), several supertypes above one subtype, and the circle shows
  a cup. A union is read from the lines, not stored as a fact, so the two cannot disagree.
- **A category set is a node of the layout.** Each line runs from its other end to the circle,
  and one more edge, the stem, joins the circle to the shared element, so the layered engine puts
  the set between them and the lines merge there. These edges are laid out reversed, so the
  supertypes rank above the set, as ER draws them, and turned back after layout. The stem is not a
  relationship of the model: it comes back in `Geometry::stems` under the set's id, and the canvas
  never sees it as a line. Its end at the shared element is laid out as any line's end: a row's at
  its table, from the row's side, and a port's at its owner, on the port. A line in the set drawn
  with `connector` keeps its connectors, and the one at the shared end stands beside the circle,
  so the line still reaches it.
- **What the circle shows comes from the facts the set's kind declares** (`overlap`,
  `complete`): `d` or `o`, and a double stem for a complete set, each as written or as the kind's
  default (`fact_value` over `LibrarySet::kind_facts`, which reaches the renderer as
  `RenderOptions::kind_facts`). This is the core reading two facts by name, listed as an exception
  under principle 8. A fact the kind does not declare draws nothing, as the check already says it
  means nothing: a document's kind on `group` with `shape category` declares no facts, so it draws
  `d` and a single stem, and gets the marks by being built on `er.category`. The discriminator is
  the set's name, drawn beside the circle (unless the kind hides a name not written); a subtype's
  line label is its value.
- **An arc takes no room.** It is left out of the layout graph and drawn afterwards across its
  lines, on a circle round the element all of them end at, just past that element's box, with a
  dot on each line. Its box in the geometry is round the arc, so the canvas can select it.
- **What cannot be drawn as written is a warning** (principle 4), at the element or the line,
  with what to write instead: an element `in` a set or an arc, a line in a set that does not end
  on the shared element, an arc with one line or whose lines share no element, a line that ends
  on an arc, a line `in` the set it ends on, and a set or an arc with elements inside it, which is
  drawn as their container instead. The check needs the libraries (an `er.category` is a set
  through its library's base), so it runs where the other library-aware checks do (`LibraryCheck::unknown_references`). It reads the
  library kinds as their libraries draw them, not through a view's `notation`: it checks the model,
  which has no view. A notation that draws a set's kind on another shape is not seen by it; no
  library declares one yet.
- **Only elements something is `in` are looked at**, so a view without `in` pays nothing for
  this in its layout.
- **The er library's kinds draw them**: `er.category` is built on `category` and `er.arc` on
  `arc`, which replaced the placeholder circle and square they were drawn as before this landed.
- **Not done here**: the notations (crow's foot's half circle, IDEF1X's circle over one or two
  lines, Barker's subtypes nested in their supertype) belong to the er library's notations, which
  a view picks with `notation`, and the library declares none yet; this draws the EER circle in
  every view. The draw.io export writes a set as a circle and an arc as its name, and its lines
  as written.
