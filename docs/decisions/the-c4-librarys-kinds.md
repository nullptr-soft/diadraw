# The c4 library's kinds

C4 is the notation DiaDraw speaks best: its abstractions (person, software system, container,
component) and its data shapes (database, queue) are built-in kinds, the level comes from nesting,
a technology is a `classifier` and an external element is `tag "external"`. The `c4` library was
shapes, and each shape named the kind it draws, which made it a kind too: `c4.person_ext` was a
second spelling of `person … tag "external"`, against principle 2. Deployment had no meaning:
deployment nodes and instances came in as cube-drawn systems with `prop "instanceOf"`. This is
decisions 3, 4, 5 and 9 of the "Semantic C4 model for DiaDraw" design.

- **The shape-kinds are retired** (principle 2). The library's shapes no longer say a kind, so
  they are looks (`style db { shape c4.database }`), and its `renamed` lists each old kind with
  what to write: `"c4.person_ext" was renamed: write person … tag "external"`, `c4.database` is
  `database`, `c4.web_browser` is `c4.browserapp`. A style rule or a view selector, which say a
  kind and a tag but no name, is shown `person tag "external"`, and a kind declaration, which can
  say neither, that it takes no tag. "Did you mean" offers only shapes that are kinds. Adding one
  of the shapes from a library adds a box drawn with it, as any library's shapes do.
- **`c4.browserapp` and `c4.mobileapp` are kinds**, built on `container`, drawn with the
  library's browser and phone artwork: an app on the user's device is a different thing from a
  server-side container. A microservice, a file system, a bucket or a console app is a
  container or a database with a look, not a kind.
- **Deployment is four kinds and two facts**, as BPMN and ER state theirs: `c4.environment`,
  `c4.node` (fact `instances`, text, drawn `x3`), `c4.infrastructure` and `c4.instance` (fact
  `of`, an element). `of` is the word a view uses for what it is about (`view v of shop`), and
  here too it names the element the item is about. An instance of anything but a system, a
  container, a database or a queue (or a kind built on one), or one without `of`, is a warning.
- **An instance is drawn as what it is an instance of.** The view's copy of the instance takes that
  element's kind, and its name, classifiers, description and inline look where the instance gives
  none, with that element's tags before its own (`views_c4.cpp`). A view's selector picks it as it
  was written, by `c4.instance`, a kind declared on it and its own tags, as Structurizr's deployment
  views do: `include container` brings in the containers, not their instances, and `style container`
  reaches them only through `of`, under their own blocks (principle 3). Its look is inherited
  through `of`, as its name is: it is styled as that element is, by that element's kind, tags and id
  (and its `*` blocks), and then by its own blocks from the kind step on, in their usual order, a
  kind declared on it first (`rule_style`). Its shape goes the same way: its own (written, a block's
  but a `*` block's, a declared kind's), else that element's. So a container's look, its theme
  colours and its type line reach its instances, nothing is written twice (principle 5), and
  `style c4.instance { … }` or `kind vm = c4.instance { … }` restyle the instances they pick over it. An
  instance whose name is its id's last part, written or not, takes the element's name.
- **C4's kinds write their type**, `[Container: Java]`, `[Software System]`, `Shop [Software
System: Kubernetes]`, `[Deployment Node: Ubuntu 22.04]`, as C4's notation, Structurizr and
  draw.io's palette do: the built-in C4 kinds by C4's names, and the c4 library's kinds by their
  label with each word capitalised, unless they are built on one of C4's kinds: a browser app is a
  `[Container: React]`. A box drawn with compartments says its classifiers as a class does, without
  the type. Other kinds keep their classifier line. An imported item that
  keeps its draw.io look is drawn as it was. This changes every C4 render once, and it reaches
  the boxes the PlantUML importer writes as `system` or `component` for PlantUML's generic
  `rectangle`, `node` and `component`.
- **By name in the core** (principle 8): the instance drawn as its `of`, the type line by C4's kind
  names and the `c4.` library, the node's `instances` count and the instance checks. A manifest key
  for a kind's type label and for a fact drawn in a corner would let a library say these itself;
  until then they are the c4 library's.
- **A node's instance count is drawn in its bottom right corner**, not the top right the design
  first said: a node with children is a boundary whose name runs along its top.

Not yet: the draw.io export of an instance
as what it is of (the export works from the written model). (Add > C4 came in
[C4 editor controls](c4-editor-controls.md), the instance lines and the importers in
[An instance's lines are drawn, not written](an-instances-lines-are-drawn-not-written.md), and
draw.io's palette in [its own decision](drawios-c4-palette-is-read-as-the-c4-kinds.md).) A view of an environment shows its nodes, not what is inside them; a deployment
diagram names the nested levels, or `include *` in a view of everything. A boundary is as wide
as its children, so a long name with its type can run past it; that is the layout's, for all
boundaries.
