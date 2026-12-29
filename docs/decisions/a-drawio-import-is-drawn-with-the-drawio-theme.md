# A draw.io import is drawn with the drawio theme

Every item a draw.io import wrote carried `prop "drawio.id"`, the id of its cell, and that
property also decided how the item was drawn: only an item with it could keep `shape` and
`style "…"` on its declaration, have its tag blocks folded into its own style (`ImportedLooks`)
and be drawn with draw.io's defaults. Taking the property out changed the drawing, and the import
without draw.io properties had to keep it. The owner ruled that a diagram draws the same whether
the property is there or not.

- **The import picks the built-in `drawio` theme** (`theme drawio`), and the theme takes the
  marker's place: in a document whose theme is `drawio`, or a theme it declares that extends it
  (`is_drawio_theme`), an item's blocks fold into its
  own style in every view whatever theme the view picks, and an item with a look of its own is
  drawn as draw.io draws it. The document's theme decides; a view's own theme changes only what has no look of its own.
- **A look is a tag's block.** The importer writes every shared look as one, so an item with a
  tag or kind-and-tag block is a draw.io cell, drawn with draw.io's defaults where its blocks say
  nothing, and the blocks that name it go over that. An item without one was added by hand, or
  read as a library's kind: a block that names it, as the inspector writes, changes what it says
  and leaves the theme's label, size and drawing as they are (principle 5). An edit to one item
  would otherwise have turned it into a cell with draw.io's plain text.
- **The theme is draw.io's defaults:** black on white in 12px Helvetica, 1px outlines and lines,
  no colour for a kind, draw.io's yellow note and the colour tags every built-in theme has. An
  element an import read as a library's kind (an AWS icon) or one added by hand is drawn with
  them, as draw.io would draw it. The owner picked a theme over writing every default into every
  tag block, which would have made the text much longer.
- **`drawio.id` is only the cell's id**, which the draw.io export gives back to the cell. The
  import without draw.io properties leaves it out with the rest, and the export then makes new
  ids. The corpus of 313 draw.io files draws byte for byte the same with every `drawio.id`
  removed, kept or dropped.
- **A kind's label is left off an item with a look of its own** (its label already says what it
  is), whether or not it keeps `drawio.style`, and so is a C4 type. One property still counts: a
  cell from draw.io's C4 palette draws its type line only while it keeps `drawio.style`
  (`io::from_c4_palette`), so the import without draw.io properties draws `[Go]` where the full
  one draws `[Container: Go]`. That was so before this change and is left for a follow-up: the
  import needs to record that it read the label as data. The export writes a line with a look of
  its own and no `edgeStyle` as straight.
- **An `import`ed file keeps the importing document's theme.** A document that imports a draw.io
  import without picking the drawio theme draws the imported items the DiaDraw way, as merging
  brings its blocks but not its `theme`.
- **The theme changes only how things look, never what the text may say.** It first also let an
  item keep `shape` and `style "…"` on its declaration; the owner ruled that neither belongs in
  the model (see "Looks live in style rules"), so an import writes blocks alone.
- **A file imported before this** has looks on its declarations, and maybe no `theme drawio`. They
  are errors now; the first one says to import the diagram again, or to
  write `theme drawio` and move each `shape` and what
  items share into the block of their tag, and what one item has into the block that names it, and the rest are not reported again. A file whose looks are all in
  tag blocks gets no error and draws in the default theme. Principle 9 allows
  it before 1.0; importing again writes the blocks and the theme.
- **Switching an imported document to another theme** makes its blocks restyle that theme, as any
  document's do; labels and boxes stay where their items' blocks put them. A view's own
  `theme` keeps the draw.io looks and changes the rest.
