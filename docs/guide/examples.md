# Examples

The web app, the desktop app and VS Code ship these seventeen diagrams to open, read and change. On
the website each is drawn here, with a link that opens it in the web app.

To open one from the app you are in:

| Where                           | How                                                     |
| ------------------------------- | ------------------------------------------------------- |
| The web app and the desktop app | Choose **File ▸ Examples…**, then an example            |
| VS Code                         | Run **DiaDraw: Open Example…** from the Command Palette |

An example opens as a new document, so nothing you change touches the example itself. In the web app
and the desktop app it takes the place of the open diagram, and the app asks first if that one has
unsaved changes. Undo does not bring the old one back.

## BPMN

### Order process

One pool with two lanes, exclusive and parallel gateways, and a timer on the edge of a task.

[Order process](../../corpus/bpmn-01-order-process.draw)

### Claim collaboration

Two pools with messages between them, a gateway that waits for an event, a data store and a text
annotation.

[Claim collaboration](../../corpus/bpmn-02-claim-collaboration.draw)

## C4

### Shop checkout

A storefront and its services, each box placed by hand. A second view shows the inside of the
checkout API.

[Shop checkout](../../src/apps/web/src/checkout.draw)

### Banking

The system context of an internet bank. A second view shows its containers.

[Banking](../../corpus/c4-02-banking.draw)

### Event platform

Services round an event bus. A second view adds the reporting.

[Event platform](../../corpus/c4-03-event-platform.draw)

### Freeform notes

A note at a place of its own, and a line with an arrow at both ends.

[Freeform notes](../../corpus/c4-04-freeform-notes.draw)

## ER

### Company

One model in four notations, a view for each: crow's foot, as here, Chen, IDEF1X and Barker.

[Company](../../corpus/er-01-company.draw)

## Flowchart

### Login

One decision, and a loop back for another try.

[Login](../../corpus/flow-01-login.draw)

### Order fulfilment

Branches done in parallel, and their merge.

[Order fulfilment](../../corpus/flow-02-order-fulfilment.draw)

### CI pipeline

Groups for the stages of a pipeline. The web app opens on this one the first time, as
**Welcome**, and on your last diagram after that.

[CI pipeline](../../corpus/flow-03-ci-pipeline.draw)

### Support ticket

Several decisions, a loop back to the queue, and two kinds declared in the file.

[Support ticket](../../corpus/flow-04-support-ticket.draw)

## UML

### Class library

Attributes and operations, an interface, an abstract class, and the lines between classes with their
multiplicities.

[Class library](../../corpus/uml-01-class-library.draw)

### Sequence checkout

Messages and replies, a `loop` and an `alt` frame, an asynchronous message and a note.

[Sequence checkout](../../corpus/uml-02-sequence-checkout.draw)

### Activity order

A decision and its merge, a fork and a join.

[Activity order](../../corpus/uml-03-activity-order.draw)

### State order

Transitions with events, guards and actions, and a state with states inside.

[State order](../../corpus/uml-04-state-order.draw)

### Use case shop

Actors, a `system` as the boundary round the use cases, «include» and «extend», and an actor that is
a special case of another.

[Use case shop](../../corpus/uml-05-use-case-shop.draw)

### Component shop

Components, with the interfaces they provide as balls and the ones they require as sockets.

[Component shop](../../corpus/uml-06-component-shop.draw)

## Draw your own

[C4](c4-diagrams.md), [flowcharts](flowcharts.md), [sequence diagrams](sequence-diagrams.md),
[UML](uml.md), [ER](er-diagrams.md) and [BPMN](bpmn-diagrams.md) each have a page that says how such
a diagram is drawn. The examples are `.draw` files in the repository's `corpus/` folder, except **Shop
checkout**, which the apps keep in a version of their own.
