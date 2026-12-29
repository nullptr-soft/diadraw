# Where a label goes is `labelAt`

A hand-written diagram could not say where a line's label sits or where a port's name goes: the
layout put a line's label on the longest clear stretch of the line, and a port's name always
outside its owner. Only an imported draw.io line, in a fixed view, kept draw.io's spot for its
label, as `labelAt=ALONG,AWAY` numbers in its own `style "…"`.

- **It is a style key, `labelAt`, in a block**, which the owner chose over a view statement
  (`label pay at end`) and over draw.io's keys as they are (December 2026). Principle 2 gives
  "saying where something goes" to a view's statements, but those place boxes and routes for one
  view; a label's spot, like a port's `side`, says how an item is drawn wherever it is, and its
  one construct is the style block (principle 1: it is presentation). On a line it takes `start`, `middle` or `end`; on a port, `inside` or `outside` its
  owner:

  ```
  style pay { labelAt end }        // a line's label near its target
  style api.http { labelAt inside } // a port's name inside its owner
  ```

- **One key, not two** (principle 2 and 3): the word means "where this item's label goes" on both,
  and the values say which kind of place. `labelPosition` and `verticalLabelPosition` stay
  draw.io's keys for a shape's label beside its box; reusing them for a port would have made
  `left` mean inside on one side and outside on the other.
- **Words, not draw.io's numbers** (principle 6). An imported line keeps draw.io's
  numbers in the block that names it (`style a_b { labelAt -0.5, 10 }`), the one place they are
  read, since they fit one line's route; in any other block a number is a warning that lists
  the words. A readable name for draw.io's spot would need a mapping
  both ways, and `start` and `end` say less than draw.io's fraction, so the import does not write
  them.
- **Every layout honours it**, not only fixed views (a sequence's messages are steps rather
  than lines, so it does not reach them): it is read from the line's blocks after the engine and every other routing step, so a relayout keeps it. `middle` is
  halfway along the line; `start` and `end` centre the label on the line past the end's
  arrowhead, multiplicity and role (24 px), and halfway along a line too short for that. Without
  `labelAt` the layout still finds the label a clear place, which may be anywhere on the line.
  A port's name `inside` sits next to the port, level with it, where its lines do not come in, in
  its owner's text colour, and an owner whose size is not written grows to make room for it,
  measured in the theme's default type size (a port's own `fontSize` is not read for it yet).
  In a fixed view an imported line's own draw.io numbers win over a block's word; in the other
  layouts the word does, since the numbers place nothing there.
- **Nothing fails silently** (principle 4): a word on the wrong item (`labelAt inside` on a line,
  `labelAt end` on a port or a box, or on `*`) is a warning that says which words the item takes.
  A kind of port carries where its ports' names go (principle 7); a line kind's look and another
  element kind's do not place a label, and a theme does not place labels at all, so `labelAt`,
  or a line's `align` and `verticalAlign`, there is a warning that says where to write it. A library manifest does not take
  `labelAt` for elements or lines, nor `align` and `verticalAlign` for lines (a warning), since the layout reads where labels go from the document alone.
- **The apps**: the inspector's Label section gets a Position choice for a line, and the Port
  section a Name choice for a port; both write the item's own block, as the other style fields do.
  Completion offers the key and its words where they fit.
- **Not done**: dragging a label on the canvas to set `labelAt` (and an offset), a spot on
  either side of the line, a line kind's look carrying its label's spot, and the draw.io export
  of the words (an exported `labelAt end` comes back without it). `labelOffset`, in the block that names the
  line, came with draw.io's looks as style blocks; it moves the label from the word's spot in a fixed
  view.
