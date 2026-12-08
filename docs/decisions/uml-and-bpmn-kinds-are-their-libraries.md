# UML and BPMN kinds are their libraries'

The DSL built in thirty kinds, ten of them UML's and nine BPMN's, so a flowchart and a class
diagram shared one flat list of words, and nothing in a file said which notation it used. The
review decided that a small base set stays built in and every other kind is written with its
namespace, each namespace a library the file names with `use`.

- **Eleven kinds stay built in**: `person`, `system`, `container`, `component`, `database`,
  `process`, `decision`, `start`, `end`, `note` and `group`, the words no notation owns. The 17
  built-in themes colour nine kinds by name, and all nine are in this set.
- **UML's ten kinds are the `uml` library's** (`uml.class`, `uml.state`, `uml.initial`, …) and
  **BPMN's nine the `bpmn` library's** (`bpmn.task`, `bpmn.pool`, …). The short names stop
  working; an unknown `class` gets a warning that says which library has it and how to write it.
- **A library's kind carries its notation.** Its manifest entry takes `style` keys as a document's
  `kind` does (the interface's plain name, the final node's ring). What has no style key (a
  class's compartments, the solid activity nodes, the BPMN types) the renderer and the exporters
  draw by the kind's name in its library (`KindArt::notation`), not by the alias the document
  gives it, so `use "uml@^1" as u` with `u.class` draws a class.
- **The samples render as before**, byte for byte; they gained `use` lines and prefixes. The
  importers write the library kinds: BPMN writes `bpmn.user_task "Check"` for a shape that says
  its kind, and PlantUML writes `uml.class`, `uml.actor`, `uml.usecase`, `uml.state` and the
  activity nodes.
