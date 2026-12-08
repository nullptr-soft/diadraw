# Connectors are drawn by the view

A flowchart connector (Ecma-4's circle, draw.io's on-page and off-page references) is a way of
drawing a line, not a step: `connector "A" err -> read` in a view draws that line as a pair of
circles labelled A, and a line to a step the view leaves out as an off-page pentagon at the end
it shows.

- **Why** (principle 1): the flow from `err` to `read` is one fact. An `fc.connector` kind would
  have cut it in two in the model, so a view that shows both ends could not draw the line whole,
  and every other view would inherit the cut. As a view hint the model keeps one line and each
  view decides how to draw it.
- **One statement for both shapes** (principle 2): whether the view shows both ends or one is a
  fact about the view, so one `connector` draws a pair or an off-page connector as the view's
  members decide, rather than two statements that must agree with `include` and `exclude`.
- **The label is required**: it is what ties a pair together, and a generated one would shift
  when another connector is added (principle 5).
- **The line is named as a route names it** (by its name, or its ends and `#n`), and the patcher
  keeps a connector in step with its line as it does a route: removed with it, rewritten when it
  is renamed or reconnected.
- **Not done**: off-page connectors are opt-in, one statement per line. Drawing them for every
  line that leaves a view is left. The draw.io importer joins same-labelled references into one
  line with a `connector` (see the importer's section below).
- **With line ends, ports and lines on lines**: each short line draws the end it touches (its role,
  multiplicity, qualifiers and marks) and none of the other's, so a diamond is never drawn at a
  connector (principle 1: the line's meaning stays at its elements). That holds for marks from a
  style or the kind too. Only the direction shows at a connector: a part repeats the arrowhead the
  line has at the other end (a classic, open or filled block one, the same test in the SVG and the
  draw.io export), so an off-page connector still says which way the line goes, both ways for `<->`.
  A hollow triangle is UML's generalization, a mark of its own, and is not repeated. The test is by
  shape, so a kind that draws its direction as some other mark (BPMN's `message` and its hollow
  head, an `async` half arrowhead) is not repeated either; a kind saying which of its ends is a
  direction is left for later. An automatic layout puts connectors in their end's container and
  lanes; a fixed one leaves those as drawn. A line to a port leaves from the port. A line or a link
  `on` a line drawn as connectors ends on its short line at the source, in the SVG and the draw.io
  export alike. A connector on a line that ends on a line has no end to stand at: the view draws the
  line whole and says so (principle 4).
