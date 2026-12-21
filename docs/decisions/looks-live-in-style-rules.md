# Looks live in style rules

The review decided that an element's look moves out of its declaration: the declaration says
what the element is, and style rules say how it looks. With rules able to say everything
(above), `shape` and inline `style "…"` became errors rather than warnings, since there are no old
files to keep reading.

- **A `shape` or `style "…"` on a hand-written declaration is an error** that names the block to
  write (`style ID { shape X k v … }`), reported once per declaration. A line has no id of its
  own unless it is named, so on an unnamed line the error says to name it first. The look is
  not applied while the error stands, as nothing else in an erroneous statement is: the error is
  there to be fixed in the text.
- **A draw.io import keeps its look as its own, written as tag blocks.** Its items carry
  `prop "drawio.id"`; the property is the marker because every draw.io item has it and nothing
  else writes it. The importer writes each look once, as `style tag "…"` (or as
  `style relationship tag "…"` for a line) named by its colour word (from the hue: draw.io's
  `#dae8fc` and `#6c8ebf` are both "blue") and its shape, numbered when two looks would share a name, and tags the items
  that have it. A gitflow page of 45 shapes and 50 lines writes 33 blocks instead of 95 inline
  `style "…"` strings; each item still keeps draw.io's own string in `drawio.style` for the
  export. The owner picked shared tag blocks over a declared kind per look and over one block per
  item. Such a tag names a look, not what the item is; the owner ruled that tags need not be
  semantic, so a look-named tag does not go against principle 1. The `drawio.id` marker is a
  principle 8 exception. For an imported item,
  `resolve_view` folds its tag blocks, its kind-and-tag blocks and the blocks that name it, in
  cascade order, into its own style (`ImportedLooks`), under what stays inline: the keys only it
  has (`labelAt`, `labelOffset`, `anchor`, `anchorOffset`, `fontRuns`, `lineFontStyles`) and what changed on it
  since. So every view draws it as the inline string drew it (the corpus renders byte for byte
  the same), and the draw.io export writes the same style. The printer writes only what the
  blocks do not already say. A tag block that no item has is a warning, since a typo would
  otherwise drop an imported item's look silently (principle 4). A tag block on an item that is
  not imported is an ordinary block. Files imported before this keep their inline strings;
  importing again writes the blocks. Label placement (`labelAt`, `labelOffset`, `align`,
  `verticalAlign`), `anchor` and the other geometry keys are read only from that own style, so
  they stay draw.io's; `edgeStyle` is read from rules too, so a hand-written line can be routed
  at right angles.
- **A rule can name a line** by its name, as it names an element by its id, and it is the most
  specific rule for that line. A line's name may not be an element's id or a kind's name (see
  "A kind's name is not an id").
- **The editors write rules.** The inspector's Shape and Style fields edit the element's own
  block (the one whose selector is its id and nothing else), creating it on the first change and
  removing it when both are cleared; the Shared styles field no longer lists it. A line's Style
  field does the same for a named line. A line with no name is named first, as `print` names a
  line a route needs (see "One of parallel lines is named, not numbered"): a style block is a
  reference to the line too. Naming it in the same edit saves the step a refusal asked for
  (principle 7); the name is a small change, written once, to the line being edited, and made from
  the user's own label words before its ends. A Name typed with the style is used as typed, and
  refused if it is not a name. A new element from
  the palette with a library shape is an element and its block, in one undoable edit.
- **Renaming or deleting an item takes its block along**, in the model operation (so undo brings
  the block back where it was) and in the text patch. A block whose name is a kind in use stays.
- **The importers write rules** for what they used to write inline (Structurizr, PlantUML,
  Mermaid, BPMN). A styled line gets a name, `source_target`, made unique against the ids in
  use, so that its block can name it. Only an import's whole string is converted: a rule gets the
  keys the importer set and nothing more.
- **Library fragments** write library shapes as kinds (`${review} = ${alias}.user_task "Review
request"`), since a fragment cannot add a top-level block.
