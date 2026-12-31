# DSL principles

The principles the DSL is designed by, from the consistency review of November 2026. Each has a
test question, which a change to the language answers, and a standing: what happens when a change
goes against it. The [`/dsl-review`](../.claude/commands/dsl-review.md) command checks every
change to the DSL against this page. [decisions/](decisions/README.md) records how each step of the
review applied them.

| No. | Principle                                     | Standing                            |
| --- | --------------------------------------------- | ----------------------------------- |
| 1   | Separate the model from its presentation      | Firm rule, before 7                 |
| 2   | One construct for each purpose                | Firm rule                           |
| 3   | One meaning for each word                     | Firm rule                           |
| 4   | Nothing fails silently                        | Firm rule                           |
| 5   | A change stays local                          | Firm rule                           |
| 6   | The user's words, not the machinery's         | Direction                           |
| 7   | The short form is the right form              | Direction, yields to 1              |
| 8   | Built-ins are not special, as far as possible | Best effort, with listed exceptions |
| 9   | The language changes, files do not break      | From version 1.0.0                  |

**What the standing means.** A change that goes against a firm rule is a blocker unless the owner
has confirmed that exception for that change, and the pull request says so. A direction is where
the language is going: a change may stop short of it, but does not move away from it without a
reason in the pull request. A best effort is followed where it can be done; where it cannot, the
exception is written in the list under principle 8, and a change does not add one without a
reason.

## 1. Separate the model from its presentation

The model says what exists and how it behaves. Views, styles and themes say how it is drawn.

**Test:** would this line still be true if the diagram were drawn differently? If yes, it belongs
in the model. If no, it belongs in a view, a style rule or a theme.

- In: elements, relationships, their kinds, classifiers, tags, descriptions and scenarios (the
  messages are behaviour) in the model. A tag is a label for picking items, and it need not say
  what the item is: `tag "blue circle"` is a tag like any other, not a look in the model (the
  owner's ruling, December 2026). Participant order, numbering, layout, `pin`, `align`,
  decorations and every look in views, style rules and themes.
- Out: `shape` or a look on a model declaration (a look goes in a `style` block that names the
  element), steps defined in a view, a position or a colour written in the model.
- Imported draw.io files follow it too: the importer writes draw.io's looks as style rules, one
  `style tag "…"` block per look, with its shape, and a block that names the item for what only it
  has (where its label or its box is). Each item takes a tag that names its look by colour and
  shape (`tag "blue ellipse"`). The look is in the blocks; the tag only picks the items, so it is
  no exception of its own.

**Precedence:** principle 1 comes before principle 7. Where the shortest form would put
presentation in the model, separation wins.

## 2. One construct for each purpose

Each purpose has exactly one construct, and similar constructs are merged (`tech` and the
stereotype became one `classifier`).

**Test:** is there already a way to say this? If there is, the new spelling replaces the old one,
or is not added.

- Out: a second keyword, clause, block form or value spelling for something the language can
  already say. An old spelling kept alongside the new one is a second construct too, so until
  version 1.0.0 a change replaces the old spelling outright (see principle 9).
- Purposes that already have their one construct: a short classifying line beside the name
  (`classifier`), setting a look (`style` blocks, and a theme for the whole diagram), a note (one
  word order), saying where something goes (a view's
  statements), on-off values (`true` and `false`).
- An exception the owner confirmed (December 2026): the interfaces a `uml:component` provides and
  requires are said by `uml:provides` and `uml:requires` lines to a `uml:interface`, or listed by
  name with `provided "…"` and `required "…"`
  ([why](decisions/a-component-lists-its-interfaces-as-text-too.md)).

## 3. One meaning for each word

A keyword or symbol means the same thing wherever it appears. This is the other half of
principle 2.

**Test:** does this word mean the same thing in every block?

- Out: a word that is a kind in one block and a shape in another, a symbol that means two things
  (`-->` was dashed or a reply), a selector word that picks differently in `include` and in
  `style`, a name that is both a kind and an id (a kind's name cannot be an id).

## 4. Nothing fails silently

Every line either has an effect or gets a message.

**Test:** if this line is ignored, does the user hear about it?

- In: a warning for a style key one or two letters from a known one, for a selector that picks
  nothing, for a clause written twice (the last valid value wins, whatever the clause), for a
  kind nothing has; an error that shows the spelling to write where an old one was removed.
- Out: a value, clause or statement that is parsed and then dropped, or read as something else,
  without a diagnostic.

## 5. A change stays local

A line does not depend on distant lines, and an edit touches only what it names.

**Test:** if I delete or mistype this line, what else changes?

- Out: generated ids that shift when another line changes, a line that resets properties it does
  not name, a list that swallows the next line, several statements that must agree for one
  diagram, a canvas edit that rewrites lines it did not change.

## 6. The user's words, not the machinery's

Values and names come from diagramming, not from an import format or an internal id.

**Test:** would someone who has never seen draw.io guess this?

- Direction: `bold true` rather than `fontStyle 1`, a line's name rather than a generated id,
  `true` printed as `true`. Imported files may still carry draw.io's values, so a readable name
  needs a mapping both ways before it replaces one.

## 7. The short form is the right form

The least text gives a correct diagram, and each extra word adds something. It yields to
principle 1.

**Test:** what is the least a user must write here?

- Direction: a kind carries its notation (shape, default size, label position), so a file does
  not repeat it; one statement where several had to agree; `include **` rather than neighbours
  listed by hand.

## 8. Built-ins are not special, as far as it can be done

What a built-in does, a library or a document should be able to define the same way. This is a
best effort. Where the core still does something by name, the exception is written down below,
and new work does not add one without a reason.

**Test:** could a library have defined this? If not, is the exception written down?

Exceptions on `main`, each with where the core does it by name:

- **A theme's `style note` rule** also colours the note decorations, which have no kind
  (`finish_theme` in `src/render/src/theme.cpp`): a theme colours every note of a diagram at once.
  `note` is a base, not an element's kind (`kNoteBase`): the lowering also names it for the
  error on `x = note` and `kind note`, and for the warning on a document's `style note` that
  styles no element.
- **Compartments** are declared by kinds, as data: a kind names its compartments (`compartment`
  in a DSL kind, `compartments` in a library manifest), and an element of it is drawn as a box
  with them (`draws_compartments` in `svg.cpp`). What stays by name is the object's underlined
  name (`uml:object`), and the importers' choice of where a classifier's operations go: in
  `method` when the kind declares it (`builtin_member_compartments`), since a manifest does not
  say which compartment holds operations. They put no members in a compartment with a title, which
  says what else its lines are. The draw.io import and export know a component's `provided` and
  `required` lists and their headings (`kInterfaceLists` in `drawio_uml.hpp`), since the rows of
  draw.io's class box say nothing of which compartment they are; the import also reads a small
  square with a name in it as a port on a component's edge alone.
- **Classifier brackets:** a classifier is drawn in square brackets, and in angle quotes for a
  `uml` kind (`svg.cpp`).
- **BPMN notation no part can draw** (`svg.cpp`): a `bpmn:dataobject`'s, `bpmn:datainput`'s and
  `bpmn:dataoutput`'s `state` under its name, a `bpmn:pool`'s three bars for `multiple true`, a
  choreography activity's bands named by its `party` facts and shaded by its `initiator`, an
  association's arrowheads by `towards`, and a sequence flow's slash for `default true` and its
  diamond for a `condition` leaving an activity. They read facts a library declares, but what
  they draw is written in the core until a manifest can say "a label taken from a fact" and "a
  line's look by a fact's value". Everything else of BPMN's notation is the library's `drawing`.
- **C4's notation** (`src/render/src/c4.cpp`, `src/model/src/views_c4.cpp`,
  `src/library/src/c4.cpp`): the type line C4's kinds write before their classifiers
  (`[Container: Java]`, by the built-in C4 kinds' names and the `c4` library's labels), a
  `c4:node`'s `instances` drawn `x3` in its corner, a `c4:instance` drawn and styled as what its
  `of` names, with its own blocks over that (and labelled so in the draw.io export,
  `src/io/src/drawio_export.cpp`), while selectors pick it as written, the lines a view
  draws between instances in one `c4:environment` from the lines between what they are `of`
  (`src/model/src/views_instances.cpp`), and the warnings for an instance's `of` (and what the
  inspector's `of` pop-up and completion offer, `c4_offers_deployed_only` in
  `src/library/src/c4.cpp`); and a legend names the built-in C4 kinds by that type and an
  instance with a look or shape of its own `… instance` (`… replica` for a kind declared on it;
  `src/render/src/legend.cpp`). They are written in the core until a manifest can say "a fact
  drawn in a corner", "drawn as the element a fact names" and "a line drawn between elements
  whose fact names joined elements, within a container of a kind". A manifest kind can now draw
  its label as that line (`kindLabel`), but the built-in C4 kinds have no manifest to say it and
  C4 writes its types capitalised (`Software System`), so the type line stays by name until those
  are settled.
- **A flowchart communication link's zig-zag** is drawn for the `flowchart:link` line kind
  (`line_mark` and `zigzag_of` in `svg.cpp`): no line style key says a mark in the middle of a
  line yet.
- **UML notation** is drawn by the kind's notation name (`svg.cpp`, the UML notation section):
  the marks and outlines of history states, exit points, flow finals, terminates, send and accept
  actions, time events, call behavior actions, components, artifacts, models, expansion nodes and
  output pins; the container drawing of packages, nodes, states, activities and regions; the
  keyword a keyword dependency writes on its line (`«include»`); the lightning bolt of
  `interrupts`; and the solid fill of an initial node, a fork, a join and a junction (also in the
  draw.io export, `src/io/src/drawio_export.cpp`), and the background fill of a final node and the
  other ring-like pseudostates. The line keywords are one table, `uml_line_keyword` in
  `src/library/src/builtin.cpp`, since a manifest's relationship has no keyword field yet. A library manifest has
  no way to say a mark yet, and these are UML's own notation.
- **The import properties** that `diadraw strip` and Remove import properties take out are known by
  name: `drawio.*` and `structurizr.style` (`is_import_property` in
  `src/model/include/diadraw/model/model.hpp`). The importers are part of the core, not of a
  library, and no manifest can say that a property only records what an import read.
- **A UML interface's ball and socket** are drawn by name: a `uml:interface` that `uml:provides`
  lines end at is a ball, one that `uml:requires` lines end at a socket, and both a ball in a
  socket (`svg.cpp`, `interface_outline`); the lines to it take a plain or a realization look, and
  the layered layouts lay a requiring line out from it (`graph.cpp`). Lowering warns, for the
  `uml` library only, about such a line that ends at anything but an interface
  (`check_uml_interface_lines` in `src/dsl/src/lower_facts.cpp`). The editor's Add Provided Interface,
  Add Required Interface and Provided ⇄ Required write and switch those two kinds by name
  (`Session::add_interface` and `switch_interface_line` in `src/editor/src/session.cpp`), and
  the canvas joins a ball and a socket by the same names (`joinable_interfaces` and
  `Session::join_interfaces`), and not two balls or two sockets (`joining_connects` in
  `editor.hpp`, and its copy `joiningConnects` in `src/wasm/src/index.ts`). The draw.io export writes such an interface as draw.io's ball,
  socket or ball-in-socket shape and its lines plain, and the draw.io, Mermaid and PlantUML
  importers read those shapes and lollipops back into the same kinds (`ball_style` in
  `src/io/src/drawio_export.cpp`, `interface_line` in `src/io/src/drawio_uml.cpp`, and
  `src/io/src/plantuml/structural.cpp`). draw.io's component templates draw the same symbol by
  hand, so its importer also reads a small circle such lines end at as one (`vertex_kind` in
  `src/io/src/drawio_uml.cpp`), and the export gives the lines back the ends that draw it
  (`circle_mark` in `src/io/src/drawio_export.cpp`). A
  manifest cannot say "a line's end draws a mark on its target", "lay this line out the other
  way" or "these two line kinds are each other's opposite" yet.
- **A keyword as a classifier warns** in lowering (`check_kind_classifier` in
  `src/dsl/src/lower_model.cpp`), for the `uml`
  library only: a classifier on a uml element that is a uml kind's `stereotype` (`uml:node …
classifier "device"`), or on a uml line that is a keyword dependency's keyword, names the kind
  to write, or says that it repeats its own kind's keyword.
- **A kind's `stereotype` is drawn by library:** a `uml` kind draws it as its keyword, «device»
  over the name of a leaf or a container (`svg.cpp`); another library's kind draws it only on a
  container, as `Name [stereotype]`. UML's keyword is part of the element's notation, where the
  other libraries' stereotype says what a boundary holds.
- **A library's preferred alias:** a new `import` of the flowchart library is written
  `import "flowchart" as fc`, the alias the docs write, and a draw.io stencil set's under its name
  without `drawio-` (`import "drawio-aws4@^…" as aws4`), as its importer has always written it (`fc2`,
  `fc3`… when the document has the name). The unknown-kind hint, the apps' Add (the web's too), the
  web palette, the draw.io importer, MCP's `reference` and completion in `import "…"` write them
  (`preferred_library_alias` and `new_library_use` in `src/library/src/builtin.cpp`); completion
  keeps the library's own name when the document already writes names under it. The warning for
  an alias no `import` declares writes the line for a built-in library whose preferred or default
  alias it is (`unimported_alias` in `src/dsl/src/lower.cpp`). No manifest key gives a library's
  preferred alias yet.
- **No range for a built-in library:** a new `import` of a built-in library is written without a
  range (`import "uml"`), since it comes with the app, and one of a library on disk with its major
  version (`new_import_range` and `is_builtin_library` in `src/library/src/builtin.cpp`, used by
  completion, MCP's `reference`, the `use` error and the apps' Add). A manifest cannot say "comes
  with the app".
- **Add's flowchart, uml, er, c4, gcp and aws kinds:** the apps' Add offers the flowchart, uml, er,
  c4, gcp and aws libraries' kinds (`ADD_LIBRARIES`
  in `src/apps/web/src/add-menu.ts`): no manifest key says that Add offers a
  library's kinds yet.
- **C4's four built-in kinds in the notation check:** `person`, `system`, `container` and
  `component` count as the `c4` library's kinds when the on-request notation check infers a
  view's notation (`kC4Kinds` in `src/dsl/src/notation_check.cpp`): they are no library's, and no
  manifest can say that a built-in kind is a library's word. `database` and `queue`, which C4's
  type line also names (`src/render/src/c4.cpp`), are left out with the other built-in kinds,
  which belong to no notation: a flowchart, a UML or a BPMN diagram draws them too.
- **`external` is not a predefined style:** every built-in theme colours the `external` tag, but
  the inspectors' swatches leave it out, a swatch click never takes it off, and its theme rules
  stay in the theme's layer while its other tag rules take the tag step (`takes_tag_step` in
  `src/render/src/theme.cpp`), as it says what an element is: the C4 and draw.io importers write
  it and the draw.io export reads it. A theme has no way to say which of its tag rules are looks
  to pick yet.
- **The twelve built-in kinds, the base `note`** (which no element is, the comment kinds are
  built on and a theme's `style note` names) and the base shapes are defined in the core (the
  kind table in [DSL reference](dsl/element-kinds.md#the-built-in-kinds)), not in a library. So
  is which of them can't contain other elements (`person`, `decision`, `start`, `end` and `port`,
  in `can_contain` in `src/model/src/model.cpp`). A library's kind says it in the manifest
  (`canContain`), and a
  document's kind has no way to say it yet: it takes it from the kind it is built on.
- **A library kind's `owns`, and whether the library has an element kind,** are checked for the
  built-in libraries only (`check_owned_kinds` in `src/dsl/src/lower_model.cpp` and
  `check_library_kind` in `src/dsl/src/lower_kinds.cpp`): the language reads their manifests, while a library on disk is known
  only to the host, which checks its kinds (`library::LibraryCheck::unknown_references`).
- **Ports:** an element of kind `port`, or of a kind built on it, is drawn on its owner's edge
  rather than inside it, and a line to it ends there (the draw.io importer reads a component's
  small empty square on its edge as one, `vertex_kind` in `src/io/src/drawio_uml.cpp`; `place_ports` in
  `src/layout/src/ports.cpp`, which also grows a port without a written size, in a view that
  spreads its lines, along its side to hold them `kMinParallelLineGap` apart; ports on one side
  keep their declared order, and the layered engine weighs where a line leaves or enters its port
  on the side the flow leaves or enters by when it orders a layer, by `port_order` in
  `src/layout/src/layered.cpp`; lines on one track leave a port side by side, along its outer
  side, by `separate_parallel_lines` in
  `src/layout/src/separate.cpp`). In a view (`ViewResolver::members`
  and `ViewResolver::idle_selectors` in `src/model/src/views.cpp`): a view that draws the owner
  draws its ports too, so `include api`
  picks `api.http`; a port the view names, or reaches as a neighbour, brings its owner; `*` in a
  view of the owner does not pick its ports, nor do they count as what it holds for the "shows
  nothing" warning (`check_scope_has_children` in `src/dsl/src/lower_views.cpp`); and a sequence has a lifeline only for a port a step
  names. Ports do not make their owner a container (`svg.cpp`, the editor's drop
  targets, move and fit, and the draw.io export). `side` in a block for an element or kind not
  built on `port` is a warning (`check_selector_kinds` in `lower_model.cpp`), and so is a key that
  places a shape's label in one for a port (`check_port_label_positions` there). The model's operations refuse a port without an
  owner or with children (`src/model/src/operations.cpp`). A port is neither a group nor in one
  (`in`): lowering (`groups_in`, `resolve_in`) and the operations (`membership_problem`,
  `port_problem`) refuse both, and the layout and the renderer ignore such a membership in a
  model from elsewhere (`to_layout_graph`, `svg.cpp`).
- **A category set's marks** (the `category` base shape): the circle shows `o` when the facts its
  kind declares say `overlap overlapping`, and its stem is double when they say `complete true`,
  written or the kind's defaults (`category_look` in `svg.cpp`); a kind that declares neither draws
  `d` and a single stem. A manifest's `marks` and `factStyles` cannot say this: a mark is text for a
  fact that holds, not a symbol for each of a fact's values (`o` for `overlapping`, `d` for
  `disjoint`), and no style key draws a double stem. The ER library's notations draw these two facts
  the same way: `er:chen` and `er:idef1x` keep the core's circle (IDEF1X's own complete and
  incomplete category symbols are not drawn), and `er:barker` leaves the set out (`hidden`) when
  its subtypes go inside their supertype, and draws it otherwise. A notation that draws IDEF1X's
  symbols needs the marks in its data rather than in the core.
- **The `drawio` theme** is what a draw.io import picks (`is_drawio_theme` in
  `src/model/src/model.cpp`, followed through the themes a document declares): under it an item with a look of its own (a tag's or a
  kind-and-tag block) is drawn with
  draw.io's defaults where its look says nothing (`src/render/src/svg.cpp`), and its tag blocks,
  its kind-and-tag blocks and the blocks that name it are folded into its own style (`ImportedLooks`, used by `resolve_view` and the draw.io export), in every view
  whatever theme the view picks; the import's builder (`src/io/src/builder.cpp`) and the
  editor's swatches (`src/editor/src/tag_looks.cpp`) follow it. Only the document's theme
  counts, not a view's, and a library theme that extends `drawio` does not. `prop "drawio.id"` is
  only the cell's id for the export, so an item draws the same with it or without; lowering reads
  it only to word the pre-1.0 error for a file imported when looks were on the declarations
  (`old_drawio_import` in `src/dsl/src/lower_styles.cpp`). A line whose blocks hide what its ends
  say is warned (`check_style_over_ends` in `src/dsl/src/lower_model.cpp`). Its right-angled lines bend as draw.io
  bends them in a fixed view: through their waypoints, and halfway between two boxes that face
  each other when they have none (`drawio_bends` in `src/layout/src/fixed.cpp`). An item with a look
  of its own draws no label of its kind (`kindLabel`), as its label already says what it is; one
  the importer read as its kind, its look dropped, draws it (`add_kind_label` in
  `src/render/src/kind_label.cpp`). The notation check does not check the shapes of a document
  under the theme, which are draw.io's (`notation_warnings` in
  `src/dsl/src/notation_check.cpp`).
- **The `bpmn` library's BPMN keys:** lowering checks the `prop "bpmn.…"` keys of elements and
  lines, in any document, against the BPMN type the export gives the item
  (`resolve_bpmn_props` in `src/dsl/src/lower_facts.cpp`): its kind of the library named `bpmn`, or
  for an element of a kind from no library the type its built-in kind reads as (`start`,
  `group`…, or the one a declared kind is built on). A retired key shows the fact the kind
  has; a kept `bpmn.attr.<name>` may not restate a fact of a bpmn kind, an attribute the export
  writes itself on that type (an `id`, a line's ends, a call activity's `calledElement`), or an
  attribute of the BPMN schema the export writes back from `bpmn.<name>`; an unprefixed
  `bpmn.<name>` the export writes from the item (`bpmn.name`, a line's `bpmn.sourceRef`, a
  group's `bpmn.categoryValueRef`) or reads for something else on that type (a task's
  `bpmn.isExecutable`, an event's `bpmn.messageRef` without a message trigger) is an error;
  and a `bpmn.element` the kind cannot be warns. The BPMN import and export are the core's, and
  the tables and rules they share with lowering (types and kinds, `bpmn_fact_attribute`,
  `bpmn_written_type`, `bpmn_type_for_generic_kind`, `bpmn_export_writes`,
  `bpmn_ref_is_attribute`, `bpmn_standard_attribute`, `bpmn_written_back`) live with the
  built-in libraries (`src/library/include/diadraw/library/builtin.hpp`); how an event's
  triggers combine is read by lowering as the export reads it.

## 9. The language changes, files do not break

Old spellings are read with a warning, and tools write only the current one.

**Test:** does every existing file still open, and does the printer write one form?

- Applies from version 1.0.0. Until that release DiaDraw has a handful of users who know the
  language may change, so a change replaces the old spelling outright: the parser stops reading
  it (an error or a warning shows the new spelling), and the samples, the reference, its
  translations and the tutorial change in the same pull request.
