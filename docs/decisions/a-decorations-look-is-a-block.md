# A decoration's look is a block

A note, text or box in a view was the last place a hand-written file wrote a look as a string,
`text "Checkout" style "fontSize=18;fontStyle=1"`, after looks left the declarations.

- **A decoration takes its look as a block of style keys,** as a style block does:
  `text "Checkout" { fontSize 18 bold true }`. A decoration is presentation already, so its look
  can sit on it; a long look takes one key to a line, and a decoration with no look stays one
  line. The printer writes the block where it wrote `style "…"`, with `true` and `false` for the
  on-off keys.
- **`style "…"` on a decoration is an error that shows the block,** with fontStyle's bold and
  italic bits as `bold` and `italic`. No importer writes a decoration, so no string has to stay
  for imports, as one does on an imported element.
- **The look of every note at once stays with the theme.** The option not taken was a style rule
  that names the decoration (`style legacy { fill "#fee2e2" }`): each styled decoration would then
  need a name, and that name belongs to one view while the rule belongs to none.
- **The owner chose this spelling** in the consistency review. It serves principle 1 (a
  decoration is presentation, so its look may sit on it), principle 2 (one block form for a look,
  in place of the string) and principle 6 (`bold true` rather than `fontStyle=1`).
- **A decoration's keys are checked against what it draws.** A style block passes unknown keys
  through because draw.io's styles land there; nothing imports a decoration, so a key it does not
  draw (`shape`, `endArrow`, `html`) is a warning and is left out. A `fontStyle` with the bold or
  italic bit warns, since a decoration writes `bold true`, and is read as `bold` and `italic`
  with any other bits kept, so the text still looks as written.
- **On-off keys are `true` and `false` in every block,** which is what the printer writes, so `1`
  and `0` there are a warning that shows the word (principles 2 and 4). An imported item's inline
  `style "…"` keeps draw.io's `1` and `0`.
