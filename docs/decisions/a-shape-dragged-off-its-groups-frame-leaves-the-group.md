# A shape dragged off its group's frame leaves the group

A group's frame looks like a container's, but a shape dropped on it was only put down there, and the
way into a group was to move its line in the text. Now a drag moves it in and out, as it does for a
container.

- **What the pointer is on says where the shape goes,** the smallest thing that can hold it: a
  group's frame, a container, or a shape in the group, which becomes a container. The label names a
  group as one (`into group Backend`), because the frames alone don't tell them apart.
- **Off the frame, it leaves the group.** It goes to the group round that one, if the pointer is on
  its frame, and otherwise stays in its container, in no group. It is written right after the block
  it leaves, near where it was: at the end of the container it would often stand below the lines.
- **A shape alone in its group takes the frame with it.** The frame is drawn round what is in it, so
  there is no outside to drag to, and a group just made of one shape would be lost to a small move.
  **Ungroup** takes it out.
- **A group left with nothing in it goes in the same edit.** Nothing is drawn for one, so nothing on
  the canvas could remove it. That happens when its last shape goes into another group or a
  container. A block with a mistyped line in it is not empty, so it stays: the shape on that line is
  in the group once the line is right.
- **The layout places the shape, as in a container**
  ([the decision](a-box-moved-into-a-container-is-placed-by-the-layout.md)), and a `layout fixed`
  view pins it where it was let go. When its container stays the same, that is for the view of the
  drag alone: what places the shape in other views still says where it is, and stays.
- **With Command (Ctrl) held, it keeps its group off the frame.** A container has corners to make
  room with, and a group's frame only grows when what is in it moves. Frames of groups are nothing
  to such a drag, as elements are nothing to a dragged note. A container still takes the shape in.
- **Several shapes dragged together keep their groups,** as they keep their containers.

Revisit if people lose shapes from a group while making room in it.
