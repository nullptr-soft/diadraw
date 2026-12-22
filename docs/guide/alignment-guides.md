# Alignment guides

While you drag a box, it lines up with the boxes around it. When its left edge, its centre or its
right edge comes within a few pixels of another box's left edge, centre or right edge, it snaps
onto that line, and the same goes for its top, middle and bottom. A thin rose line then runs
between the boxes it lines up with, a little past each end, with a small cross where each box
meets it, so you can see which boxes it matched. Several lines can show at once: a box as wide as
the one above it lines up on the left, the centre and the right.

Letting go writes the lined-up position, as any move does (`pin db at 300, 80`). See
[Moving boxes](moving.md).

Guides work for every plain drag in every view, except a sequence view's lifelines:

- **One box** lines up by its own outline (the outline of its turned shape, when it is turned).
- **Several selected boxes**, or a group, line up by the box around all of them. They never line
  up with each other, since they move together.
- **A note, a text, a legend or a box `at` a place** lines up with the boxes and the other
  decorations.
- **A box dragged into or inside a container** can line up with the container's own edges, which
  is how you give a child the same margin as its neighbours. A box never lines up with what is
  inside it.

Ports, rows of a table and boxes drawn on another box's edge or on a line are not lined up with;
they move with what they belong to.

The reach is the same on screen at every zoom: 6 pixels. Option-drag (Alt on Windows and Linux),
which places the box by its neighbours, does not snap to guides: the layout decides where it goes.

## With the grid

When the grid shows, a guide wins on the axis it lines up on, and the grid still applies on the
other one. Lining up with a box that is off the grid puts yours off the grid on that axis too. See
[The grid](grid.md).

## Turning guides off

Hold Command (Ctrl on Windows and Linux) while you drag to drop a box exactly where you let go,
lined up with neither the guides nor the grid.

To turn guides off for good, choose **View ▸ Snap to Guides** on macOS, **Snap to Guides** in the
menu on Windows and Linux, or **View ▸ Snap to guides** in the web app. Like the grid, it is a
setting of the app, not of the drawing: it writes nothing into your text. On macOS and in the web
app the choice is remembered; it is on until you turn it off.
