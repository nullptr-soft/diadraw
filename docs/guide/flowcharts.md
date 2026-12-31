# Drawing flowcharts on the canvas

The flowchart library gives a flowchart its symbols: documents, tapes, manual operations, loops,
predefined processes and comments, 27 kinds in all. In the web app and in the desktop app you add
them, fill a loop or a predefined process with steps, and attach comments, all without typing.

```diadraw example
import "flowchart" as fc

model {
  order = fc:document "Order"
  check = decision "In stock?"
  each = fc:loop "For each line" {
    pick = process "Pick"
    pack = fc:manual "Pack"
    pick -> pack
  }
  bill = fc:predefined "Bill"
  remark = fc:comment "Ask the warehouse"
  order -> check
  check -> each "yes"
  each -> bill
  remark -[fc:annotates]-> check
}

view main {
  include *
}
```

| To                                          | Do this                                        | What is written                     |
| ------------------------------------------- | ---------------------------------------------- | ----------------------------------- |
| Add a symbol                                | Choose it in **Add shape**                     | `loop1 = fc:loop "New loop"`        |
| Change what a step is                       | Pick another **Kind** in Properties            | `ship = fc:document "Ship"`         |
| Add steps to a loop or a predefined process | Select it and choose **Diagram ▸ Open inside** | `view each of each`, the first time |
| Attach a comment to a step                  | Draw a line between the two                    | `remark -[fc:annotates]-> check`    |

[The flowchart library](../libraries/flowchart.md) lists the library's kinds and what each one
draws.

## Adding a symbol

**Add shape**, in the toolbar over the canvas, opens the list of what you can add. ⇧A opens it
from the canvas.

![Add shape in the web app with the Flowchart library chosen: its kinds by group, each with a small picture](images/add-shape.png)

| Part of the list        | What it holds                                                                               |
| ----------------------- | ------------------------------------------------------------------------------------------- |
| The names down the left | **Common shapes**, then each built-in library: **Flowchart**, **UML**, **ER**, **BPMN**…    |
| **Common shapes**       | The built-in kinds, `process`, `decision`, `start` and `end` among them                     |
| **Flowchart**           | The library's kinds in four groups: Operations, Data and media, Flow control and Annotation |
| The search field        | Looks through every library at once, by name, kind, library, group or keyword               |

Click a kind to add it: the list closes, and the new symbol is selected on the canvas. **Enter** in
the search field adds the first match. The list opens again on the library you used last.

### What adding writes

The new element goes into the model, and into the view when the view lists its elements. The first
flowchart symbol brings the library's `import` with it:

```
import "flowchart" as fc

model {
  loop1 = fc:loop "New loop"
}
```

Undo takes the two away in two steps. The name the library gets depends on the document:

| The document                          | A new loop is                                |
| ------------------------------------- | -------------------------------------------- |
| Does not import the flowchart library | `fc:loop`, with `import "flowchart" as fc`   |
| The same, and `fc` names something    | `fc2:loop`, with `import "flowchart" as fc2` |
| Has `import "flowchart" as f`         | `f:loop`                                     |
| Has `import "flowchart"`              | `flowchart:loop`                             |

`fc` names something when an element, a named line, a scenario, a declared kind or another library
has that name.

## Changing a kind

Select a step and type or pick another kind in **Kind**, under **General** in
[Properties](panels.md#the-properties-panel). The field offers the built-in kinds and those of the
libraries the document imports.

A line has a kind too. Its **Kind** field is under **Advanced** in the line's Properties:

| The line's kind | How the line is drawn             |
| --------------- | --------------------------------- |
| `fc:transport`  | With a double arrowhead           |
| `fc:link`       | With a zig-zag                    |
| `fc:deferred`   | Dotted                            |
| `fc:jump`       | With a bar across where it starts |

Clear the field and the line is a plain flow line again.

## Steps inside a loop or a predefined process

A loop (`fc:loop`) holds the steps it repeats, and a predefined process (`fc:predefined`) holds the
steps of its subroutine. The chart draws the two differently:

| The symbol           | In a view of the whole chart                          |
| -------------------- | ----------------------------------------------------- |
| A loop               | Its begin and end limits, with its steps between them |
| A predefined process | The process alone. A view of it draws its steps       |

To add steps, select the loop or the process and choose **Diagram ▸ Open inside**. The canvas
shows the view of that element. The first time, it writes one, named after the element:

```
view each of each {
  include *
}
```

| In that view                                 | What happens                                              |
| -------------------------------------------- | --------------------------------------------------------- |
| **Add shape**                                | Adds the step inside the element                          |
| Nothing is inside yet                        | The status line shows a warning: the view shows nothing   |
| The view's name, at the right of the toolbar | Lists the views: pick the main one to see the whole chart |

In the main view, Add shape adds a step beside the loop, with the loop selected or not.

**Open inside** works on every element that can hold others, a plain `process` and a system among
them. It is greyed out for one that cannot, such as a decision, a document or a comment.

## Attaching a comment

Draw a line between a comment (`fc:comment`, or a kind of your own built on it) and a step, from
either end:

- drag the round handle on the right of the selected one onto the other;
- or choose **Connect** in the bar by the selection, then click the other.

The line becomes the comment's attachment, dashed and without arrowheads. It is written from the
comment, whichever way you drew it:

```
remark -[fc:annotates]-> check
```

Every other line you draw between flowchart symbols is a plain flow line (`->`). Two libraries
choose a line's kind the same way: [ER diagrams](er-diagrams.md#lines-between-entities), and UML
for [an interface and what provides it](relationships.md#endpoints-and-ports).

A library says which kinds each of its line kinds joins, in its manifest's `connects`
([Relationship kinds in the manifest](../libraries/relationships.md#lines-drawn-on-the-canvas)).
