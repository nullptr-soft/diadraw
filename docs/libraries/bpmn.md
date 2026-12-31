# The bpmn library

`import "bpmn"` gives BPMN 2.0's elements, one kind each. What BPMN draws as a marker is a fact
that the element states: `trigger timer`, `loop parallel`. Version 1.1.0 has 41 kinds, 4
relationship kinds and 2 fragments.

```diadraw example
import "bpmn"

model {
  received = bpmn:start "Order received" trigger message
  check = bpmn:usertask "Check stock" loop parallel
  ok = bpmn:exclusive "In stock?"
  ship = bpmn:servicetask "Ship"
  sorry = bpmn:sendtask "Apologise"
  done = bpmn:end "Done"
  received -> check
  check -> ok
  ok -> ship "yes" condition "in stock"
  ok -> sorry "no" default true
  ship -> done
  sorry -> done
}

view process {
  include *
}
```

## Every kind

[Every kind of the bpmn library](../../assets/builtin/bpmn/diadraw-library.json)

### Every kind of line

[Every kind of line of the bpmn library](../../assets/builtin/bpmn/diadraw-library.json#relationships)

## Kinds

| Group          | Kinds                                                             |
| -------------- | ----------------------------------------------------------------- |
| Activities     | `task`, seven typed tasks built on it, and `callactivity`         |
| Sub-processes  | `subprocess`, and three built on it, such as `transaction`        |
| Events         | `start`, `catch`, `throw`, `boundary` and `end`, built on `event` |
| Gateways       | Five, such as `exclusive` and `parallel`, built on `gateway`      |
| Data           | Four built on `data`, such as `dataobject`, and `message`         |
| Artifacts      | `annotation` and `group`                                          |
| Swimlanes      | `pool` and `lane`                                                 |
| Choreographies | `choreographytask`, `subchoreography` and `callchoreography`      |
| Conversations  | `conversation`, and two built on it                               |

These are the groups that the apps list the kinds under. The language reference lists every
name, with the sub-processes among the activities
([Kinds of the built-in libraries](../dsl/built-in-library-kinds.md#bpmn)), and says what is drawn
from which fact ([What the built-in libraries draw](../dsl/library-drawings.md#bpmn)).

A kind that is built on another takes its facts, so a `usertask` has a task's `loop`. The
notation is original artwork, drawn from the library's 65 parts.

`event`, `gateway` and `data` say `abstract: true`. No element is one of them:

```text
"bpmn:event" is what other kinds are built on; write one of them: bpmn:start, bpmn:catch,
bpmn:throw, bpmn:boundary or bpmn:end
```

## Facts of an activity

| Fact           | Values                                       | Drawn at the bottom of the box          |
| -------------- | -------------------------------------------- | --------------------------------------- |
| `loop`         | `none`, `standard`, `parallel`, `sequential` | A loop arrow, upright bars or flat bars |
| `compensation` | `true` or `false`                            | A rewind mark                           |

A `task`, a `subprocess`, a `callactivity` and the kinds built on them take both. The three
choreography kinds take `loop`.

`calls` says what a call kind calls. The first value is the one that it has without the fact:

| Kind               | Values of `calls`                                                             |
| ------------------ | ----------------------------------------------------------------------------- |
| `callactivity`     | `process`, `task`, `usertask`, `manualtask`, `scripttask`, `businessruletask` |
| `callchoreography` | `choreography`, `choreographytask`                                            |
| `callconversation` | `conversation`, `collaboration`                                               |

A `process`, a `choreography` and a `collaboration` are drawn with a plus.

## Facts of an event

`trigger` is the marker in an event's ring. Each event kind has its own values, and the first is
the one that it has without the fact:

| Kind       | Values of `trigger`                                                                                                          |
| ---------- | ---------------------------------------------------------------------------------------------------------------------------- |
| `start`    | `none`, `message`, `timer`, `conditional`, `signal`, `multiple`, `parallelmultiple`, `error`, `escalation`, `compensation`   |
| `catch`    | `message`, `timer`, `conditional`, `link`, `signal`, `multiple`, `parallelmultiple`                                          |
| `throw`    | `none`, `message`, `escalation`, `compensation`, `link`, `signal`, `multiple`                                                |
| `boundary` | `message`, `timer`, `escalation`, `error`, `cancel`, `compensation`, `conditional`, `signal`, `multiple`, `parallelmultiple` |
| `end`      | `none`, `message`, `escalation`, `error`, `cancel`, `compensation`, `signal`, `terminate`, `multiple`                        |

A `start` and a `boundary` also take `interrupting`. With `interrupting false` the ring is
dashed.

A `boundary` is written `on` its activity. That says what it belongs to, and the view still
places it ([Attached elements](../dsl/attached-elements.md)).

## Other facts

| Fact                 | On                                      | What it says                                 |
| -------------------- | --------------------------------------- | -------------------------------------------- |
| `instantiate`        | `receivetask`, `eventbased`             | It starts a new process instance             |
| `parallel`           | `eventbased`                            | A starting gateway waits for all its events  |
| `collection`         | `dataobject`, `datainput`, `dataoutput` | It is a collection: three bars               |
| `state`              | `dataobject`, `datainput`, `dataoutput` | Its state, drawn under its name: `[paid]`    |
| `multiple`           | `pool`                                  | Many participants of a kind: three bars      |
| `party`, `initiator` | The three choreography kinds            | The pools in its bands, and the one unshaded |

`party` is written once for each pool: `party buyer party seller`
([Kind facts](../dsl/kind-facts.md)).

## Lines

A plain `->` between flow nodes is a sequence flow. The library gives it two facts
([Plain lines](relationships.md#plain-lines)):

| Fact            | Drawn as                                                       |
| --------------- | -------------------------------------------------------------- |
| `condition "…"` | A small diamond at the start of a flow that leaves an activity |
| `default true`  | A slash across the start of the flow                           |

The four relationship kinds:

| Kind               | Drawn as                                           |
| ------------------ | -------------------------------------------------- |
| `messageflow`      | Dashed, from a hollow circle to a hollow arrowhead |
| `association`      | Dotted                                             |
| `dataassociation`  | Dotted, with an open arrowhead                     |
| `conversationlink` | A thick line                                       |

Two of them take a fact:

- A `messageflow` names the `message` that it carries, a `bpmn:message`.
- An `association` says `towards none`, `towards target` or `towards both`, which gives it its
  arrowheads. The kind says `twoWay: "towards both"` ([Facts](relationships.md#facts)).

## Fragments

| Fragment            | What it adds                                                             |
| ------------------- | ------------------------------------------------------------------------ |
| Approval loop       | A message start, a review task and an exclusive gateway that loops back  |
| Task with a timeout | A user task with a timer boundary event that leads to an escalation task |

## Import and export

| What               | What it does                                                                         |
| ------------------ | ------------------------------------------------------------------------------------ |
| The BPMN import    | Writes these kinds and their facts, and keeps each id as `prop "bpmn.id"`            |
| The BPMN export    | Writes the kinds and facts back as BPMN's elements and attributes                    |
| The draw.io import | Reads draw.io's BPMN palette as these kinds: its markers as facts, its lanes as `in` |
| The `bpmn` mapping | Records the kind for each of 39 BPMN element types, such as `userTask`               |

## Names before version 1.1

Before version 1.1 the library had a shape for each marker, such as `user_task` and
`start_event_timer`, and a `message` line. Its `renamed` lists 140 such kinds and 2 relationship
kinds, so that an old name is an error that says what to write
([Renamed kinds](manifest.md#renamed-kinds)):

```text
"bpmn:user_task" was renamed: write bpmn:usertask
```

[DiaDraw's code](../guide/code.md#libraries-that-a-script-writes) says which script writes the
library.
