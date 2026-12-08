# The flowchart library

Flowcharts get a `flowchart` library (`use "flowchart@^1" as fc`) with 27 element kinds and 5 line
kinds, from Ecma-4 (which agrees with ISO R1028), ISO 5807's additions and draw.io's palette.
`process`, `decision`, `start` and `end` stay built in, so existing flowcharts and the themes that
colour them keep working. The library's alias is `fc` in the docs and in the hint: a flowchart kind
written without its library gets a hint with `use "flowchart@^1" as fc` and `fc.tape` (`fc2`, `fc3`…
when the document already has the name, numbered as the apps' Add numbers it), as the docs write it, until a
manifest key can give a library's preferred alias.

- **A library kind can be built on another kind** (principle 2: no new syntax, the manifest's
  `kind` key, which a shape already has). The operations (`fc.merge`, `fc.sort`, …) are built on
  the built-in `process` and the media (`fc.tape`, `fc.document`, …) on the library's own
  `fc.data`, so `style process { … }` and `include fc.data` reach the whole family, and a tape is
  still data. A medium is a kind, not a property of one data kind: the kind already carries its
  outline and its size. As a declared kind does, it also takes the compartments of the kinds it
  is built on (theirs first), and their size and `hideName` when it gives none.
- **Eighteen new base shapes**, each named as the flowchart kind that draws it (principle 3: a
  word is one symbol whether it is a kind or a shape), so `fc.tape` draws `tape` and
  `fc.papertape` draws `papertape`; the one exception is `bracket`, `fc.comment`'s outline, as
  a comment's look is the bracket beside its text. They are outlines anyone can give an element
  with `shape`. The draw.io export writes each as draw.io's nearest flowchart stencil, and the
  importer reads those stencils back as the kinds that draw them (see "A draw.io flowchart imports
  as the flowchart library's kinds"). The loop limit's outline comes with the change that draws a
  loop around its body.
- **By name in the core** (principle 8): a communication link's zig-zag is drawn by its kind's
  notation name (`flowchart.link`), since no line style key says it. It is listed with the other
  exceptions.
- **Not kinds**: connectors (a view draws them), crossings and junctions (routing), the ellipsis
  (a view that leaves steps out), and interpreted or reproduced cards (a classifier on
  `fc.card`). `fc.comment` with `fc.annotates` follows `bpmn.annotation` and its association.
- **A base kind's `shape` rule reaches the family**: `style process { shape hexagon }` reshapes
  the flowchart's operations too, as a rule for `bpmn.task` already reshapes the BPMN shapes
  built on it. A document's declared kind with a `shape` of its own keeps it, since that shape
  is the nearer kind's.
