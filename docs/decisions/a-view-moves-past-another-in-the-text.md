# A view moves past another in the text

- **The order of the views is the order of the text.** The first view is where a diagram opens, and
  what the command line and the packages draw when no view is named. The lists of views show the
  same order, so it needs no property of its own.
- **The edit names the two views** (`moveView` with `id` and `past`): the view goes right after the
  other one when it came before it, else right in front of it. A step of one place and a drag over
  several are the same edit.
- **Only the view's own lines move,** with their comments, as for
  [a shape](move-up-and-down-change-the-order-in-the-text.md). A `style` block or the model between
  two views stays where it is. Where no such patch is possible, the app refuses the move with a
  message: when a comment on several lines ends on the line a view starts on, or when a view's block
  has no `}`, because what follows it would become a part of it.
- **A view that the text does not write has no place in it.** That is the default view, or the view
  of a scenario that no view draws. The menus list it, but its commands are off and it can't be
  dragged. Writing it into the text for a move would be a second edit that nobody asked for.
- **The list drags with pointer events,** because HTML drag and drop does not work in the desktop
  app's window on Windows. A finger scrolls the menu, so on a touch screen the commands do it.
