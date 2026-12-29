# A kind can draw its label under the name

Google Cloud's diagrams write the product under each element's name, "Orders" over "Cloud SQL",
because 186 of its 205 products share their category's icon: the icon alone does not say which
product it is. C4 does the same with its type line, `[Container: Java]`, which the renderer writes
by name for C4's kinds (`c4.cpp`). A second library that needs the line should not be a second
by-name exception in the renderer (principle 8). This is decision 4 of the design "Google Cloud
elements for DiaDraw", which the owner approved; the design itself is not in the repository.

- **A manifest kind says it with `kindLabel: true`.** Its elements draw the kind's `label` in the
  line under the name where C4 writes its type, before their classifiers:
  `db = gcp.cloudsql "Orders" classifier "PostgreSQL 15"` draws Orders over
  `[Cloud SQL: PostgreSQL 15]`. It is the classifier line, so a box, an icon and a library
  drawing all draw it, and the layout leaves room for it as for a classifier. Every app draws the
  SVG the core writes, so the web, GTK, macOS and Windows apps all show it.
- **It is the classifier line, not a second construct beside `stereotype`** (principle 2). A
  kind's `stereotype` is its own text, shown only beside a boundary's name; `kindLabel` writes
  the kind's `label`, on every element. Both end in the bracket beside a boundary's name, where
  the classifier line wins, so a kind that draws its label shows no stereotype beside a written
  name. `lib build` warns about a kind with both (a stereotype of its own or its direct base's,
  as the renderer reads it), and about one without a `label` of its own, whose id would be drawn,
  capitalised. It does the same for a kind that draws its label only in a notation, which turns
  it on for the kind or for one it is built on.
- **A box with compartment lines draws no label.** It says its classifiers above its name as a
  class does, in angle quotes, where a product's name does not belong; `lib build` warns about a
  `kindLabel` kind with compartments, its own or those it is built on. A document's kind that
  declares a compartment on such a kind gets no warning; dsl.md says what it draws.
- **A name that is not written is the label.** `db = gcp.cloudsql` draws Cloud SQL once, as its
  name, rather than `db` over `[Cloud SQL]`; so does an element named after its kind. A name
  counts as not written when it is the last part of the id, as for `hideName`, and a kind that
  hides its name still draws none. Editing the name on the canvas starts from `db`, the name
  the model holds, as it does for a hidden name.
- **Kinds built on it inherit it,** as they inherit `hideName`: the library's kinds each draw
  their own label, and can turn it off with `kindLabel: false`; a document's kind built on it
  draws the library kind's label. A notation can set it for its drawing of a kind. `lib build`
  reports a value that is not true or false.
- **An element that keeps an imported look is drawn as it came,** as for C4's type line: its
  label already says what it is.
- **C4 keeps its type line for now.** A kind with `kindLabel` writes no C4 type as well. Moving the
  c4 library and C4's built-in kinds onto the key, which removes the exception in `c4.cpp`, is
  left for a later change: the built-in kinds have no manifest to say it, and C4's types are
  capitalised (`Software System`) where labels are not.
- **The line is bracketed,** as a classifier line is everywhere else, rather than plain grey as
  Google's own diagrams draw it. A plainer line for some kinds would need every node drawing to
  know about it; it can come later as a style key for the classifier line.
- **A document can hide the kind's text with `kindText false`** (December 2026, at the owner's
  request that showing it be optional). It is a style key (principle 1: whether text is shown is
  a look), so `style * { kindText false }` hides it everywhere and a kind, tag or element block
  just there. It covers all the text a kind adds beside a name, the label above, C4's type line
  and a kind's `stereotype`, since a reader wants the drawing without the kind's words whichever
  mechanism wrote them. It is a word of its own, not the manifest's `kindLabel`: that one says a
  kind draws its label, this one that a document hides the kind's text (principle 3). The
  element's own classifiers stay, a name that is not written is still the label, and the layout
  sizes the box without the line. A theme's rule, a block for lines and a relationship kind's
  body warn (the layout reads sizes from the document's blocks and kinds, and a line's keyword is
  its meaning); a manifest's `style` warns, pointing a kind at `kindLabel`, and a library's key is
  dropped when it loads; `kindLabel` written in a document warns that the key is `kindText`.
