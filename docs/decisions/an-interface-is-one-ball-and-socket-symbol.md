# An interface is one ball-and-socket symbol

A `uml:interface` that lines provide and require is drawn from those lines: a ball where the
`uml:provides` lines end, a socket where the `uml:requires` lines end, and a ball in a socket when
both do. The language gains nothing: the model already said who provides and who requires each
interface. Confirmed by the owner in December 2026, against the alternative below.

- **Why** (principles 1, 2 and 7): what UML's ball and socket say (this element realizes the
  interface, that one uses it, and the one gets it from the other) is exactly what the two lines
  to one interface say. A view decides that it is drawn as a ball, a socket or a box. A new
  keyword, or a view statement to join a ball to a socket, would be a second way to say it.
- **One symbol per view.** An interface is one node, so in a view its providers and requirers all
  meet at it: UML 2.5.1's channeled ball-and-socket (11.2.4, figure 11.9). Lines from one side
  share a socket; lines from another side get their own. A ball and a socket of the same interface
  are never drawn apart in one view.
- **The alternative** drew a ball or a socket on each line, with an explicit `uml:connects` line to
  join them. It would let a ball and a socket of one interface stand apart, but three statements
  would have to agree for one joined symbol (principle 5), and every layout engine would have to
  place the balls and sockets as stubs, which none does.
- **The lines' looks.** A line to an interface drawn as a ball or a socket is plain, as UML draws
  it; one to an interface drawn as a box of its members is a realization (provides) or a
  dependency (requires). The look goes over the line kind's and under the style blocks.
- **Layout.** A requiring line is laid out from the interface, so that a ball in a socket comes
  between its provider and its requirer; its route is turned back to run as written.
- **A line that provides or requires anything but an interface** is a warning (principle 4): it
  has no ball or socket to end at.
- **The editor** writes the same three statements: Add Provided Interface and Add Required
  Interface add an interface beside the selected element, or beside a port's owner, with its line
  (and `use "uml@^1"` when there is none), as one change; Provided ⇄ Required switches the line's
  kind. A line drawn on the canvas to or from an interface is written `-[uml:provides]->` from a
  class, component, part, port, node, device, execution environment or artifact (the manifest's
  `connects`, which may now name a built-in kind such as `port`); from anything else, such as a
  comment, another interface or a built-in `component` (which the uml library's own `component`
  shadows in `connects`), it stays a plain line, since the line cannot say what it means. The
  commands take any element: choosing one says what the person means.
- **Joining on the canvas:** an interface drawn as a ball or a socket, dragged onto another, joins
  it, in one change: the lines that provide or require the dragged interface (also through a declared kind such as `kind uses = uml:requires`) move to the other one, except a line
  that repeats one already there word for word, with no name and nothing on it, which goes; then
  the dragged interface goes too, unless something else still names it or it says more than its
  name (for example a description, tags, a style block, a note or hint by it, a line of another kind, or another view that includes it by name).
  Dragging a joined symbol apart is refused by having no gesture for it, so an interface is never
  copied; a line's end can still be dragged to another interface. Two that the view draws only
  provided (two balls), or only required (two sockets), do not join: the canvas does not offer it
  and the drop just moves the interface, and the editor refuses the join. UML lets several elements
  provide one interface (2.5.1, 11.2.4, the "channeled" ball), but a join is a connection, and
  this one would put nothing on the other side, so it is far more likely a slip than a model. The
  owner chose this in December 2026 over also warning in lowering about an interface that only has
  providers: that text is valid UML, so the language keeps it and only the gesture changes.
- **Import and export:** draw.io's `lollipop`, `requiredInterface` and
  `providedRequiredInterface` shapes import as interfaces, their plain lines as `provides` or
  `requires` (by the shape, and for a ball in a socket by the side the line comes from), and an
  interface drawn as a ball exports as them. draw.io's sockets open one way only, so a socket
  that DiaDraw draws on two sides exports turned to the side most of its requiring lines come
  from. Mermaid's and PlantUML's lollipops (`()--`, PlantUML's half circle `))--`) and PlantUML's
  lines to a `() x` interface (plain, a socket `-(`, a dashed use `..>`) import the same way,
  instead of being dropped; PlantUML's one symbol per lollipop becomes one interface per name.
  The draw.io importer reads a `halfCircle` or hollow `oval` end as `requires` or `provides` only
  on a line to an interface, so an imported plain ellipse draws no warning. A small circle at such
  an end on a page with components is an interface too: draw.io's component templates draw the
  ball and socket that way, by the lines' ends on an unpainted circle.
- **Layout cost:** when components require each other's interfaces in a cycle, the layered engine
  now breaks that cycle and lays out a deeper graph, which is measurably slower on large
  diagrams (3.7 times at 120 components in the review); acyclic designs and the corpus are not.
