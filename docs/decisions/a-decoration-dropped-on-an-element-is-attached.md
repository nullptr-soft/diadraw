# A decoration dropped on an element is attached

- **The drop writes the side the pointer is toward:** `note "Hi" right of api`, in place of the
  anchor it had. Detaching a note was a drag, and attaching it again meant writing the anchor by
  hand. While the note is dragged, the element is outlined and the side it goes to is marked, since
  the layout, not the drop, says exactly where on that side.
- **⌘ or Ctrl held at the drop pins it there,** on top of an element too, as it keeps other drops off
  the grid and the guides.
- **An element with others drawn inside takes one only near its border,** within 12 pixels on the
  screen. Its inside is mostly empty space, where people put notes down.
- **A port takes one on the edge it is drawn on.** It is too small to point at a side of, and on the
  other sides its owner is in the way. A table's row takes one on its left or right, as other rows
  are above and below it.
- **A box is never attached.** It goes around elements or at a point, never beside one.

A drop that writes a point is described in
[A dragged decoration is pinned at a point](a-dragged-decoration-is-pinned-at-a-point.md).

Revisit if people want to put notes down on elements often: then ⌘ should attach, and a plain drop
pin.
