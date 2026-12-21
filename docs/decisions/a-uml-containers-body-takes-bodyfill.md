# A UML container's body takes `bodyFill`

A UML kind that holds others (a package, a node, a state, an activity and the rest drawn in their
kind's own drawing) is drawn unfilled, so what it holds shows; only a package's tab took the
`fill`. Nothing coloured the body: the inspector's Fill coloured the tab, and the rest stayed
white.

- **The body takes `bodyFill`,** the key that already colours a frame's body under its tab and a
  swimlane's under its header, rather than a key of its own (principle 2, one spelling for one
  thing). It reads as there: a colour, `none` (unfilled, as without one) or `default`.
- **"Body" is everything the tab or header leaves** (principle 3, one meaning). A package's tab
  keeps the `fill`; a node's box and a state's rounded box have no tab, so they are all body,
  the state's name compartment included. A state's line under its name is a line, not a header.
- **A UML kind that holds nothing is drawn filled with its `fill`, as before.** Its `bodyFill`
  does nothing until it holds something. That a child decides which key colours the box was
  true of `fill` before this change; this change does not add to it.
- **The inspector shows Body fill only where it colours something** (`Session::takes_body_fill`:
  a frame, a swimlane, or a UML container that holds elements other than ports, not drawn from
  an imported look), or where the element already has one, so it can be seen and cleared. What
  a container holds is the model's, not one view's: a style applies in every view.
- **No warning for a `bodyFill` that does nothing,** as there is none for a frame's or swimlane's
  keys on other shapes: on a UML kind it starts to work once the element holds something, and a
  warning that comes and goes with a child would be noise. A warning like `side`'s, for a key on
  an element that can never take it, is what it would take to revisit this.
- **draw.io export leaves a UML container's body colour out.** A package's folder has no second
  fill in draw.io, and a node or state is written as its outline without it; a frame and a
  swimlane keep theirs as `swimlaneFillColor`. Writing it as `fillColor` for the kinds without
  a tab is what it would take to keep it.
