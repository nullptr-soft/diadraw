# A nested pin counts from its container

`pin a.b at X, Y` counted from the view's corner, as a top-level pin does. A pinned box inside a
container then held the container: dragging the container wrote its pin, the two pins asked for
different things, and the container stayed where it was with a warning that a hint could not be
honoured.

- **The point counts from the top-left corner of the box the element is drawn in,** in every layout
  that has pins, whether that box has a pin or not. The owner's rule. Two pins, one of a container and one inside
  it, no longer say anything about each other, and moving a container changes one line
  (principle 5). draw.io, Figma and SVG groups count the same way.
- **The old meaning is gone, not kept beside the new one.** The owner chose this over a second
  spelling or a converter: nobody has files of their own yet, and until 1.0 a change replaces what
  it changes outright (principle 9). The repository's own files were converted and draw as they did.
- **A fixed view has no exception.** A container without a pin used to be drawn there round its
  children, wherever they were on the page, so its corner came from their points. The points would
  have to count from the next container out with a pin, and giving a container a pin, or taking it
  away, would change what the lines inside it mean. Now it is placed as any box without a pin is, in
  the row under the pinned ones, and what is inside is placed from its corner. What has no pin
  inside a container goes in a row there, not at the bottom of the page.
- **A `group` block is not what it counts from.** It is a frame round some of a container's children
  that the layout sizes round them, and it says nothing about where they are.
- **An automatic layout keeps a container's corner under its pinned children.** It used to fit the
  container round its children after a move, corner included, which would move the pinned child
  along with it. Now the container grows right and down. A `pin … left of` or `above` a pinned
  child that would go past the left or top is not followed: the pinned child would go along with the
  corner, over the other one. Another hint that puts a child there still makes the container larger,
  and the pinned ones go along. A pinned container that grew left or up goes back to its point with
  what it holds.
- **A turned container is measured before its turn,** so its pins hold in every layout, and turning
  it changes none of them.
- **A drop is checked by laying the view out.** A pin can move the corner it counts from: a layout
  centres a container that grew, and a turned one turns about its middle. Where a container round
  the dropped box has no pin or is turned, the canvas lays the view out with the pin it is about to
  write and corrects it until the box lands where it was let go.
- **Resizing a container leaves what is pinned inside where it is on the page:** when the top or left
  side moves, the pins inside are rewritten. A handle moves one side, and the drawing inside is not
  what was dragged.
- **Bend points still count from the view.** A line can join two containers, so no one box is its
  own. A drag in a fixed view moves the bends of the lines between what it carries.
- **Importers and exporters convert.** draw.io, BPMN, DMN, CMMN and Structurizr place every box from
  the page here; `ModelBuilder::result` writes the nested ones from their containers, and
  `fixed_pages` adds them up again. A container the file gives no place is pinned where it was drawn
  round what it holds.
- **The layout says what each pin counts from** (`Geometry::pin_frames`), since a notation can draw
  an element outside its parent, as Chen's attributes. The canvas reads it and does not work it out
  again.
