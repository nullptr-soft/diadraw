# Resizing and rotating

A box on the canvas can be made bigger or smaller in every view, and turned in every view but a
sequence diagram. Each change is one line in the view, so it stays with that view: the same element
can be large in a detail view and small in an overview.

```diadraw example
model {
  web = container "Web app"
  db = database "Orders"
  web -> db "writes"
}

view checkout {
  include *
  size web 220, 90
  rotate db -15
}
```

| To                           | Do this                                                 | The view gets      |
| ---------------------------- | ------------------------------------------------------- | ------------------ |
| Resize a box                 | Drag one of its corner handles                          | `size web 220, 90` |
| Give a box back its own size | Double-click a corner handle, or choose **Size to fit** | no `size` for it   |
| Turn a box                   | Drag the round handle off its top-right corner          | `rotate db -15`    |

The handles show while exactly one box is selected, in the web app and in the desktop app.

## Resizing

Select one box and a small square handle appears on each corner. Drag one: the opposite corner
stays where it is, and the new size shows above the box while you drag.

| While you drag     | What happens                                                                      |
| ------------------ | --------------------------------------------------------------------------------- |
| Nothing held       | The corner follows the pointer. While the [grid](grid.md) shows, it lands on it   |
| **Shift** held     | The box keeps its proportions: width and height change together, off the grid     |
| The box gets small | It stops at 10 × 10, or at a whole grid step when the grid shows and that is more |

A Shift resize follows whichever of the two the pointer asks for more. Sizes are whole numbers, so
the ratio is kept to within a unit.

### Where the size is written

| The view                                                              | What letting go writes                                                          |
| --------------------------------------------------------------------- | ------------------------------------------------------------------------------- |
| Laid out automatically (`layered`, `tree`, `grid`, `radial`, `force`) | `size web 220, 90`. The layout arranges the rest around it, so the box may move |
| A sequence diagram                                                    | `size web 220, 90`, the size of the participant's head                          |
| A [fixed view](fixed-views.md)                                        | The size goes into the box's own line: `pin web at 40, 60 size 220, 90`         |

### Resizing a container

A container, a box with other boxes inside, can be resized in every view. Its `size` is the least
it takes:

- It never gets smaller than its children and their padding.
- The room it gains goes to its right and bottom, so the children keep their place under its
  name.
- A size no larger than the children both ways does nothing.

The canvas leaves no such size behind. Resizing a container to less than its children writes none,
and takes out the one it had.

An edit can also make the children need more room than the `size` gives both ways, such as adding a
box or enlarging one. It takes the `size` out of the view you are in, and one undo brings it back.

A size you typed that does nothing is named above the canvas, among the layout hints that could not
be honoured. Click it there to go to its line.

A container with a `pin` in a fixed view is the exception: it takes the size it is given exactly,
even one smaller than its children.

## Sizing a box to fit its content

To undo a resize and give a box back the size its label and shape need, fit it:

| Where                                               | What to do                                                       |
| --------------------------------------------------- | ---------------------------------------------------------------- |
| On the box                                          | Double-click one of its corner handles                           |
| The menu bar                                        | **Diagram ▸ Size to fit** (⌥⌘= on the Mac, Ctrl+Alt+= elsewhere) |
| The right-click menu, or **⋯** beside the selection | **Size to fit**                                                  |
| The bar beside several selected boxes               | **Size to fit**                                                  |

The command works on every selected box at once and is one step to undo.

Fitting takes the size out of the text and writes no new one, so the box follows its content from
then on: rename it and it grows or shrinks to match.

| The box                                                    | What changes in the text                                                         |
| ---------------------------------------------------------- | -------------------------------------------------------------------------------- |
| In a view laid out automatically, or in a sequence diagram | Its `size` line goes                                                             |
| In a fixed view                                            | It keeps its place: `pin web at 40, 60 size 220, 90` becomes `pin web at 40, 60` |
| A container in a fixed view                                | It keeps its place the same way, and is as large as what it holds asks for       |
| A container in another view                                | Its `size` line goes, and it wraps its children again                            |
| A box with no size of its own                              | Nothing: it already fits                                                         |

## Rotating

A selected box has a round handle just off its top-right corner. Drag it around the box: the box
turns as far as the pointer goes around the box's centre, and the angle shows above the box while
you drag.

| What         | How it works                                                                    |
| ------------ | ------------------------------------------------------------------------------- |
| The angle    | Snaps to a multiple of 15° within 5° of one, and to whole degrees otherwise     |
| Letting go   | Writes `rotate db -15`: degrees, clockwise, so a negative turn is anticlockwise |
| Back upright | Turning the box back to 0° removes the line                                     |

The label turns with the shape. Lines attach to the turned outline, and automatic layouts leave
room for the turned shape, so a long box turned on end takes the space of a tall one.

### Turning a container

A container has the same handle, and turns as one piece about the middle of its box. This is what
`rotate shop 30` does to it:

| Part                                                            | What happens to it                                          |
| --------------------------------------------------------------- | ----------------------------------------------------------- |
| Its title, its children, their ports and the lines between them | Turn with it. The arrangement inside stays as it is upright |
| A line to something outside                                     | Is drawn to where the child ends up                         |
| The text on lines, and the view's notes, text and boxes         | Stay upright                                                |
| A child with a `rotate` of its own                              | Its turn adds to the container's                            |

A child at 30° in a container at 45° is drawn at 75°, which is the angle its handle shows.

You can go on arranging what is inside. A box follows the pointer when you drag or resize it, in or
out of the container too, and so do the bends of a line.

The text keeps where they are before the turn, so its numbers can change in another direction than
the pointer goes. With Option (Alt) held, a box is placed by the container's own sides: in a
container turned by 90°, a box dropped to the right of another one is `above` it.

### Hints in a turned container

| The hint                                                                                   | What happens to it                        |
| ------------------------------------------------------------------------------------------ | ----------------------------------------- |
| A child's `pin … at`                                                                       | Says where the child is before the turn   |
| The `via` of a line with both ends inside                                                  | Says where the line bends before the turn |
| The `via` of a line to something outside                                                   | Says where the line bends as it is drawn  |
| An `align`, an `order` or a `pin … below …` between something inside and something outside | Not honoured                              |

A hint that is not honoured is named above the canvas, like a container's size that does nothing.

### What is not turned

These have no round handle, and a `rotate` on one of them is named above the canvas the same way:

- a participant of a sequence diagram;
- a lane, another group drawn round what is `in` it, or an arc drawn across lines;
- a port or a row of a table by itself;
- an element with others in it, inside eight turned ones.

draw.io and BPMN exports draw every element upright.

## What happens to your text

| The edit                                   | What is written                                                                    |
| ------------------------------------------ | ---------------------------------------------------------------------------------- |
| A `size` or `rotate` that is already there | Rewritten where it stands, keeping a comment after it and the name as you wrote it |
| A new `size` or `rotate`                   | Added after the view's other lines, with the element's full name, as `shop.web`    |
| Moving a box                               | Never changes its `size` or `rotate`                                               |
| The numbers                                | Sizes are whole numbers. Turns have at most a tenth of a degree, from -180 to 180  |
