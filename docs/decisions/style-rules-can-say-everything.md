# Style rules can say everything

Before warning on `shape` and inline styles, style blocks have to be able to say what they say.

- **A style block takes `shape`,** a base shape or `alias.shape`, as a `kind` body does. It sits
  between the element's own `shape`, which wins, and its declared kind's. It is applied when a
  view is resolved and by the exporters, before the declared kind, so the drawing code sees one
  `shape` as before.
- **A selector can name one element** by its id, as `include` does. There is no new field: the
  rule's `kind` holds the name, and a rule matches when it is the element's kind as written or its
  id. Lowering records the name as a reference to the element, so renaming the element renames
  the selector, in the editor and through the model operation, while the name is not also a kind
  in use. A name that was both an element and a kind in use styled both, with a warning, until
  "A kind's name is not an id" made the clash an error. For the same reason a rename that undo could not
  reverse is refused: onto the name of a block when no element uses that name as a kind (the
  block would start naming the element), or onto a kind in use while a block names the element
  (the block would stay with the kind). A rule that names an element is more specific than any kind or tag rule, and one that
  also has a tag more still.
- **Pools and lanes are swimlanes by their kind**, with a header across the top. The samples
  wrote `shape swimlane style "horizontal=0"` on each; now `style pool { horizontal 0 }` turns the
  name down the left side for every pool. The side header is not the default because the
  automatic layouts pad a container at the top only.
- `style container { shape cylinder }` used to be ignored, since a block's keys were drawn but
  `shape` was not one of them; it now draws every container as a cylinder.
