# Examples

Every app ships a set of example diagrams to open, read and change. On macOS, Linux and Windows
they are under **File › Examples**; in the web app they are under
**Help ▸ Examples**. Choosing one opens it as a new, untitled document, so nothing you change touches the
example itself; save it under a name of your own to keep it.

The first time you open the web app, it shows `flow-03-ci-pipeline`, a CI pipeline drawn as a
flowchart, with a comment that invites you to edit it from either side. After that it reopens
your last diagram.

| Example                       | What it shows                                                                                                                                                          |
| ----------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `bpmn-01-order-process`       | A BPMN process in one pool with two lanes: message start, user, send, manual and service tasks, exclusive and parallel gateways, a timer boundary event, a data output |
| `bpmn-02-claim-collaboration` | A BPMN collaboration of two pools with message flows, an event-based gateway, a business rule task, a data store and a text annotation                                 |
| `c4-01` … `c4-04`             | C4 system and container diagrams, groups, a freeform note                                                                                                              |
| `er-01-company`               | A company's ER model drawn four ways: crow's foot, Chen (`notation er:chen`), IDEF1X and Barker                                                                        |
| `flow-01` … `flow-04`         | Flowcharts with decisions and loops                                                                                                                                    |
| `uml-01-class-library`        | A UML class diagram: attributes and operations, an interface, an abstract class, inheritance, realization, composition, aggregation, multiplicities                    |
| `uml-02-sequence-checkout`    | A UML sequence diagram: activations, a `loop` and an `alt` frame, replies, an asynchronous message, a note                                                             |
| `uml-03-activity-order`       | A UML activity diagram: initial and final nodes, a decision and its merge, a fork and a join                                                                           |
| `uml-04-state-order`          | A UML state machine: transitions with events, guards and actions, a composite state                                                                                    |
| `uml-05-use-case-shop`        | A UML use case diagram: actors, a system boundary, «include» and «extend», actor generalization                                                                        |
| `uml-06-component-shop`       | A UML component diagram: components, provided interfaces as lollipops, required interfaces                                                                             |

The examples are the `.draw` files in the repository's `corpus/` folder, which also serve as
test and benchmark documents: every one of them must parse without a warning and lay out every
view with all its hints honoured.

## How the UML and BPMN examples are drawn

DiaDraw has no separate UML or BPMN diagram types; the examples use the ordinary DSL:

- **Class diagrams** use the uml library's `uml:class` kind (`use "uml@^1"`) with an
  `attribute "…"` or `method "…"` line in its compartments for each member and `classifier "…"`
  for the stereotype. An association's ends are clauses under the line, `source "owner"
multiplicity "1"` and `target multiplicity "0..*" navigable`. The kinds of line are the
  library's relationship kinds, such as `-[uml:inherits]->`, `-[uml:associates]->` and
  `-[uml:composes]->`, which bring their notation.
- **Sequence diagrams** are scenarios in the model, drawn by a view `of` each (see the [DSL reference](../dsl.md#scenarios)).
- **Activity and state diagrams** use the uml library's `uml:initial` and `uml:final` nodes,
  `uml:fork` and `uml:join` bars and `uml:state` boxes, with `decision` for decisions and merges.
- **Use case diagrams** use `uml:actor` and `uml:usecase` inside a `system` element, which is
  drawn as the system boundary.
- **BPMN** uses the built-in `bpmn` library (`use "bpmn@^1" as bpmn`): one kind per BPMN element
  (`bpmn:usertask "Check"`, `bpmn:exclusive "Valid?"`), with what BPMN draws as a marker written as
  a fact (`bpmn:start "Order received" trigger message`), and its `bpmn:pool` and `bpmn:lane` kinds
  draw as swimlanes in a [fixed view](fixed-views.md), which is how BPMN tools lay a process out.
  The flow nodes belong to the pool and say which lane lists them, after their facts (`check =
bpmn:usertask "Check order" in sales`). A boundary event is a `bpmn:boundary` pinned on its task's
  edge, written `on` its task so a BPMN export attaches it.
