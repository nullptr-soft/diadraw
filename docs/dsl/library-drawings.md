# What the built-in libraries draw

The kinds of the built-in libraries carry their drawing:

```
import "uml"

model {
  begin = uml:initial
  open = uml:state "Open"
  done = uml:final
  begin -> open
  open -> done
}
```

`begin` is a dot, `open` a rounded box and `done` a ring.
[Kinds of the built-in libraries](built-in-library-kinds.md) lists the kinds.

## UML

| Kind                                                   | Drawn as                                                                                                                                 |
| ------------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------- |
| A class or an object                                   | A box with the compartments its kind declares (see [Compartments](compartments-and-ends.md)). An object's name is underlined             |
| A data type, an enumeration, a signal and a stereotype | Such a box too, headed by their keyword («dataType»)                                                                                     |
| `uml:initial` and `uml:junction`                       | Dots, solid in the theme's text colour                                                                                                   |
| `uml:fork` and `uml:join`                              | Bars, solid in the theme's text colour                                                                                                   |
| `uml:final`                                            | A ring                                                                                                                                   |
| `uml:interface`                                        | A ball, a socket or a ball in a socket with its plain name (see [Provided and required interfaces](provided-and-required-interfaces.md)) |
| History states                                         | Circles with H or H\*                                                                                                                    |
| An exit point and a flow final                         | Crossed circles                                                                                                                          |
| `uml:terminate`                                        | A cross                                                                                                                                  |
| A time event                                           | An hourglass                                                                                                                             |
| Input and output pins, and entry and exit points       | [Ports](ports-and-groups.md) of the action or the state they belong to                                                                   |
| An activity partition                                  | A swimlane with its name at the top                                                                                                      |

| Kind                                                          | Drawn with          |
| ------------------------------------------------------------- | ------------------- |
| A send signal action                                          | A point             |
| An accept event action                                        | A notch             |
| A call behavior action                                        | A rake              |
| A component and an artifact                                   | Their icons         |
| Devices, execution environments and deployment specifications | Their keywords      |
| An n-ary association                                          | Its name underneath |

A `uml:comment` is a note that is part of the model, joined to what it explains by
`-[uml:annotates]->`. A view's `note` is a remark about one picture.

### UML kinds that hold others

An element of a UML kind that holds others is drawn in its kind's drawing:

| Kind                                 | Drawn as                                 |
| ------------------------------------ | ---------------------------------------- |
| A package                            | A folder with its name in the tab        |
| A node                               | A box in three dimensions                |
| A state                              | A rounded box with a line under its name |
| An activity                          | A rounded box                            |
| An interruptible or expansion region | A dashed rounded box                     |

Such a drawing, of any UML kind that holds others, is unfilled so that what it holds shows:

- A package's tab takes the `fill`. Its `bodyFill` colours the rest, under the tab, as it
  colours a frame's body.
- A drawing without a tab (a node's box, a state's rounded box, name and all) is all body, so its
  `bodyFill` colours the whole of it.
- The box of a [compartment in the corner](compartments-and-ends.md#with-children-in-the-view)
  takes the `fill` too.

One that holds nothing is drawn filled with its `fill`, and its `bodyFill` does nothing until it
holds something.

## Flowcharts

Each flowchart kind draws its symbol:

| Kind          | Drawn as                                                         |
| ------------- | ---------------------------------------------------------------- |
| `fc:tape`     | A tape reel                                                      |
| `fc:parallel` | Two bars without a name                                          |
| `fc:comment`  | Its text beside a bracket                                        |
| `fc:loop`     | A loop round the steps it repeats, with its begin and end limits |

`fc:predefined`'s children are its definition, drawn only in a view of it. A line drawn to an
`fc:comment` on the canvas is written `-[fc:annotates]->` from it.

A flowchart line kind draws its mark: `-[fc:link]->` a zig-zag, and `-[fc:transport]->` a double
arrowhead.

## ER

The `er` library's entity is a table of its attributes. Its line kinds (`-[er:relates]->`,
`-[er:participates]->`, `-[er:subtype]->`) draw an end's multiplicity as a crow's foot in place of
its text (see [The er library](../libraries/er.md)).

## BPMN

BPMN's notation is drawn from the kind of an element and the facts it states
([The bpmn library](../libraries/bpmn.md) lists the facts):

| What is drawn                          | From                                            |
| -------------------------------------- | ----------------------------------------------- |
| An event's ring                        | Its kind and `interrupting`                     |
| An event's marker                      | `trigger`. It is filled on a throw or end event |
| A task's icon                          | Its kind                                        |
| The markers along an activity's bottom | `loop` and `compensation`                       |
| A choreography's bands                 | Its `party` facts and `initiator`               |

The first party's band is at the top and the second's at the bottom, which is how the BPMN import
and export read and write them.

A pool is a swimlane with its name down the left side. So is a lane in a view that runs to the
right. In a view that runs down, a lane's name is at its top.

An exclusive gateway draws its X unless its style says `gatewayMarker false`.

```
import "bpmn"

model {
  review = bpmn:usertask "Review" loop parallel
  late = bpmn:boundary "2 days" on review trigger timer interrupting false
  ok = bpmn:exclusive "Approved?"
  review -> ok
}
```

## Sizes of their own

Some kinds also have a size of their own, which a view's `size` line overrides:

| Kind                           | Size                                 |
| ------------------------------ | ------------------------------------ |
| A lollipop                     | 24 × 24                              |
| An actor                       | 48 × 64                              |
| A final node                   | 32 × 32                              |
| An initial node                | A 28 × 28 dot, as any unnamed circle |
| History states                 | 28 × 28                              |
| `uml:decision` and `uml:merge` | 40 × 40                              |
| A pin                          | 12 × 12                              |
| An entry or exit point         | 16 × 16                              |

## Kinds that draw no name

These draw no name unless they are given one: an initial node, a final node, a fork, a join, a
junction, a `uml:decision`, a `uml:merge`, a history state, a terminate, a flow final and an
expansion node.

`begin = uml:initial` is a dot, and `begin = uml:initial "Start"` a dot named Start.
