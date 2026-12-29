# Imported notes are the view's notes

A note in a PlantUML, Mermaid or draw.io diagram explains the picture; it is not a thing the
model is about. The importers wrote it as an element of kind `note`, so the model held claims
that were only remarks. On the way to retiring the `note` kind, they write it as a note of the
view instead (principle 1: presentation in the view, facts in the model).

- **PlantUML and Mermaid.** `note left of A : …` is a note beside A, on the side it names (`top`
  and `over` are above). A floating note stays where layout puts it, and a link from it to one
  element attaches it there (the element is declared, as any name a link writes is). A link
  between two notes, a second element, and a link's label are reported as dropped, since a view's
  note is no line's end. A note without words is `note ""`. An activity's note sits beside the
  step before it, unless it is `floating`. A `label` is still an element (its kind is `process`,
  with the text shape), since a link or a nesting can name it.
- **draw.io.** A note, a callout, a bracket or a free text with words, drawn on the page itself,
  is the view's note or text, where draw.io drew it, with the keys a decoration draws as its look
  (fontStyle's bits become `bold`, `italic` and a `fontStyle` for the rest). It keeps no
  `drawio.*` properties, so the export writes it as DiaDraw draws a note, not with its draw.io
  style: a callout's or a bracket's outline, a gradient, a shadow, a font family or a rotation is
  not kept. A note whose style names no colours or alignment takes the theme's note look, as a
  note written by hand does, rather than draw.io's white box with centred words: an imported
  diagram's notes then look like the rest of its notes. A text leaves out draw.io's defaults
  (no fill or line, centred words), which a text draws anyway.
- **What stays an element**, as a `process` with the note's or the text's shape: a cell a line
  starts or ends at, one inside or holding another shape (a C4 boundary included), a hidden one,
  one on one of several layers, a BPMN shape, one with draw.io data of its own, and one whose
  label has styled lines or words, colours or links (anything but line breaks, plain blocks and
  bold or italic lines). A decoration would lose each of these, so the element keeps them. So
  does one without words: in draw.io that is a shape drawn for its outline, such as a bracket.
- **A page of only notes and texts** is a view that shows them and none of the model's elements
  (`include *` with `exclude *`).
- **The option not taken** was to keep imported notes as elements until the kind was removed.
  Every import would then have written a kind on its way out.
