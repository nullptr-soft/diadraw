# A line can be named where an element is

A UML association class belongs to its association, and a note can be about a line, not about the
classes it joins. So a line declared with a name can be one end of another line, and what an
element's `on` names.

- **The model** gives an endpoint a `relationship` instead of an element, and an element an
  `on_relationship` beside `on`; never both. A line cannot end on itself or on a line that ends on
  it, which the operations refuse as they refuse any bad end.
- **Why** (principles 2 and 3): what the reader means, "this class is the association", "this
  note is about that line", is said by naming the line, not by drawing a box near it.
- **Only a named line can be named** (`enrol = a -> b`): a derived id such as `a->b` is not a name
  a reader wrote, and changes when the line is reconnected (principles 5 and 6). The operations
  refuse an end or an `on` that names a line without a name, and refuse taking the name off a line
  that something names, so the text can always write what the model holds. An element's name wins
  over a line's, so adding the feature changes no file that worked before (principle 5: an edit
  elsewhere never changes what a name means).
- **`on` for what sits on a line, `->` for a line to it**: a note about a line or an association
  class is `on` the line and drawn as UML's dashed anchor; a line that ends on a line (a
  dependency on an association) is a line of its own, with its arrowhead. The draw.io importer
  tells them apart by the edge: dashed, arrowless and unlabelled is an anchor.
- **Removing a line removes the lines on it** and takes elements off it, as removing an element
  removes the lines that touch it; undo restores them, lines after the lines they end on. An
  element on a line is not removed with it, unlike one `on` an element: a boundary event has no
  meaning without its task, but a class or a note keeps its members and text, which removing a line
  by a click should not take. The text patch writes these as steps (take each element off, remove
  the lines on the line, then the line), so the rest of the file stays as it was.
- **Drawing**: a line on a line is routed after the layout, to the middle of the line it ends on,
  and an association class gets a dashed link from its edge to that middle, kept as
  `Geometry.attachments` so the SVG, the canvas and the exports draw the same thing. A layout
  engine places the class like any element; it does not yet sit it beside its line.
- **draw.io** keeps both as edges, as its own UML shapes draw them: a dashed, arrowless,
  unlabelled edge from a shape to an edge becomes `on`, and any other edge whose end is an edge a
  line on that line.
- **The canvas** ends a line on the line it is dropped on, a new one or an end of one, and names
  that line first when it has no name, as a route does ([the
  decision](one-of-parallel-lines-is-named-not-numbered.md)): the text has no other way to say it,
  and refusing would send a person to the text for a name. It does not put both ends of a line on
  one line, which the text can say and which is drawn as a point. Where an element has the line's
  name in the block the moved line is declared in, or in one around it, the drop is refused with a
  message that names both: the language has no other spelling for the line there, and moving the
  declaration out of its block or renaming either one would change text the person did not touch
  (principle 5). Where only a view's `route` or `connector` would misread the name, the line that
  ends there takes a name of its own, at the drop or when the canvas writes the `route` or the
  `connector`, and the view goes by that. What is `on` a line stays the element's own `on`, set in
  the inspector: a drop from a note writes the line that was drawn, not a guess at an anchor.
- **The editor** completes a line's name where an end or an `on` writes it, and the language
  server renames, finds and describes it there. The apps' own text editors rename a line through
  its inspector's Name field, as they always have; the inspector's `on` field takes a line's name
  on every platform.
