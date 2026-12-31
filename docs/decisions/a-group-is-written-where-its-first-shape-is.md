# A group is written where its first shape is

- **The block stands at the first of the selected declarations, and the others move up to it.**
  Each brings the comments that are its own. A block at the end of the model would tear the first
  one out of its place too, and one that kept all of them in place cannot be written when something
  else stands between them.
- **Shapes of different containers are refused.** A `group` block is in one body, so grouping them
  would move some into another container and change their ids. That is a different edit, with its own
  gesture: dragging a shape into a container.
- **Shapes of different groups are refused too.** Taking them out of the groups they are in would be
  a guess about frames the person made on purpose. The message says to ungroup those first.
- **A new group is called "Group", and its title is open for typing.** The text needs a label.
  Making the group and naming it are two undo steps, as an Escape while typing keeps the group.
- **An edit that would print the whole file again is refused.** Adding a group used to do that, and
  dropped every comment. Now a text that cannot be changed in place, such as one with a block cut
  short, stays as it is, with a message.
- **Ungroup takes the frame alone, and Delete takes what is in it.** Delete already did, as it does
  for a container.
- **VS Code has the two commands in the canvas's menu, without keys.** Ctrl+G goes to a line there.

Turning a view's `box` into a group, and back, is left for later: see
[the backlog](../backlog.md).

Revisit if people try to group shapes across containers often: then offer to move them.
