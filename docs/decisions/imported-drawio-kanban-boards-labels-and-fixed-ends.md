# Imported draw.io kanban boards, labels and fixed ends

The kanban template, and two small pages, showed what the draw.io import still read differently
from draw.io:

- **`fontFamily` is a style key of elements and lines** (principle 2: the theme's word, used on an
  item). A label is drawn in it, with the theme's font after it, or draw.io's Helvetica and Arial
  for an imported item; the value is escaped as a theme's is. The import keeps draw.io's, and the
  export writes it back.
- **A swimlane's `size` is its header's depth and `bodyFill` its body's fill**, the words a
  lifeline's head and a frame's body already use (principle 3). `size` sets the depth only; the
  body takes the `fill` unless `bodyFill` says otherwise, so a line changes only what it names.
  The import writes draw.io's startSize (23 for a `swimlane` style, 40 otherwise) and
  swimlaneFillColor (`none` by default) as these, and the export maps them back. Automatic
  layouts keep their 32 px above a container's children, so a deeper header is for fixed views;
  making room for it in every engine is left for when a native diagram needs it.
- **draw.io's `swimlane` colour is the enclosing swimlane's**, and `placeholders="1"` fills
  `%name%` from the containers too, as draw.io does; both are resolved on import, so the file
  says the colour and the text it shows.
- **A line's label keeps its lines**, drawn and measured line by line.
- **A right-angled line meets a side its `from` or `to` is on square to it**, turning 20 px out
  first when its last bend would bring it in along the side, for native and imported lines. The
  route stays as written; the turn is drawn, as an orthogonal line's corners are (principle 4: a
  route's `to` keeps its meaning, the side it enters by).
