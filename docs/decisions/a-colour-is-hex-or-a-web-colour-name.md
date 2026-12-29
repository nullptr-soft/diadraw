# A colour is hex or a web colour name

A style's colour was hex in every example, but any word passed: `fill aliceblue` drew in SVG and
PNG, the PDF knew 14 names and drew the rest black, and `fill forrestgreen` passed `check` and drew
nothing.

- **A colour is hex or one of the web's 148 named colours** (CSS Color 4), from one list in the
  core (`base/color.hpp`) that checking, completion, the PDF writer and the colour buttons read.
  The owner asked for the names. They do not add a spelling: they already drew in SVG and PNG,
  and every browser, SVG reader and draw.io reads them. What changes is that they draw
  everywhere and a misspelling is caught (principle 4), and `forestgreen` reads as what it is
  (principle 6).
- **A name is written in lower case.** CSS reads any case, so `ForestGreen` draws, but in a block
  it warns and shows `forestgreen`, as `1` in an on-off key shows `true`, and the printer writes it
  in lower case (principle 2). The draw.io, PlantUML and Structurizr importers write a name in
  lower case too, and without the `#` PlantUML puts before one.
- **What is no colour warns, with what to write:** the name a word most likely misspells, the `#`
  hex needs, or a name without its `#`. The words the renderers read (`none`, `transparent`,
  `currentColor`, `inherit`) and those draw.io imports write (`default`, `swimlane`,
  `fillColor`, `strokeColor`, `light-dark(…)`) pass, as does `rgb(…)`, which the PDF reads too.
  Telling an import's words from a hand-written block would need the block to know where it came
  from; until an importer resolves them, a hand-written `fill default` passes and does nothing.
  A draw.io import can still write a colour that warns, such as `hsl(…)`, which the PDF cannot
  draw.
- **A colour name is not a colour tag.** `fill red` is `#ff0000`; `tag "red"` is the theme's red
  look, in light or dark shades. Both stay, since one is a value and the other a style.
