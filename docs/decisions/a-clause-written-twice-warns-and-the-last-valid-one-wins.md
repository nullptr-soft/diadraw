# A clause written twice warns, and the last valid one wins

A clause that holds one value, written twice, had two recovery rules: a view's `layout`, `theme`
and `notation`, a line's end facts and most clauses kept the last one, while a fact a library kind
gives one value kept the first, and a `layout`'s second `direction` or `spacing` was dropped
without a message. Several more repeats (a `prop` key, a key in a style block, a view's
`autonumber`, a `size`, `rotate` or `pin … at` for the same element, a `route` for the same
line) took the last value with no message at all. A reader had to know which clause they were
looking at to know which line counted (principle 3), and some repeats failed silently
(principle 4).

Now there is one rule: a clause that holds one value, written again, is a warning at the later
one, and the last valid value wins. A value with its own message (a word the fact's kind does not
list or a value quoted otherwise than it takes, an unknown layout or theme, a notation of no
library the document uses or that its library does not have, a style value its key does not
take, an `on` or `in` that names no element it can take) does not replace a valid one
written before it; when none is valid, the last one is kept, as it would be alone. Clauses that
add rather than set (`tag`, `classifier`, a compartment's lines, `qualifier`, an `elements` fact,
`include` and `exclude`, a relative `pin`, `align`, `order`) still repeat freely.

- **Last, not first.** Most clauses already kept the last value, as CSS keeps the last of a key
  set twice. Only the facts and a layout's options kept the first, so they changed.
- **Valid, not merely last.** A misspelt value added under a good one should not undo it: the
  warning already says the value is wrong, and keeping the good one draws what the author
  meant.
- **The model holds what counts.** Lowering leaves a single-valued fact written twice the one
  value that counts, once each repeat is reported, so the renderer, the exporters and the
  inspectors read one value; the host does the same for the facts of libraries on disk. A fact
  edited from the canvas then rewrites the first clause and deletes the rest. A model read from
  JSON, which nothing collapses, is read by its last value everywhere.
- **A size said two ways.** A `size` and a `pin … at … size` for one element warn, but which one
  is drawn stays the layout's choice (a fixed layout draws the pin's): they are two clauses, and
  making the later one win would change what existing fixed views draw.
- **What changes for existing files.** A file that wrote a single-valued fact twice with two
  valid values now draws the last one, and the repeats listed above that were silent now warn.
  Nothing that parsed stops parsing. `diadraw format` writes a fact written twice once, with the
  value that counts.
