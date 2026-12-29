# Drawing flowcharts on the canvas

The flowchart library (`import "flowchart" as fc`) gives a flowchart its symbols: documents,
tapes, manual operations, loops, predefined processes, comments and the rest (see
[libraries](../libraries.md) for the full list). Every app lets you add them, open what a loop
or a predefined process holds, and attach comments without typing.

## Adding a symbol

**Add** in the toolbar opens a panel beside the canvas with a picture of each kind: the built-in
kinds (`process`, `decision`, `start`, `end`, …) under **Basic**, then **Flowchart** with the
library's kinds grouped as the library groups them: Operations, Data and media, Flow control and
Annotation. The search at the top of the panel narrows it to the kinds whose name, library or
group holds what you type, and the panel stays open until you close it or press **Add** again.

In the web app **Add shape** in the toolbar over the canvas opens a pop-up instead: **Common
shapes** (the built-in kinds) and each built-in library (**Flowchart**, **UML**, **ER**, **BPMN**,
**C4**…) down the left, and the chosen one's kinds, shapes and fragments by group on the right.
⇧A opens it from the canvas with the keyboard in its search field, which looks through every
library at once (by name, kind, library, group or keyword); Enter adds the first match.

![Add shape in the web app with the Flowchart library chosen: its kinds by group, each with a small picture](images/add-shape.png)

Clicking one adds an element of that kind to the view on the canvas. If the document does not
use the flowchart library yet, its `import` is written at the same time:

```
import "flowchart" as fc

model {
  loop1 = fc:loop "New loop"
}
```

Undo takes the two lines away in two steps. The `import` gets the alias `fc`, or `fc2`, `fc3`… when an element, a named line, a scenario, a declared
kind or another library already has that name. A document that already uses the library keeps its own alias, so with
`import "flowchart" as f` a new loop is `f:loop`.

To change a step's kind afterwards, pick another one in the inspector's **Kind** field; a line's
kind (`fc:transport`, `fc:link`, `fc:deferred`, `fc:jump`) is the **Kind** field of the line's
inspector.

## Steps inside a loop or a predefined process

A loop (`fc:loop`) owns the steps it repeats, and a predefined process (`fc:predefined`) owns
the steps of its subroutine. To work on them, select the loop or the process and choose **Open
Inside** in the **Diagram** menu of the web app or the desktop app. It shows the view of that element (`view … of`), and writes one when there is
none, named after the element:

```
view loop1 of loop1 {
  include *
}
```

Until something is added, `diadraw check` and the editor warn that the view shows nothing: it is
the element's children it draws. In that view **Add** makes children of the element, so what you
add is inside the loop or the subroutine. Pick the main view again in the view picker to see the
whole chart. Open Inside works on any element that can contain others, not only flowchart ones: on a system it opens a
view of its containers.

## Attaching a comment

Draw a line between a comment (`fc:comment`, or a kind of your own built on it) and a step, from
either end, and it becomes the comment's attachment: a dashed line without arrowheads, written
from the comment whichever way you drew it.

```
note -[fc:annotates]-> check
```

Every other line drawn on the canvas stays a plain flow line (`->`), except between ER elements
([ER diagrams](er-diagrams.md#lines-between-entities)) and between a UML interface and what can provide it
([Endpoints and ports](relationships.md#endpoints-and-ports)). The library says which kinds `fc:annotates`
joins (its manifest's `connects`).
