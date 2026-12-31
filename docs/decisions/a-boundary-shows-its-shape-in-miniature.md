# A boundary shows its shape in miniature

An element with children is drawn as a dashed boundary round them whatever its shape (unless it is
of a UML kind that holds others in a drawing of its own: a package, a node, a state). A `database`,
a `queue`, or a container a style block draws as a `hexagon` then read as any other box once it held
something: its shape, which says what it is, was lost.

- **The boundary shows the shape in miniature in its top right corner,** 22 by 14, as far in from
  the corner as a UML component's icon (6), in the colours the element would have on its own (a
  database's blue), not the boundary's grey: it says at a glance what the element is (principle
  7, the drawing follows the notation). Three looks were mocked up: an outline in the boundary's
  grey, this one, and a larger one on every container. The owner picked this one.
- **Nothing to write.** The shape comes from the element's kind or a style block's `shape`, as it
  does for a leaf (principle 1): no key turns it on or off.
- **A plain box shows none.** A `system` or `container` is a box, as its boundary is: a miniature
  would repeat the frame. A UML class does show its box, with the line under its name
  compartment, which a boundary does not have. Shapes that frame, annotate or stand in for others
  (text, an image, a person, a push pin, a table that holds more than rows) show none.
- **A kind's own drawing wins.** A library kind with a drawing draws it in the boundary's top left
  corner (an AWS region's flag), unless a style block gives the element a shape (which then shows
  in miniature) or its label goes inside the drawing (a BPMN subprocess, a plain boundary); it
  shows no miniature, and its title is not yet sized (see the
  backlog's "Size a cloud boundary to its title").
- **The boundary is as wide as its title and the miniature.** The layout keeps it at least that
  wide, so the miniature never covers the title. Where a fixed view's box is too narrow or too
  short, or a child reaches into the header row (where the boundary moves the title to clear
  it), the miniature is left out rather than drawn over something.
- **The legend still leaves a boundary out.** It lists what the view draws as a box; a kind drawn
  only as a boundary with its miniature is not listed. Listing it is what it would take if the
  miniature turns out to need explaining.
