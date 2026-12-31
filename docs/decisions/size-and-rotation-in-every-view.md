# Size and rotation in every view

- **Per view, as hints.** `size a W, H` and `rotate a D` are view statements (`SizeHint` and
  `RotateHint`), like `pin` and `route`: positions, sizes and routes are geometry, and geometry
  belongs to a view, so the same element can be large in a detail view and small in a context
  view. The canvas writes them; dragging a node never touches them (they do not place it).
- **Auto layouts take a size as given.** `to_layout_graph` uses the `size` instead of the
  measured size, so every engine (layered, tree, grid, radial, force) arranges the view around
  it, and sequence views use it for the participant's head.
- **A container's size is the least it takes.** A container is never smaller than its children and
  their padding, and the room its `size` adds goes to its right and bottom, so they keep their place
  under its name (P3: `size` makes a container larger and never smaller, as it does a table). One no
  larger than its children both ways does nothing and is reported in `ignored_hints` (P4: no line is
  dropped without a word). In a fixed view a pinned container takes its pin's box exactly (the pin's
  size, or else its `size`, as written), and a `pin … at … size` wins over a `size`; resizing there
  keeps writing the pin, so a fixed view stays one line per box.
- **A turned node takes the room of its turned shape.** `Geometry.nodes` keeps the unturned box,
  and `Geometry.rotations` holds the turn (degrees clockwise about the box centre, in (-180, 180]).
  Before an auto layout the engine gets the turned shape's bounding box as the node size, and the
  box is centred in the slot afterwards; a `pin … at` on a turned node is moved by as much, so
  the box lands where the pin says. Lines meet the turned outline: `clip_to_outlines` and the
  fixed layout work in the node's own frame, and a fixed route's `from`/`to` turn with the box
  (as draw.io's constraints do).
- **A container turns with everything in it, as one piece.** The owner chose this over turning leaves
  only: `rotate` then means the same for every element (P3), and a line that was reported as ignored
  has an effect (P4). Its title, children, ports, rows and
  the lines between them turn about the middle of its box, as a shape without children turns with
  its label. Turning only the shapes and keeping their text upright does not fit a wide label in a
  box on end, and turning only the frame would have it grow round upright children.
  - Each turned container is laid out upright on its own, innermost first
    (`src/layout/src/turned.cpp`), and is one turned box in the layout around it, which every engine
    already takes. Its contents are then turned into place, so turning never rearranges them, and no
    engine knows of turned containers.
  - `Geometry.nodes` and `Geometry.rotations` describe the drawing: a child's box is unturned about
    the centre it is drawn at, and its rotation is the sum of its own and its containers'.
  - Lines that cross the container's edge are routed again once their ends are in place, square to
    what they are drawn in: the page, or the turned container around. Labels on lines stay upright.
  - A hint that ties an element inside to one outside (`align`, `order`, `pin … below …`) is reported
    in `ignored_hints`: they no longer share an axis. A `pin … at` for an element inside holds in
    every layout, since it [counts from its container](a-nested-pin-counts-from-its-container.md)
    before the turn. The `via` of a line between two things inside is points of the page before any
    turn, wherever the container is.
  - At most eight turned containers turn inside each other; a `rotate` deeper than that, on an
    element with others in it, is reported.
    Each takes up to 1.41 times the room of what is in it, so without a limit the drawing grows
    exponentially with the nesting.
- **What is not turned.** Sequence participants, groups drawn round what is `in` them (lanes among
  them), arcs drawn across lines and a table's rows and ports by themselves; such a `rotate` is reported in `ignored_hints`.
  Decorations (notes, text, boxes) are not turned either.
- **Exports.** A draw.io or BPMN export is laid out without its turns (`drop_turns`): BPMN has no
  rotation, and the draw.io export writes none.
- **Rendering.** A turned node's `<g class="dd-node">` gets `transform="rotate(D cx cy)"`, so its
  label turns with it, as in draw.io, and the native display lists already apply SVG transforms.
- **Canvas.** The shared C++ canvas resizes in every view, containers included, and has a rotate
  handle off the top-right corner of a box, containers included, unless its `rotate` would be
  ignored (`unturnable`); a turn snaps to 15° steps within 5°, otherwise whole degrees.
  Resizing a turned node works in its own frame and keeps the opposite corner where it is on screen.
  Shift keeps the proportions: one factor for both sides (the larger the pointer asks for, so the
  box reaches it), not snapped to the grid, since grid steps rarely keep a ratio. The web canvas has
  the same handles; their geometry is in `src/apps/web/src/canvas-geometry.ts`, tested with the C++
  canvas's cases, so both write the same. It also has the grid, snapping as the native shells do;
  the setting (shown, step) is kept in the browser's storage, as macOS keeps it in user defaults,
  never in the text. The grid is an SVG layer under the drawing, spread over the whole canvas, with
  the drawing's background moved under it.
