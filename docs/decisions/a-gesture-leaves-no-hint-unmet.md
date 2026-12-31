# A gesture leaves no hint unmet

Editing a diagram with the mouse could end in the warning "layout hints could not be honoured",
about lines the canvas itself had written. The owner's rule:

> A GUI operation must never leave a layout hint that can't be honoured.

- **When the hints can all hold together, the layout honours them all.** A failure there is a
  mistake of the layout. Taking a hint out would lose a place someone chose for no reason.
- **When an edit contradicts an older hint, the same edit updates or removes that hint,** and one
  undo brings both back. The last thing done is what is wanted.
- **Changing a view's layout is an exception.** Hints that the new layout does not read stay in the
  text, so that changing back draws the diagram as it was.
- **Hints typed by hand can still conflict,** and the warning stays for them.

What follows from it so far:

- **A box with a `pin … at` of its own is not pushed aside.** An automatic layout pushed apart any
  two boxes less than 10 px from each other, and so took one of two pinned ones off its point. Now
  both stay, over each other if that is what the pins say, as in a fixed view. A box without such a
  pin still makes room, also in a pinned container, as before. Where that pushes the container's
  leftmost or topmost box (`grid` and `force` can), putting the container back on its point undoes
  it, and the boxes overlap: no hint is missed, so this change leaves it as it was.
- **A container's `size` goes once it does nothing.** Resizing a container to less than its children
  writes no `size` and removes the one it had, and the edit that makes the children outgrow a
  `size` removes it. This looks at the view the edit is made in: another view's text does not change
  unseen, so a `size` outgrown there is still reported when that view is opened.
- **An older `align`, `order` or `pin` beside a box lets go of what an edit moves.** Dragging `b` out
  of `order a b c` leaves `order a c`, and of two boxes each pinned beside the other the last pin
  stays. Turning a container does the same for hints that tie something in it to something outside.
  The hint changes only when that leaves fewer hints unmet, which the layout is asked: one that the
  drag keeps stays whole, and one that the layout alone fails is reported. A `pin … first` or
  `last` lets go of what an edit moves only when the edit left it unmet.
- **Making room does not undo a hint.** A box that must make room for another is pushed along the
  line an `align` put it on, not off it, and not past the box a `pin` put it beside. Where a
  container grows round what was pushed and so leaves its line, the hints are applied again. Two
  boxes the layout put at one place across the flow are moved apart for an `order`, and an `order`
  with a box pinned at a point is kept by moving the others.
- **A drag does not make the others jump.** Dropping `b` past `a` could keep `order b a` by moving
  `a` past `b` as well, but that is not what the drag says: `b` leaves the order.
- **A place beside a pinned box that has no room there takes its pin away,** as when the pinned one
  is in the corner of its container and the other is put left of it.
- **Hints of an element the view stops drawing go with it,** also when the lists in Properties, not
  **Remove from view**, take it out, and when a scenario loses a participant's last message.
