# UML editor controls

Every app's Add lists the uml library's 55 kinds in a UML submenu, as it lists the flowchart's
(`kAddLibraries`, `ADD_LIBRARIES`), and the first one writes `use "uml@^1"` with it.

- **The uml kinds have categories** in the manifest, as the flowchart's do, so Add and the web
  palette group them: Classifiers, Use cases, States, Control nodes (initial, final, fork, join,
  decision, merge and flow final, which state machines and activities share), Packages,
  Annotation, Deployment and Activities.
- **A category is one section** of Add even where the manifest writes its kinds apart (the uml
  manifest keeps the order its kinds were added in, so `initial` comes long before `merge`).
  Sections come in the order the manifest first names them.
- **A new element is named from the manifest** (principle 7, a kind carries its notation): "New"
  and the kind's label as a sentence writes it ("New accept event action"), and no name at all for
  a kind with `hideName`, so an initial node, a final node or a fork draws no label it should not
  have. Add, the session's create (the web app's Add) and a kind dropped from the web palette name
  it the same way, from the label a document's libraries resolve (`library::builtin_kind_name`
  for Add's new `use`). This names flowchart elements from their labels too ("New predefined
  process"), and `fc.parallel`, which hides its name, gets none.
- **Which libraries Add offers is still by name** (`kAddLibraries`, `ADD_LIBRARIES`), now two of
  them: a principle 8 exception, listed with the others, until a manifest key says that Add
  offers a library.
