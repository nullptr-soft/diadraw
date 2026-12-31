# Alignment guides

While you drag a box, it lines up with the boxes around it. It snaps onto a line of another box
when it comes within 6 pixels of it:

| The dragged box's               | Snaps onto another box's        |
| ------------------------------- | ------------------------------- |
| Left edge, centre or right edge | Left edge, centre or right edge |
| Top, middle or bottom           | Top, middle or bottom           |

A thin rose line then runs between the boxes it lines up with, a little past each end. A small
cross marks where each box meets the line, so you can see which boxes it matched.

- Several lines can show at once: a box as wide as the one above it lines up on the left, the
  centre and the right.
- The reach is the same on screen at every zoom.
- Letting go writes the lined-up position, as any move does (`pin db at 300, 80`). See
  [Moving boxes](moving.md).

## What lines up with what

| You drag                                       | It lines up                                                              |
| ---------------------------------------------- | ------------------------------------------------------------------------ |
| One box                                        | By its own outline, or the outline of its turned shape when it is turned |
| Several selected boxes, or a group             | By the box around all of them                                            |
| A note, a text, a legend or a box `at` a place | With the boxes and the other decorations                                 |
| A box inside its container                     | With the container's own edges too                                       |

- Boxes that move together never line up with each other.
- Lining a box up with its container's edges is how you give it the same margin as its
  neighbours.
- A box never lines up with what is inside it.
- Ports, rows of a table and boxes drawn on another box's edge or on a line are not lined up
  with. They move with what they belong to.

## When there are no guides

Guides work for every plain drag in every view, except these:

| The drag                                           | What places the box instead                           |
| -------------------------------------------------- | ----------------------------------------------------- |
| A lifeline of a sequence view                      | The order of the lifelines                            |
| A box on its way into or out of a container        | The layout. A `layout fixed` view shows guides for it |
| A drag with Option held (Alt on Windows and Linux) | The layout, which places the box by its neighbours    |

## With the grid

When the grid shows, a guide wins on the axis it lines up on, and the grid still applies on the
other one. Lining up with a box that is off the grid puts yours off the grid on that axis too. See
[The grid](grid.md).

## Turning guides off

Hold Command (Ctrl on Windows and Linux) while you drag to drop a box exactly where you let go,
lined up with neither the guides nor the grid.

To turn guides off for good, choose **View ▸ Snap to guides**. Like the grid, it is a setting of
the app, not of the drawing: it writes nothing into your text, and DiaDraw remembers it when you
restart. Guides are on until you turn them off.
