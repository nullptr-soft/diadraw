# A container can flow its own way

- **A view statement, `layout of api direction right`.** A direction is how a view is drawn, so
  it lives in the view (principle 1), and the view already has one construct for its flow,
  `layout`; `of` scopes it to one container's children, as `view … of shop` scopes a view to
  `shop`'s (principles 2 and 3). The owner picked this spelling over a statement of its own
  (`direction api right`). It lowers to a `DirectionHint`, so it follows a rename and goes with
  its container as the other hints that name an element do.
- **Only the direction.** The algorithm and the spacing stay the view's: a `spacing` after
  `layout of` is a warning that says so, and a missing direction is an error. `layout of x tree`
  could come later on the same statement.
- **Inherited down the tree.** The children of a container flow its own way, else the way the
  level the container sits in flows, up to the view's direction. Mermaid draws a nested subgraph
  without a `direction` the same way.
- **Layered only.** The layered engine lays out each container's children from the innermost out
  already; each level now runs in its own orientation and turns its result into the picture's
  frame before the level above places it, so a container's size is its final width and height
  whatever its direction. With every level flowing one way the picture is the same as before.
  Lines between levels are routed afterwards around the boxes, as before. Each pair of an `order`
  hint is placed across the flow of the level that holds both (their nearest common container),
  so `hint_satisfied` and the constraint pass judge it by that level's direction
  (`FlowDirections`, which the engine reads too); an order whose pairs sit in levels that flow
  different ways is reported rather than re-slotted. The other algorithms have one direction for
  the view, and `FlowDirections` ignores `layout of` there.
- **Warned when it moves nothing.** In a view laid out by another algorithm; for the view's own
  scope, whose children are the view's top level (the warning names `layout layered direction …`,
  the one way to say that); and for an element the view does not draw or draws nothing inside,
  as `resolve_view` decides.
- **The cost.** A view where every level flows one way draws as before, in the same time. Nested
  levels that flow different ways lose the shared layer coordinates the router's grid relies on,
  so the lines between levels (routed afterwards by `shortest_orthogonal_by`) cost more: four to
  eight times on synthetic views of 240 boxes and 75 such lines. Bounding the router's grid is a
  backlog item.
- **Mermaid's subgraphs are `group` elements.** A view can only name an element, and a Mermaid
  line may end on a subgraph's id, so each `subgraph` now imports as `id = group "Title" { … }`
  rather than an unnamed `group "Title" { … }` block: its nodes are its children (`one.a1`), a
  line to its id ends on it, and its `direction` is the view's `layout of` (left out for an empty
  subgraph, which has nothing to flow). Mermaid ignores a subgraph's direction when one of its
  nodes links outside it; DiaDraw keeps the direction the file asks for, and the import report
  notes each such subgraph.
