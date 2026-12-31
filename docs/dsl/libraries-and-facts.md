# Properties DiaDraw reads

`prop "key" "value"` stores any key. DiaDraw reads the keys on this page.

## Keys from draw.io

The draw.io import writes the keys that start with `drawio.`. Among them:

| Key                                   | What it keeps                                                            |
| ------------------------------------- | ------------------------------------------------------------------------ |
| `drawio.id`                           | The id of the draw.io cell an element was imported from                  |
| `drawio.style`                        | draw.io's style string as it was, for the export                         |
| `drawio.key`                          | A table row's key column's text, where it says more than the row's facts |
| `drawio.keyWidth`, `drawio.nameWidth` | The widths of a table row's key and name cells                           |
| `drawio.derived`                      | `"1"` on an element the draw.io import made up                           |

The draw.io export gives `drawio.id` back to the element. The key does not change how the element
is drawn (the `drawio` theme does, see
[Diagrams imported from draw.io](drawio-diagrams.md#the-drawio-theme)).

`drawio.key`, `drawio.keyWidth` and `drawio.nameWidth` are on a row imported from a draw.io Entity
Relation table. They keep draw.io's look of the row. What the row is (`key true`,
`alternate "AK1"`) prints as its facts.

A numbered `FK1` is a key that says more than the row's facts. The draw.io export writes the row's
cells back from these keys:

| Cell of the row               | What the export writes                                                                                             |
| ----------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| The key                       | `drawio.key` while it says the same facts as the row, and otherwise the marks of the row's facts, `PK,FK`          |
| A type added since the import | Of the row beside the key: half when the kept name width leaves the type no room, and at least a quarter otherwise |

On an imported er shape, a kept `drawio.style` follows the element on export: its underline,
dashes, double ellipse and double rhombus say what the element states.

The draw.io import makes up an element for something draw.io draws as part of another shape: an
event sub-process's start event, which draw.io draws as its corner marker. The draw.io export
leaves an element marked `drawio.derived "1"` out, unless a line is drawn to it.

## Keys from BPMN

Keys that start with `bpmn.` keep BPMN details for the BPMN import and export round trip. Among
them:

| Key                                          | What it keeps                                                           |
| -------------------------------------------- | ----------------------------------------------------------------------- |
| `bpmn.triggers`                              | What a `trigger multiple` event combines, as in `"message,timer"`       |
| `bpmn.definitionIds`                         | The ids of the event's event definitions                                |
| `bpmn.timer`, `bpmn.messageRef` and the like | What each event definition names                                        |
| `bpmn.element`                               | Which BPMN type an element was, when its kind stands for several        |
| `bpmn.multiplicity`                          | A `multiple true` pool's bounds as `"min..max"`, when they are not 2..2 |
| `bpmn.attr.<name>`                           | Any other attribute, written back as it was                             |

`bpmn.triggers`, `bpmn.definitionIds`, and `bpmn.timer`, `bpmn.messageRef` and the like hold a
trigger's details, until those details are facts. A message flow names the message it carries with
its `message` fact when the diagram draws the message, and keeps `bpmn.messageRef` when it does
not.

A pool's bounds read `"0..10"`, or `".."` for none. For the name in `bpmn.attr.<name>`, see
[how a BPMN attribute is spelt](removed-property-keys.md#how-a-bpmn-attribute-is-spelt).

`bpmn.element` takes values such as these:

| Value                  | On                                                                         |
| ---------------------- | -------------------------------------------------------------------------- |
| `"implicitThrowEvent"` | A `bpmn:throw`                                                             |
| `"dataStore"`          | A `bpmn:datastore`                                                         |
| `"property"`           | A `bpmn:dataobject` that is a process's property, which BPMN does not draw |

A type the kind cannot be is a warning, and so is the key on a kind that is not from the bpmn
library. The kind's own type is then written.

## Related chapters

### Models in several files

`import "people.draw"` reads another `.draw` file and adds what it declares to this one. See
[Models in several files](models-in-several-files.md).

### Element kinds from libraries

A library can add element kinds, which a document names through the library's alias, as in
`acme:topic`. See [Element kinds from libraries](library-element-kinds.md).

### Notations

A view can draw a library's kinds another way with `notation`, as in `notation er:chen`. See
[Notations](notations.md).

### Kind facts

A library kind can declare facts: clauses its elements or lines state about themselves, as in
`trigger timer`. See [Kind facts](kind-facts.md).
