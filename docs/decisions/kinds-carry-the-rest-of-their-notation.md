# Kinds carry the rest of their notation

After the looks moved into style rules, the samples still wrote four things by hand that belong
to a kind's notation: `style bpmn.pool { horizontal 0 }` to turn a pool's name down its side,
`"«include»"` typed as a relationship's label, a `size` line for every lollipop, actor and final
node, and `""` on each initial, final, fork and join node so that its id was not drawn as its
name.

- **A library kind can carry a default size and hide its name.** A manifest kind takes `width`
  and `height` (together) and `hideName`. The `uml` library's interface is 24 × 24, its actor
  48 × 64 and its final node 32 × 32; its initial, final, fork and join nodes hide their names.
  A view's `size` line still wins, and a name that is written is still drawn. A name counts as
  written when it differs from the last part of the id, the DSL's default, so
  `begin = uml.initial "begin"` draws no name either; the printer writes that as
  `begin = uml.initial` anyway.
- **Pools and lanes turn their name down the side through their kind's style,** as a final
  node's ring is drawn: the `bpmn` library's pool and lane have `horizontal 0`, and a style
  block or an element's own `horizontal 1` puts the name back across the top. The layouts now
  leave room on that side, where they used to pad every container at the top only, and the BPMN
  export writes `isHorizontal="true"` unless a style says `horizontal 1`. The BPMN import writes
  `horizontal 1` for a file's horizontal pool, which it used to leave out. The layout asks the
  measure how a container is drawn (`Measure::container`), so it reads the side as the renderer
  does.
- **A relationship's classifiers are drawn with or without a label,** in angle quotes for a kind
  that comes down to a `uml` one, as a class's stereotype is, and in brackets otherwise. Before,
  a classifier was drawn only under a label, so the samples typed `"«include»"` as the label. The
  draw.io export writes the same line under the label.
- The quotes go by the relationship kind's library, read through the document's `use` lines,
  which a resolved view now carries (`ResolvedView::libraries`).
