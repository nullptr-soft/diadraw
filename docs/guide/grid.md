# The grid

Turn on the grid to line boxes up by hand: choose **View ▸ Show grid** (⌘' or Ctrl+'), and its
step under **View ▸ Grid spacing**. The grid is drawn behind the diagram as faint dots, every 10
diagram units by default, with a stronger dot every fifth step. Zoomed far out, the lighter dots
fade away first.

While the grid shows, what you do on the canvas lands on it:

- **Moving a box** puts its top-left corner on the nearest grid point, so the `pin … at` line
  it writes has grid numbers (`pin db at 260, 250` with a 10 grid). See [Moving boxes](moving.md).
  Where it lines up with another box, the [alignment guide](alignment-guides.md) wins on that axis.
  A box moved into another container is placed by the layout instead, except in a `layout fixed`
  view.
- **Resizing a box** in a `layout fixed` view puts the corner you drag on a grid point. In the
  other views, where the layout decides where the box goes and only its `size` is written, and
  on a turned box, the width and height become whole grid steps instead. A Shift resize, which
  keeps the box's proportions, is not snapped. See
  [Resizing and rotating](resize-and-rotate.md).
- **Bending a line** in a fixed view puts the bend point on a grid point.

Option-drag (Alt on Windows and Linux) is not affected: the box is placed by its neighbours, as
the layout sees fit. In a fixed view, where Option-drag still writes `pin … at`, it drops the box
exactly where you let go, off the grid. Turning a box keeps its own 15° steps. Hold Command (Ctrl on Windows and
Linux) while you drag a box to drop it exactly where you let go, off the grid.

The grid is an app preference. Changing it leaves your diagram text and existing positions
untouched. Choose **Grid Size** from the menu on Linux, **View ▸ Grid Size** on Windows and macOS or
**View ▸ Grid spacing** in the web app. Choosing 5, 10, 20 or 40 units shows the grid. Hide it to
drag freely and show it again to return to the same spacing, even after restarting the app.
