# A port is a child of kind `port`

A port was a clause of its own, `port http north` in an element's body, stored beside the
element's children in `Element::ports` with an `Endpoint::port` to reach it. It is a child element
now, of the built-in kind `port`: `http = port` in the body, `a.http` as a line's end as before, and
its side a style key, `style a.http { side north }`.

- **Why** (principles 2, 3 and 6): a port is something a diagram has, with a name, a label, tags,
  a style and its own lines, which is what an element is. As a clause it could carry none of that,
  needed a second path through every reference, rename, patch and importer, and a UML port could
  not be a kind built on it. A child is declared, renamed, styled and removed as every other.
- **Its side is presentation**, so it is a style key rather than a word in the declaration. Without
  one a port goes to the side its first line arrives from. A `pin … at` (a drag on the canvas)
  slides it along its `side`, or without one moves it to the nearest side, so the two never
  disagree. A `side` on something that is not a port is a warning.
- **A port sits on its owner's edge and holds nothing.** A top-level port and a port with
  children are errors, in the language and in the model's operations. An owner with ports is not
  drawn as a container because of them, and a view that draws the owner draws its ports, unless
  it excludes them. A port is never drawn without its owner: a view that names one, or reaches
  one as a neighbour, draws the owner with it, and one whose owner is excluded is left out. A
  sequence has a lifeline only for a port a step names.
- **The old clause is an error** that shows the child and the style rule to write, as the member
  keys were (principle 2 rules out two spellings, and principle 9 allows an error before 1.0.0, which
  is honest here since the port and its lines are gone). The file still opens, without the port.
- **Layout** places ports after the engines (`place_ports`): it spreads them on each side, ends
  their lines at the port's outer edge, and reroutes a line that would cross the owner to get
  there. The port's name is drawn outside, beside it, away from where its line turns. These
  names are not yet checked against line labels.
- **Ports on one side keep the order they are declared in** (principle 5). A port used to sit where
  the layout first ended its line, so a relayout, or a pin that moved a box, could swap two ports
  nobody touched. Now the ports without a pin take those places in declared order, a pinned one
  keeping its own, and the layered engine weighs where each line leaves its port when it orders a
  layer (a line at a port on the side the flow leaves or enters by), so the boxes the lines lead to
  come in that order too. The order is the model's, as a layer starts in the order its boxes are
  declared; a view changes it with a `pin`. The other layouts do not reorder boxes for it, and in a
  fixed view two lines may cross where the ports used to follow them.
- **Importers**: PlantUML's `port`, `portin` and `portout` in a component become children of kind
  `port`, and so does a small empty square on a shape's edge on a draw.io page with components.
  `port`, `north`, `south`, `east` and `west` are no longer keywords.
- **A port may be unlabelled** (December 2026), as UML allows an unnamed port (UML 2.5.1,
  11.3.4). It is written with an empty label, `p = port ""`, the one way any element is written
  without a label of its own (see [the reference's terms](../dsl/README.md)), and the apps write
  that for any element when its Name is cleared on the canvas or in the inspector (before,
  the canvas dropped the edit and the inspector put the identifier back). A port without a label,
  `p = port`, still draws its identifier: making it draw none was rejected, because the model
  cannot tell `p = port` from `p = port "p"`, so the same model would draw two ways (principles 3
  and 5) and the printer would drop a label written as the port's own identifier.
- **A shape does not size a port** (December 2026). A port the document gave another `shape` (a
  style block's, or a declared kind's built on `port`) was measured as that shape with its name
  in it, so `shape rhombus` turned a 14 px port into a diamond as wide as its name, over its
  owner. A look line changed how large the port was and moved what was around it (principle 5),
  and one word gave a port two ways to draw its name (principle 4). Now a port keeps the size its
  kind gives it (the built-in `port`'s 14 px, a library kind's `width` and `height`) whatever shape
  draws it, a stick figure, a frame and a library drawing included, and its name goes beside it.
  A view's `size a.p W, H` makes one larger. The keys that place a shape's label therefore move
  the name of no port drawn with its name beside it, and warn on every port; before, they moved
  the name of a port with another shape, and a kind's block said nothing while any port had one.
  A library kind built on `port` without a size, and on another shape than `port`, still holds its
  name, with or without a shape, as [How a kind is drawn](../libraries/kind-looks.md#size) says; the
  warning on its label keys is a false one, as it was before.
