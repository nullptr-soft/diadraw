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
- **Leaves only.** Containers are not turned (their children would have to turn with them), nor
  are sequence participants; such a `rotate` is reported in `ignored_hints`. Decorations (notes,
  text, boxes) are not turned either.
- **Rendering.** A turned node's `<g class="dd-node">` gets `transform="rotate(D cx cy)"`, so its
  label turns with it, as in draw.io, and the native display lists already apply SVG transforms.
- **Canvas.** The shared C++ canvas resizes in every view, containers included, and has a rotate
  handle off the top-right corner; a turn snaps to 15° steps within 5°, otherwise whole degrees.
  Resizing a turned node works in its own frame and keeps the opposite corner where it is on screen.
  Shift keeps the proportions: one factor for both sides (the larger the pointer asks for, so the
  box reaches it), not snapped to the grid, since grid steps rarely keep a ratio. The web canvas has
  the same handles; their geometry is in `src/apps/web/src/canvas-geometry.ts`, tested with the C++
  canvas's cases, so both write the same. It also has the grid, snapping as the native shells do;
  the setting (shown, step) is kept in the browser's storage, as macOS keeps it in user defaults,
  never in the text. The grid is an SVG layer under the drawing, spread over the whole canvas, with
  the drawing's background moved under it.
