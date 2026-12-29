# Two stars bring in a view's neighbours

A container view in Structurizr shows the system's containers and whatever they talk to. A
DiaDraw view of a system showed the containers only, and every sample listed the people and
systems around them by hand (`include * customer payments`), which goes stale as soon as a line
is added.

- **`include **` in `view … of x` adds the scope and its neighbours to `*`.** The scope is drawn
  as an outline round its children. A neighbour is an element outside the scope with a line to
  or from anything inside it, at any depth and in either direction. It is drawn as itself, inside
  an outline of its parent only (one level up), so a container of another system comes in that
  system's outline; a top-level neighbour is a plain box. The scope's parent appears only as
  some neighbour's parent. Lines that would reach only such an outline are not drawn, so the
  outline does not pull in the rest of its system's traffic.
- **`*` does not change.** It is the scope's children, and a view with no `include` reads as
  `*`. The second star means the neighbours, not a deeper level, which the reference's
  "Gotchas for Structurizr users" says next to the other differences.
- **`exclude` removes from whatever the view holds,** the neighbours and their parents included. A
  parent the view excludes takes its neighbours with it
  ([since](excluding-a-container-takes-what-is-inside-it.md)), and one whose neighbours are all
  excluded is not drawn. `exclude **` is `exclude *`, with a warning.
- **A kind or a tag that picks nothing in `include`, or leaves nothing out in `exclude`, is a
  warning** (principle 4: a line that does nothing says so). A kind nobody has was already one; this covers a known kind
  that the view does not hold, and a library kind its built-in library lacks.
- The Structurizr importer keeps writing `include *` and the names, since that is what the
  workspace says.
