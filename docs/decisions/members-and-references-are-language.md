# Members and references are language

A class's members, a line's multiplicities and a boundary event's task were property strings
(`prop "uml.attributes" "a\nb"`, `prop "bpmn.attachedTo" "ship"`) that the core read by name.
They are clauses now: `attribute "…"` and `method "…"`, one member each and repeatable, on any
element; `multiplicity "src" "tgt"` on a line, `""` for a bare end; and `on <element>`, the element
this one is attached to.

- **Why** (principles 1, 2 and 6): a key in a string is invisible to the language. The editor
  could not complete it, check it or follow a rename, and a typo (`uml.atributes`) drew nothing
  without a word. A member written one per clause is a line the inspector and a patch can change
  alone, where a `\n`-joined value was rewritten whole.
- **`on` is a reference**: it resolves as a line's end does, from the innermost scope out and
  declared before or after, and a rename rewrites it. It cannot name the element itself, what it
  contains, or an element attached to it in turn. Removing an element removes what is attached
  to it,
  as it removes what it contains, since a boundary event without its task means nothing.
- **The old keys are errors** that show the clause to write, rather than warnings that keep
  reading them: two spellings of one thing is what principle 1 rules out. The key is dropped.
- **Importers and the export** write and read the clauses: the PlantUML importer's members and
  multiplicities, the BPMN importer's `attachedToRef` as `on`, and the BPMN export's
  `attachedToRef` from `on`.
- **Not done**: `on` draws nothing yet. A boundary event is still placed by its pin; placing it
  on its task's edge from `on` alone is left for later.
