# A default is not written

A view laid out by the defaults still said so: the printer wrote `layout sequence` in every view
of a scenario, and `layout layered direction …` named the algorithm even where `layered` is what
a view gets without it. All seventeen layered views of the samples spelled out `layered`, and a
`layout` line could not leave the algorithm out, so `layout direction right` was an error.

- **What is the default is not written** (principle 7, the short form is the right form). The
  printer, and so the canvas, the patcher and the importers that write through it, leave out of
  `layout` the view's default algorithm, `direction down` and an unset `spacing`, and a view whose
  layout is all defaults gets no `layout` line. The samples and the English docs write the short
  form.
- **The algorithm is optional.** `layout direction right` and `layout spacing 60` keep the view's
  default algorithm: `sequence` in a view of a scenario, `layered` in any other
  (`View::default_algorithm`, which lowering and the printer share). Without an algorithm the
  parser reads any word after `direction` on the line, and lowering names a wrong one, as it does
  for `layout of`; `direction` or `spacing` without a value is an error that asks for it, and
  `layout right` is told to write `layout direction right`. Completion offers `direction` and
  `spacing` after `layout`.
- **A sequence says it takes neither** (principle 4). The sequence engine reads no direction and
  no spacing, so in a view of a scenario `layout direction right` would otherwise do nothing
  without a word: a `direction` other than `down`, or a `spacing`, on a `sequence` layout is a
  warning, which points to `layout layered` for the scenario drawn on the boxes. `direction down`
  is the sequence's own way, so a file the printer wrote before, `layout sequence direction down`,
  stays quiet. The PlantUML importer no longer gives a sequence the diagram's direction.
- **A file that writes a default means the same.** A written default is the same construct with
  its value spelled out, not a second way to say it (principle 2): `layout layered direction
down` still parses and lowers as before, and is printed in the short form only when something
  prints the view again.
- **Left as it was:** an `align`'s axis, whose meaning without one is still being decided, and a
  view's `include *`, which the printer still writes for a view of the model though it is also
  what no `include` means.
