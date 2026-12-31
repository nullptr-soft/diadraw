# What only a notation draws

Most keys of a [notation](notations.md) change how a kind looks. Seven are a notation's alone.
Six of them change which boxes and lines a view draws, or where, and `participation` changes
what one end of a line shows:

| Key                   | The view draws                                           |
| --------------------- | -------------------------------------------------------- |
| `attached: true`      | An element outside its parent, joined to it by a line    |
| `node`                | A line as a box between its ends                         |
| `participation: true` | A double line or a `(min,max)` pair at one end of a line |
| `nest: true`          | A line's source inside its target, and no line           |
| `hidden: true`        | Nothing for an element, and its children in its parent   |
| `keyArea`             | A table's rows that state a fact first, above a line     |
| `listed: true`        | An element as rows in the elements whose lines end at it |

Three go in a notation's entry for a relationship kind: `node`, `nest` and `participation`. The
other four go in its entry for a kind.

The library's own drawing shows the model as it is written. So `lib build` reports such a key
as an error on the kind or the relationship kind itself:

```text
team-model: error: kinds.attribute.attached: `attached` is a notation's drawing: set it under notations.<name>.kinds.attribute
```

## Chen's ovals and diamonds

Part of the `er` library's `chen`:

```json
"chen": {
  "kinds": {
    "attribute": { "base": "ellipse", "attached": true },
    "relationship": { "base": "rhombus" }
  },
  "relationships": {
    "relates": { "node": "relationship" },
    "participates": { "participation": true }
  }
}
```

```diadraw example
import "er"

model {
  student = er:entity "Student" {
    id = er:attribute "id" key true
  }
  course = er:entity "Course"
  enrolment = er:relationship "enrols"
  student -[er:participates]-> enrolment
    target multiplicity "1..*"
  course -[er:participates]-> enrolment
    target multiplicity "0..*"
  student -[er:relates]-> course "tutors"
    source multiplicity "1"
    target multiplicity "0..*"
}

view chen {
  include *
  notation er:chen
}
```

### An element joined to its parent

With `attached`, an element of the kind is drawn outside its parent and joined to it by a plain
line. A child of that element whose kind is attached too is drawn beside it, joined to it. An
element with no parent is drawn as usual.

### A line drawn as a node

`node` names a kind of the library. The line is drawn as an element of that kind between its
ends, as the notation draws the kind, with a line from it to each end:

| What the line has                        | Where the view draws it                                 |
| ---------------------------------------- | ------------------------------------------------------- |
| Its label and its classifiers            | On the node: the label is its name, in the label's font |
| Its facts                                | On the node and on both lines                           |
| An end's multiplicity and role           | On the line to that end                                 |
| A line that starts from it or ends on it | At the node                                             |
| An element `on` it                       | On the line to its source                               |
| A style block that names it              | On both lines                                           |

So an identifying line's diamond is double, as Chen's `relationship` draws `identifying`. The
node goes in the parent that its ends share, when they share one. A line with another line at
one end stays a line.

`lib build` reports a `node` that names no kind of the library, as an error that lists the kinds.
The node's look goes in the notation's entry for that kind.

### Participation

With `participation`, a line shows how often its element takes part, at the end that the
relationship kind's [`participationEnd`](relationships.md#what-a-notation-reads) names:

| The multiplicity at that end | Is drawn as                         |
| ---------------------------- | ----------------------------------- |
| `1..*`                       | A double line                       |
| `0..*`, `*` or none          | A plain line                        |
| Any other, such as `0..1`    | A `(min,max)` pair, such as `(0,1)` |

## Barker's subtypes

```json
"barker": {
  "kinds": { "category": { "hidden": true } },
  "relationships": { "subtype": { "nest": true } }
}
```

```diadraw example
import "er"

model {
  vehicle = er:entity "Vehicle"
  car = er:entity "Car"
  truck = er:entity "Truck"
  byType = er:category "type"
  car -[er:subtype]-> vehicle in byType
  truck -[er:subtype]-> vehicle in byType
}

view barker {
  include *
  notation er:barker
}
```

### A source drawn inside its target

With `nest`, a line's source is drawn inside its target, and the line is not drawn. The line
stays a line in these cases:

| The line                                | That is                                                                                                                        |
| --------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------ |
| Shows something of its own              | A label, a classifier, a tag, a style, an end clause, a style block that names it, an element `on` it, or a line to or from it |
| Has no one box to go into               | Its ends have different parents, its target has children or is inside its source, or its source has two such lines             |
| Is in a cycle                           | Such lines lead from its source back to it                                                                                     |
| Has a line at one end                   | It starts from a line or ends on one                                                                                           |
| Is in a hidden set that something needs | The set has an element `on` it or in it, or a line to or from it, or another of its lines stays drawn                          |

In `er:barker` a supertype with attributes has children: it keeps its table, and its subtypes
keep their lines.

A set is an element that lines are `in`, such as a category set
([Category sets and exclusive arcs](../dsl/category-sets-and-exclusive-arcs.md)). A hidden set
one of whose lines stays drawn is drawn with all its lines, so none of its subtypes is shown
outside it.

A set that the notation does not hide stays drawn, and its lines nest one by one.

### A kind that is not drawn

With `hidden`, an element of the kind is not drawn, and its children go to its parent.

It is drawn as usual when something that the view draws needs it: a line or a connector that
ends on it or is in it, or an element that is in it or `on` it. So nothing that the view shows is
lost.

## The key area of IDEF1X

```json
"idef1x": {
  "kinds": { "entity": { "keyArea": "key" } }
}
```

```diadraw example
import "er"

model {
  purchase = er:entity "Order" {
    placed = er:attribute "placed"
    number = er:attribute "number" key true
    total = er:attribute "total"
  }
}

view idef1x {
  include *
  notation er:idef1x
}
```

`keyArea` names a fact. In a table of the kind, the rows that state the fact come first, in
their order, above a line across the table. `lib build` warns in two cases:

| The entry                                           | The warning                                            |
| --------------------------------------------------- | ------------------------------------------------------ |
| Is for a kind that is not on the base shape `table` | `Only a kind on the base shape table draws a key area` |
| Names a fact that no kind of the library declares   | `No kind of this library declares the fact "primary"`  |

## Interfaces as lists

Part of the `uml` library's manifest:

```json
"relationships": {
  "provides": { "row": "provided" },
  "requires": { "row": "required" }
},
"notations": {
  "interfacelists": { "kinds": { "interface": { "listed": true } } }
}
```

```diadraw example
import "uml"

model {
  shop = uml:component "Shop"
  billing = uml:component "Billing"
  ipayment = uml:interface "IPayment"
  billing -[uml:provides]-> ipayment
  shop -[uml:requires]-> ipayment
}

view lists {
  include *
  notation uml:interfacelists
}
```

With `listed`, an element of the kind is drawn as a row with its name, in each element that a
line comes to it from. The element and those lines are not drawn.

Each line's kind names the compartment, with
[`row`](relationships.md#a-line-that-is-also-a-row). Rows written in the text come first, then
the lines' rows in the lines' order, and each name is listed once.

### A listed element that stays drawn

The element stays drawn, with all its lines, when a row would not say all of it:

| What          | Keeps the element drawn when                                                                                                                                                                               |
| ------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| The element   | It has no name, or it has a compartment, a classifier, a tag, a style or a shape of its own, or is `on` something                                                                                          |
| What names it | A style block, a note, a box or an arrow of the view names it, or something is in it or `on` it                                                                                                            |
| Where it is   | Its parent, an element that it is `in`, or its `group` block would hold none of its rows                                                                                                                   |
| Its lines     | No line ends at it, a line starts from it, or a connector touches it                                                                                                                                       |
| A line to it  | Its kind has no `row`, or it starts from a line, goes both ways, is in a set, stands for lines that the view leaves out, or shows something of its own, [as for `nest`](#a-source-drawn-inside-its-target) |
| A source      | Its kind has no such compartment or is `hidden`, or it has no room for rows, as a row of a table has none                                                                                                  |

A description, facts and properties do not keep it drawn, and neither does a style block for
its kind, whose look is then not shown. A view of a scenario lists nothing: its lifelines are
drawn as usual.

A layout hint that names a listed element has nothing to place and stays in the text.
`diadraw render` warns that the layout could not honour it.

`lib build` warns in two cases:

| In a notation that lists a kind                              | The warning                                                          |
| ------------------------------------------------------------ | -------------------------------------------------------------------- |
| No relationship kind of the library has a `row`              | `A kind is listed, but no relationship kind has a row to list it in` |
| A relationship kind with a `row` also takes `node` or `nest` | `A line is drawn one way: as a row, or by node`, or `by nest`        |

## A fact that a line gives its target

A relationship kind's [`targetFacts`](relationships.md#what-a-notation-reads) give a line's
target a fact. In the `er` library the target of an identifying line is `weak`. A notation draws
the fact with a look for it in a kind's `factStyles`, as `er:chen` draws a weak entity's box
double:

```json
"entity": { "base": "rect", "factStyles": { "weak": { "double": "1" } } }
```

A line gives the fact in a notation that has such a look, and in one that sets `attached`,
`hidden`, `listed`, `keyArea`, `node` or `nest`. The library's own drawing never gives it, and
neither does a notation that sets `participation` alone.

## The draw.io export

draw.io's cells are the model's elements and lines, with their facts. So the export writes a
view in the library's own drawing, as if it had no `notation`, in two cases:

- The notation sets `attached`, `hidden`, `listed`, `keyArea`, `node` or `nest`.
- The notation has a look for a fact that a line gives its target.

The export says so in a note:

```text
chen.draw: note: view "chen" is exported as its library draws it without `notation er:chen`: the file's shapes are the model's elements, lines and facts, which that notation draws otherwise
```

The BPMN export does the same, with the same note. A view whose notation changes only looks, or
sets `participation`, is exported in that notation.
