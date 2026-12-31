# Removed property keys

Some of what a model says was once written as a property, such as `prop "uml.attributes" "…"`.
It is a clause, a kind or a fact now, and the old key is an error that shows what to write.

## Keys that are clauses now

| Removed key                             | Write                                               |
| --------------------------------------- | --------------------------------------------------- |
| `uml.attributes`                        | [`attribute "…"`](compartments-and-ends.md)         |
| `uml.methods`                           | `method "…"`                                        |
| `uml.sourceMultiplicity`                | [`source multiplicity "…"`](relationship-ends.md)   |
| `uml.targetMultiplicity`                | `target multiplicity "…"`                           |
| `bpmn.attachedTo`, `bpmn.attachedToRef` | [`on`](attached-elements.md) and the element's name |

## BPMN keys that are kinds and facts now

The bpmn library's kinds and [facts](kind-facts.md) replaced these keys.

`bpmn.type` is the element's kind, such as `bpmn:usertask`. A sub-process with
`bpmn.triggeredByEvent` is a `bpmn:eventsubprocess`. `bpmn.initiatingParticipantRef` is the
`initiator` fact, with the participant's name.

An element's other keys are these facts:

| Removed key                                  | Write                               |
| -------------------------------------------- | ----------------------------------- |
| `bpmn.loop`, `bpmn.loopType`                 | `loop parallel`                     |
| `bpmn.eventDefinitions`                      | `trigger timer`                     |
| `bpmn.parallelMultiple`                      | `trigger parallelmultiple`          |
| `bpmn.isInterrupting`, `bpmn.cancelActivity` | `interrupting false`                |
| `bpmn.isForCompensation`                     | `compensation true`                 |
| `bpmn.instantiate`                           | `instantiate true`                  |
| `bpmn.eventGatewayType`                      | `parallel true`                     |
| `bpmn.isCollection`                          | `collection true`                   |
| `bpmn.default`                               | `default true` on the line it names |

A line's keys are these facts:

| Removed key                 | Write                  |
| --------------------------- | ---------------------- |
| `bpmn.isDefault`            | `default true`         |
| `bpmn.condition`            | `condition "approved"` |
| `bpmn.associationDirection` | `towards target`       |

A conditional event's `bpmn.condition` stays a property: it is what the event's trigger names.

On a bpmn kind that has no such fact, the error says to remove the key. The exception is
`bpmn.triggeredByEvent "true"` on an ad-hoc sub-process or a transaction. It is a BPMN attribute
no fact holds, so it is kept as `prop "bpmn.attr.triggeredByEvent"`, as the BPMN import keeps it.

## How a BPMN attribute is spelt

A BPMN attribute that no kind or fact holds is kept as a property, spelt `bpmn.<name>` or
`bpmn.attr.<name>`:

| The attribute                                                                     | Its spelling                                                                                |
| --------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------- |
| One a fact of the item's kind says on its BPMN type                               | The fact. `bpmn.attr.<name>` is the same error as the removed key                           |
| One the export writes itself from a property                                      | `prop "bpmn.<name>"`, which the error on `bpmn.attr.<name>` shows                           |
| One the export writes itself from the item                                        | None. Both spellings are errors                                                             |
| One of the BPMN schema that the export writes back out from `prop "bpmn.<name>"`  | `prop "bpmn.<name>"`, as the import writes it. `bpmn.attr.<name>` is an error that shows it |
| A vendor's, one whose key is retired, and one the export reads for something else | `bpmn.attr.<name>`, as the import keeps them                                                |

The rows mean these attributes:

- A fact says a start's `isInterrupting`, a gateway's `default` and an association's
  `associationDirection`, so a fact has one spelling.
- The export writes from a property `id` on any item, a pool's `processRef`, a call activity's
  `calledElement` and a data object reference's `dataObjectRef`.
- It also writes a message flow's `messageRef` from a property, unless its `message` fact says it.
  `prop "bpmn.messageRef"` beside that fact is an error too.
- The export writes from the item `name`, a line's `sourceRef` and `targetRef`, and a group's
  `categoryValueRef`. The error shows `name` as the name or the line's label.
- Attributes of the schema are `implementation`, `messageRef`, `startQuantity` and others, such as
  a send task's `prop "bpmn.messageRef"`.
- The export reads for something else an event's `messageRef`, which is its message definition's,
  and `isExecutable`, which is a pool's process's.

### The same rules on other items

- These rules hold on elements of kinds from no library too, by the BPMN type the export gives
  them, without the fact rules.
- A `group` and a kind declared on it are a group.
- A plain line's type comes from its ends at export, so its `name`, in either spelling, is only
  removed.
- A data association has no name in BPMN, so its label is not written.

### Two keys that are read in one place

| Property                   | An error                              |
| -------------------------- | ------------------------------------- |
| `prop "bpmn.isExecutable"` | off a pool                            |
| `prop "bpmn.messageRef"`   | on an event without a message trigger |

The error shows the kept spelling, `bpmn.attr.<name>`, or `trigger message` for an event of a bpmn
kind that writes no trigger.

A message trigger is a `trigger message`. It is also a `trigger multiple` or `parallelmultiple`
whose comma-separated `bpmn.triggers` lists message or lists nothing.
