# The grid

The grid helps you line boxes up by hand. It is drawn behind the diagram as faint dots, with a
stronger dot every fifth step. Zoomed far out, the lighter dots fade away first.

| To                    | Do this                                                                                                    |
| --------------------- | ---------------------------------------------------------------------------------------------------------- |
| Show or hide the grid | Choose **View ▸ Show grid**, press ⌘' (Ctrl+'), or use the grid button in the canvas's bottom right corner |
| Change its step       | Choose 5, 10, 20 or 40 in **View ▸ Grid spacing**. That shows the grid too                                 |

The first time you open DiaDraw, the grid shows with a step of 20. After that the app remembers
what you chose, also after a restart. Hide the grid to drag freely, and show it again to return to
the same step.

The grid is a setting of the app, not of the drawing. Changing it leaves your diagram's text and
the positions in it untouched.

## What lands on the grid

While the grid shows, what you do on the canvas lands on it:

| What you do                                   | Where it lands                                     |
| --------------------------------------------- | -------------------------------------------------- |
| Move a box                                    | Its top-left corner goes to the nearest grid point |
| Resize a box in a `layout fixed` view         | The corner you drag goes to a grid point           |
| Resize a box in another view, or a turned box | Its width and height become whole grid steps       |
| Bend a line in a `layout fixed` view          | The bend point goes to a grid point                |
| Drag a line's end along the side of its box   | It stops where a grid line meets the side          |

A moved box gets grid numbers in its line: `pin db at 260, 240` with a step of 20. Inside a
container the point [counts from the container's corner](moving.md), so the numbers there are the
grid's only when the container is on the grid too.

In the views with an automatic layout, the layout decides where a resized box goes and only its
`size` is written. That is why the size is what lands on the grid there.

See [Moving boxes](moving.md) and [Resizing and rotating](resize-and-rotate.md).

## What does not

| What you do                                         | What happens                                                 |
| --------------------------------------------------- | ------------------------------------------------------------ |
| Move a box into line with another box               | The [alignment guide](alignment-guides.md) wins on that axis |
| Move a box into another container                   | The layout places it, except in a `layout fixed` view        |
| Resize with Shift held, which keeps the proportions | The size is not snapped                                      |
| Turn a box                                          | It keeps its own steps of 15°                                |
| Drag with Option held (Alt on Windows and Linux)    | The box is placed by its neighbours, as the layout sees fit  |
| Drag with Command held (Ctrl on Windows and Linux)  | The box drops exactly where you let go                       |

In a `layout fixed` view, a drag with Option held still writes `pin … at`. It drops the box
exactly where you let go, off the grid.
