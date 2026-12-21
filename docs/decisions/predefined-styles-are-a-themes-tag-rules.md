# Predefined styles are a theme's tag rules

draw.io's Style tab opens with a row of preset colours that any shape takes in one click. DiaDraw
gets the same: a library of predefined styles, applied by tagging an item.

- **A predefined style is a tag the theme gives a look.** Every built-in theme has
  `style tag "grey"`, `"red"`, `"orange"`, `"yellow"`, `"green"`, `"teal"`, `"blue"`, `"purple"`
  and `"pink"` rules for elements (`fill`, `stroke`, `fontColor`) and `style relationship tag "…"`
  rules for lines (`stroke`, `fontColor`), beside the `external` tag it always coloured. The words
  are the ones the draw.io importer already names a look's colour by. No new construct: a tag
  picks the item and a theme's rule says how it looks (principle 2), so `a = process "A" tag "blue"`
  is the whole of it, and the tag needs no block in the document (principle 7). The owner ruled
  in December 2026 that a tag need not be semantic, so a colour tag does not go against principle 1.
- **The theme picks the shades.** A theme on a light background takes light fills with a stronger
  line and dark text; one on a dark background (`dark`, `blueprint`, `midnight`, `aurora`, `ember`,
  `terminal`) takes dark fills with a lighter line and light text, so `tag "blue"` reads as blue in
  any theme and every label keeps 4.5:1 contrast (the themes' contrast test covers them). The
  colours are DiaDraw's own (Tailwind's 100, 600 and 900 steps of each hue, and 900, 400 and 100 on
  a dark theme), not draw.io's palette.
- **The library grows as rules do.** A rule carries any key, so a predefined style can set a line
  width, dashes or a font as well as colours. A declared or library theme adds its own with
  `style tag "critical" { … }` and changes a built-in one by restating it; the inspectors offer
  what the theme the view is drawn with has (`tag_looks`): every tag rule of the theme with no
  kind, in the order its rules first name them, but `external`. The themes have always coloured
  `external`, which says what an element is (the C4 and draw.io importers write it, the draw.io
  export reads it), so it is not offered as a look to pick and a click never takes it off. That
  is the one name the core treats apart (listed under principle 8); any other look a library
  theme could define the same way.
- **A theme's predefined styles take the tag step.** A theme was the lowest layer, under a library kind's
  own colours (a `cmmn:stage`'s white fill) and the document's `*` and kind blocks, so
  `tag "blue"` would have done nothing on such a kind, or under `style container { fill … }`,
  silently (principle 4). The theme's predefined styles now go into the document's order at the tag step:
  over a kind's look and the document's `*` and kind blocks, under its tag blocks, its kind-and-tag
  blocks and the blocks that name the item, for elements and for lines. "The more specific wins"
  then holds whichever layer a rule comes from. A tag that also has a block in the document (an
  import's `style tag "blue"`) is drawn as the block says, and a draw.io import's items keep their
  own look, as before. Every tag rule of the theme but `external`'s, its kind-and-tag rules
  too, comes at that step, in the theme's own order among themselves and all before the
  document's tag blocks: within the theme the more specific rule still wins, and no rule's rank
  depends on whether another rule for its tag exists (principle 5). Its `external`
  rule is not a predefined style and stays in the theme's layer, so a document's kind block still
  restyles an external system as it did. A style's text colour is for text on its fill, as every
  theme rule's is: a label on the canvas (a person's name) takes the text colour the document
  gives the item without the predefined style, or the theme's `labelText`. Documents that already used a colour word as a tag (`tag "blue"`)
  now draw it in that colour.
- **The inspectors show the styles as swatches,** above the fields, in every app: one per
  predefined style of the view's theme that has a look for what is selected (an element's look
  for an element, a line's for a line), in the fill and line colour it gives an element, pressed
  for the one the item has; none for an item that keeps a draw.io import's own look (its
  `style "…"` or the tag blocks the importer wrote), which no theme draws. A click gives the
  selected items the theme draws the tag in one undoable edit, and takes off them the other
  styles that only set colours and set a key the clicked one sets: a colour replaces a colour,
  while a declared theme's `legacy` that only dashes the box stays. A style that says more than a
  colour (`critical`, with a wide outline) is a tag with a meaning, which other lines may pick
  (`include tag "critical"`), so a click never takes it off (principle 5); when it sets the same
  colours, which would hide the clicked one, the click is refused and says which tag to take off
  (principle 4). A click on the one they all have takes it off (`tag_look_operation`). Other tags
  stay. The swatches and the click judge the selection the same way. Each swatch has the
  automation id `look.<tag>`, and the gesture scripts click one with `look <tag>`. Completion
  after `tag "` offers the document theme's predefined styles after the tags in use, on a
  declaration and in a `style … tag`, those for lines on a line, and not where a tag picks items
  (`include tag "`).
- **What could come next:** offering the document's own `style tag "…"` blocks as swatches too;
  choosing the style for several selected items at once from the panel that shows when more than
  one is selected (the edit already takes a selection); the draw.io importer writing `tag "blue"`
  for a look that is exactly a predefined style; and the draw.io export, which does not apply
  themes, writing the colours a predefined style gives.
