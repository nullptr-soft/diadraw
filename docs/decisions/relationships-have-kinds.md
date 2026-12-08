# Relationships have kinds

A line's look came from three fixed spellings, `->`, `-->` and `<->`, and from tag style blocks,
so a UML inheritance, a BPMN message flow and an asynchronous call had no name of their own; a
`-->` meant "dashed" in the model and "reply" in a sequence. The review gave relationships kinds,
as elements have.

- **The kind is written in the arrow**: `a -[uml.inherits]-> b`, `a <-[kind]-> b`. `->>` is the
  built-in `async` kind, drawn dashed. `-->` is left to sequences and is an error in the model,
  which says to write `->>` or `->`; the line is kept, as async, so what names it still finds it.
- **Kinds are declared as element kinds are**: `kind weak = relationship { … }` or
  `kind event = async { … }`, and a library declares its own with their notation under
  `"relationships"` in its manifest. The new `uml` library has `inherits`, `realizes`, `composes`,
  `aggregates`, `depends`, `requires` and `provides`; `bpmn` has `message`, `association` and
  `data_association`.
- **A kind's notation goes over `style relationship` blocks** and under kind and tag blocks, so a
  block for every line leaves an inheritance's triangle alone.
  `style relationship uml.inherits { … }` restyles that kind.
- **No old spelling is kept.** Model JSON has `kind` in place of `line`, and the inspectors pick
  an arrow (`->` or `<->`) and a kind. The importers write kinds: PlantUML's class arrows, BPMN's
  message flows and associations, and Mermaid's dotted links.
