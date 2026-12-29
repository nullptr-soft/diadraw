# A scenario can be drawn on the boxes

C4's dynamic diagram is an interaction drawn on the boxes: the elements as in any diagram, and
each interaction a numbered line between two of them. DiaDraw had the interaction as a scenario,
but drew a scenario only as a sequence diagram, and a view of one with another layout drew
nothing of it, with a warning. Structurizr's dynamic views came in as sequence diagrams.

- **One model, two drawings: the view's layout picks.** With `layout sequence` (still the
  default) a view of a scenario is a sequence diagram. With a box layout (`layered`, `fixed`,
  `grid`, …) it draws the participants as boxes and each message as a line labelled with its
  number and text. No new syntax: the scenario is the model (principle 1), the layout is how a
  view draws it, and a second construct for "dynamic view" would say the same thing twice
  (principle 2).
- **The numbers are an outline.** Messages are numbered `1.`, `2.`; a frame or a coregion takes
  one number and its messages are numbered under it, `3.1`, `3.2`, on through all its sections,
  so an `alt`'s branches never share a number. A message the view cannot draw keeps its number,
  so on the boxes a number is the scenario's, not the view's. A sequence's `autonumber` stays as
  it was, a flat count of the messages it draws: its frames are drawn round the messages, so the
  outline is there to see, and changing it would renumber every numbered sequence.
- **Only the messages are drawn as lines.** A dynamic diagram shows the interaction, not the
  model's relationships between the same boxes, so a `connector` or `route` there draws nothing
  and is warned about. A message's ends are lifted to their nearest drawn ancestor, as every
  line's are, which is how such a view zooms out (`exclude` a component to draw its messages at
  its container). A message with an end the view does not draw at all is named in a warning,
  with that end, since the view can be changed to draw it (principle 4). A message that lands
  inside one box is not, as a written line lifted into one box is not: the view chose that level.
  A message to itself, and a lost, found or gate message, is not either: no view can draw it on
  the boxes, and the scenario is right as it is, so a warning could only be cleared by changing
  the model for one view. Those messages, like the other steps (notes, activations, frames'
  labels, constraints), belong to the sequence drawing.
- **The lines are drawn, not written.** They are not relationships of the model, so the canvas
  selects them but cannot reconnect or delete them, as with lines lifted from hidden children.
  A call and a reply are plain lines and an async message an async one, so their look comes from
  the theme and the style rules for `async`, as any line's does.
- **The printer writes the algorithm of a scenario's view when it is not `sequence`,**
  `layout layered` included, since a scenario's view without one is a sequence (see
  [A default is not written](a-default-is-not-written.md)).
- **`autonumber` on the boxes is a warning.** The messages are always numbered there, so the
  statement does nothing (principle 4); it is kept, and numbers the sequence again if the layout
  goes back to `sequence`.
- **The importers draw dynamic views as C4 does.** Structurizr's dynamic views and
  C4-PlantUML's `C4_Dynamic` diagrams become a scenario and a view of it with `layout layered`
  (`fixed` where the Structurizr workspace has positions). A `C4_Dynamic` diagram's
  relationships are its steps, so they are written as the scenario's messages, not as
  relationships; its technology is written after the text, `Submits [JSON/HTTPS]`, as the
  Structurizr importer writes a step's, since a message has no classifier yet. A step index that
  differs from the step's place (`LastIndex()`, `SetIndex(9)`, `5` as the first step; `Index()` is
  the next number, so it is not), `increment` and `setIndex`, a `BiRel` and a step's tags are
  reported.

Revisit if a dynamic diagram needs the steps' own look on the boxes (a note, or a frame's
label): that would be a drawing of more steps, not a change to the language.
