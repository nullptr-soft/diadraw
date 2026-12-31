# Layers are steered by `align` and `pin`, not numbered

A layered view had no way to say which layer an element goes in. `align a b c horizontally` put
elements in one layer, but only while the view flowed down or up: turned sideways, the same line
lined them up along the flow, in different layers. Nothing put an element in the first or the last
layer short of pinning it above or below each of its neighbours.

- **`align a b c` with no axis lines up across the flow**: one layer in a layered view, a row when
  it flows down or up and a column when it flows right or left, following a container's own
  `layout of` direction. `horizontally` and `vertically` keep their fixed meaning for a picture
  that must line up on the screen. A layout with no direction (`radial`, `force`) lines them up in
  a row. A new keyword (`same layer a b c`, or a `layer` statement) would have said what
  `align … horizontally` already says in a view flowing down: two constructs for one purpose
  (principle 2). Before, an `align` with no axis meant `horizontally`; the printer and the
  canvas always wrote the axis, so only hand-written lines in views flowing sideways change.
- **`pin a b first` and `pin a b last`** put the elements in the first or the last layer of their
  container. Several names may come before the word, which ends the line; anywhere else `first`
  and `last` are names, so `pin first last` pins the element `first` last. The elements at one
  end share its layer, as an `align` would, so a line between two of them runs within it, and
  others may share it too (Graphviz's `rank=min`, not `source`). A line into a first element, or
  out of a last one, runs against the flow: that is what the line asks for, so it is no warning.
  In the engine, the cycle breaking puts the first nodes before the others and the last ones
  after, and the layering gets an edge of no weight from each first node to every other node of
  its level (and to each last one), which bounds the layers without pulling the others along.
- **One end for each element.** A second `pin … first` or `last` for an element warns and the
  later one wins, as for any clause written twice. An `align` that joins a first element and a
  last one goes where the later of the two lines says, and the other is reported as not met.
- **No layer numbers.** ELK takes an absolute layer index, the literal answer to "put this
  element in layer 3". The layers are worked out again whenever the lines change, so a number
  would point at another row after an unrelated edit (principle 5); what a number is used for
  (the top, the bottom, the row of another element, below another element) the relative lines say
  and keep saying.
- **The canvas writes them.** An Option-drag that lines a box up with another box of its own
  level across that level's flow writes `align a b` with no axis, and one dropped out of its row,
  wholly before or after every box of its container along the flow, writes `pin … first` or
  `last`. A later drag that places the box another way takes it out of that line, keeping the
  other names; one along its own layer keeps it. The engine and the drag code are in the shared
  core, so every app has them.
- **Commands write them too.** Diagram › Layer puts what is selected, or every element with a tag it
  has, in the first, the last or one layer, and Let the layout place it takes what is selected out
  of every `pin`, `align` and `order`. What the view says already is ticked, and choosing it takes
  it back. The new line wins over the older ones, as a drag does; when the layout cannot meet it
  even so, the command is refused, because it would leave a hint unmet. Same layer is refused for
  elements of different containers, which `align` lines up without giving them one layer.
- **A tag stands for what the view draws with it** (`pin tag "database" last`,
  `align database tag "replica"`), in the words `include` picks with. A kind needs its tag here:
  every box of a kind is rarely one layer, and `align database` is also how a list of names cut
  short looks, so it is an error that shows the tag. Lists that can be long and grow are what a selector
  is for, so an `order`, which says each element's place, takes none. The model keeps the
  selector, and `resolve_view` gives the layout the ids. Dragging an element that a selector picks
  rewrites that line by the names of the others: refusing the drag would leave a box that cannot
  be moved, and keeping the tag would leave a hint the layout cannot meet
  ([the rule](a-gesture-leaves-no-hint-unmet.md)). The cost is that later elements with the tag
  no longer join that line; one undo brings it back. What the
  tags of one view pick is limited, so that a small file cannot ask for more than a layout can
  hold.

Not done: one layer
across two containers, which would need sibling containers' levels laid out together; and in a
grid of lanes, where each row has its own first and last layers in the engine, a check of
`pin … first` and `last` per row: the check compares the whole level, so in a level that crossing
lanes split into rows such a pin is not judged, and one the layout cannot keep goes unreported.
