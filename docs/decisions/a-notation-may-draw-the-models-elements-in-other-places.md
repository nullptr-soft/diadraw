# A notation may draw the model's elements in other places

Chen's notation draws an attribute as an oval outside its entity and a binary relationship as a
diamond, IDEF1X's puts an entity's key attributes first, above a line, and Barker's draws a subtype
inside its supertype. In the model an attribute is inside its entity and a binary relationship is
one line, as crow's foot notation draws them, and a notation never changes the model.

- **A drawing of the view, not a second model**: after the view is resolved and its notation's
  art is chosen, `draw_in_notation` rewrites the resolved view for drawing. Elements and lines it
  adds have ids and kinds starting with `~`, which no document can write: `~<attribute>` for an
  attribute's join line, `~<line>` for a line's diamond and `~<line>:source` and `~<line>:target`
  for its halves. The document, the outline, the inspector and the patcher keep the model.
- **Said by the library, not the core** (principle 8): the manifest says what moves, with kind
  keys `attached`, `hidden` and `keyArea` and relationship keys `node`, `nest`, `participation`,
  `sourceArrows` and `targetFacts`. The core knows no notation by name.
- **One spelling for an end's drawing**: `endArrows` and `sourceArrows` take an object for each
  multiplicity, `{ "arrow", "fill", "text" }`, as `marks` take `{ "text" }`; the bare arrowhead
  name `endArrows` took before is an error that shows the object (principle 9, before 1.0). A
  line drawn as a node names a kind of the library (`"node": "relationship"`), so the diamond is
  drawn once, as the notation draws that kind. The element style key `double` draws a second
  outline inside the first (Chen's weak entity, multivalued attribute and identifying
  relationship), as `double` already draws a line twice.
- **Notation-only** (principles 1 and 2): `attached`, `hidden`, `keyArea`, `node`, `nest` and
  `participation` are set in a notation; on a kind or relationship kind itself they are errors,
  since the library's own drawing draws the model as written.
- **Weak from identifying**: a relationship kind's `targetFacts` gives the target of an
  identifying line the fact `weak` while drawing, so a notation's `factStyles` draw it (Chen's
  double box, IDEF1X's rounded corners). It is not written in the document, since the line says
  it.
- **draw.io keeps the model**: draw.io's cells are the model's elements and lines, and its
  importer reads Chen's ovals and diamonds back as attributes and relationships. A page drawn in a
  notation that uses these keys is exported in the library's own drawing, laid out without the
  notation, and `diadraw render` says so in a note; one that only changes looks keeps them. The
  choice goes by the notation, not by what a view holds, so adding one subtype line does not
  change how a whole page exports.
- **Nothing shown is lost** (principle 4): a hidden kind's element that a drawn line ends on or is
  `in` is drawn after all, so Barker keeps the category set of subtypes it could not nest (into a
  supertype whose attribute rows make it a table). A line drawn as a node keeps its look: a
  style block naming it draws both its halves, and the node, which carries the label, draws the
  label's look the line resolves to (its kind's, the rules' in their usual order, its own) and
  its classifiers; what ends on the line, or is `on` it, goes to the node. A subtype line that
  shows something of its own (a label, a classifier, a tag, its own style, an end clause, a style
  block naming it, a note `on` it or a line to it) or is in a set something else needs (a note
  `on` the set, or another of its lines kept drawn) is not nested, and its category set is drawn
  with all its lines. Any tag keeps a line drawn, whether or not a rule picks it: which rules
  reach a line is the view's business, and a tag is the model's.
- **Not done**: IDEF1X's entity name above its box, Barker's half-dashed optional lines and the
  `n-m` cardinality text, Chen's associative entity as a diamond in a box, and selecting the
  model line from a Chen diamond on the canvas; Barker's nesting of subtypes into a supertype
  with attributes (the table layout holds rows alone); and the export's note in the editors,
  which only `diadraw render` and the Python and Node bindings give so far.
