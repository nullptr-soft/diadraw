# An element with children shows its compartments above them

An element with children was drawn as a container, and a container drew no compartments: a state's
`behavior` lines, a class's members and the lines of a document's own kind vanished from the picture
as soon as the element held something, without a message. That went against principle 4, and it kept
interface lists off `uml:component` (#126), as components usually hold others.

- **Name, compartments, children, in one frame.** It is how UML draws a composite state and a
  class with nested classifiers: compartments one under the other, the last one holding the
  elements. The frame grows for its lines, and the layout starts the children under them.
- **A pin inside still counts from the frame's corner,** as
  [every nested pin does](a-nested-pin-counts-from-its-container.md). So a child pinned near the top
  is drawn over the lines, as it is over a state's name. Counting from under the lines would move
  every pinned child when a line is added.
- **Every kind, by its lines** (principle 8). What decides is whether the element has a compartment
  line, not its kind's name, so a document's kind gets it as UML's do. A compartment its kind draws
  even when empty does not count: a `uml:class` with children and no members keeps the dashed
  boundary with its box in miniature, and existing diagrams of that kind do not change.
- **The UML kinds that have a container drawing keep it** (a package's folder, a node's cube, a
  state's rounded box), with the compartments under the name. One its kind puts in the corner is above
  the name, as without children, and in a package in the corner of the body.
- **The other frames fill only their name and compartments.** Their text is in the colours the
  element has without children, which may be white on blue, so it needs that fill behind it. The body
  is unfilled, or takes `bodyFill`, as a UML container's is.
- **It is the box the element is without children, opened up.** So, as that box does, it shows the
  classifiers over the name, and neither the type of a C4 or a built-in kind (`[Container]`) nor a
  library kind's icon (an `aws:region`'s flag). A `c4:node` keeps its `x3`.
- **Not done**: a `frame`, a `swimlane`, a `table`, a loop, an octagon or a folder a kind gives, and
  an element with a look of its own under the `drawio` theme still leave the lines out (see the
  backlog), and so does the draw.io export for a kind whose lines are not a class box's rows.
