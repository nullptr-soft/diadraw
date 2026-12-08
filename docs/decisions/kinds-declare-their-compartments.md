# Kinds declare their compartments

A class's `attribute` and `method` were two fixed clauses on any element, and the core drew a box
of compartments for `uml.class`, `uml.object` and any element that had one. UML has more
compartments than those two: an enumeration's literals, an object's slots, a state's behaviours, a
use case's extension points, a class's template parameters. A kind now declares the compartments
its elements draw, and a line in one is written with the compartment's name: `attribute "id:
UUID"`, `slot "id = 42"`, `behavior "entry / notify()"`.

- **The word is the compartment's name** (principles 1 and 3): `literal "RED"` reads as UML
  writes it, and `attribute` and `method` keep their spelling, so no document changes. One
  generic clause (`compartment literal "RED"`) would add a word every line repeats.
- **Kinds declare them, as data** (principle 8): a library manifest's kind lists
  `compartments`, each a name or `{ name, title?, keepEmpty?, placement: "corner"? }`; a kind
  in a document writes `compartment name` in its body, after those of its base. The renderer
  draws whatever the kind declares, in its order, so a new UML kind needs no code. The DSL
  declares names only for now: a title, an always-shown empty compartment and the corner
  placement are a library's, and a document's kind could say them later as it says its shape.
- **A word the kind lacks is an error, and the line is dropped** (principle 4): with any word
  accepted, `tech "Go"` would draw a stray compartment. The message names the kind's
  compartments, or the clause that was meant (`classifier`). Where the core cannot know the kind
  (a library on disk, an unknown kind) the lines are kept; the apps and `diadraw check` report a
  library kind's stray lines as errors too. A style key written as a line keeps its own error,
  that an element's look goes in a style block.
- **A document's kind draws its compartments in its order**, after its library base's, as a
  library kind's do. Redeclaring a compartment its base has is a warning.
- **The model stores compartments in the order first written**, each `{ name, lines }`; the
  inspector edits them all in one field, a line each, its word first (`attribute + id: UUID`).
- **Reserved names**: a compartment cannot be called after another clause, an end's fact, a word
  that starts a statement (`group`, `use`, `model`, `view`, `theme`, `kind`), `compartment` or an element style
  key, since its word would read as that clause, as that statement on a line of its own, or as a
  look written on the declaration. One predicate, `is_compartment_name`, holds them all.
- **The uml library's classifiers say which compartments always show**: a class, a data type, a
  signal and a stereotype keep an empty attribute compartment, an enumeration its literals and an
  object its slots (`keepEmpty`), where the core had listed those kinds by name.
- **Importers write the compartments a kind has**, read from the manifest: a classifier's
  attributes (values, slots) go in the kind's first compartment not drawn at its corner, and its
  operations in `method` when it has one, else with them. So the PlantUML and draw.io importers
  put an enumeration's values in `literal` and an object's in `slot`; members of a kind with no
  compartments (a `«device»` class in PlantUML) are dropped with a note. The draw.io export
  writes those two compartments back as a class box's rows, for a kind that always draws its box
  (`keepEmpty`) or whose first compartment is `attribute`.
- **Not done**: draw.io's class box has two sections, so the export leaves out a kind's other
  compartments (an enumeration's attributes, a class's template parameters, a state's
  behaviours, a document kind's own).
