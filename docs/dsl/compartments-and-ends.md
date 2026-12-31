# Compartments

An element's compartments list lines of text in its box, as a class lists its attributes and its
methods. A line is written after the declaration: the compartment's name, then the text.

```
import "uml"

model {
  order = uml:class "Order" classifier "entity"
    attribute "id: UUID"
    attribute "total: Money"
    method "place()"
    method "cancel()"
  first = uml:object "first: Order"
    slot "id = 42"
  paid = uml:state "Paid"
    behavior "entry / notify()"
}
```

The lines in an element's compartments, what a line says about its ends and what an element is
attached to are clauses of the language, so the editor checks them, completes them and renames
what they name:

| Clause                 | What it says                                                                                                  |
| ---------------------- | ------------------------------------------------------------------------------------------------------------- |
| `<compartment> "…"`    | on an element: one line of the compartment that word names; repeats                                           |
| `source …`, `target …` | on a line: [that end](relationship-ends.md), a role and the end's facts                                       |
| `on <element>`         | on an element: [the element or line it is attached to](attached-elements.md), such as a boundary event's task |
| `in <group> …`         | on either: [the groups it belongs to](belonging-to-groups.md) without being drawn inside them                 |

## The compartments a kind has

A kind declares the compartments its elements draw, in order, and the word that adds a line to
each is the compartment's name. The `uml` library's kinds declare these:

| Kind              | Compartments, in drawing order                                                                    |
| ----------------- | ------------------------------------------------------------------------------------------------- |
| `uml:class`       | `parameter` (template parameters, in a dashed box in the top right corner), `attribute`, `method` |
| `uml:object`      | `slot`                                                                                            |
| `uml:interface`   | `attribute`, `method`                                                                             |
| `uml:datatype`    | `attribute`, `method`                                                                             |
| `uml:enumeration` | `literal`, `attribute`, `method`                                                                  |
| `uml:signal`      | `attribute`                                                                                       |
| `uml:stereotype`  | `attribute`                                                                                       |
| `uml:state`       | `behavior` (entry, do, exit and internal transitions)                                             |
| `uml:usecase`     | `extension`, headed "extension points"                                                            |
| `uml:component`   | `provided`, headed "provided interfaces", and `required`, headed "required interfaces"            |

### A component's interfaces

A component lists the interfaces it provides and requires by name:

```
import "uml"

model {
  shop = uml:component "Shop"
    provided "IOrders"
    provided "ICart"
    required "IPayment"
}
```

The names are text, the short way to sketch a component. To show who is connected to whom, write
the interfaces as elements and join them with
[`uml:provides` and `uml:requires` lines](provided-and-required-interfaces.md). They are drawn as
balls and sockets, or as these lists in a view with
[`notation uml:interfacelists`](provided-and-required-interfaces.md#interfaces-as-lists).

A name in a list is the interface of that name, so a component with both the name and the line
[shows it once](provided-and-required-interfaces.md#a-name-that-is-written-too).

### Compartments of your own kinds

A document's kind declares its own with `compartment name`, after those of the kind it is built
on (see [your own kinds](your-own-kinds.md)):

```
kind requirement = process {
  compartment risk
  compartment verify
}

model {
  login = requirement "Log in" risk "high" verify "by test"
}
```

A library's kind declares them with `compartments` in its manifest (see
[A kind's name, label and compartments](../libraries/kind-text.md#compartments)).

### A compartment's title and options

A kind can say how each of its compartments is drawn, with a title and a block of options:

```
kind requirement = process {
  compartment risk "risks"
  compartment verify "verified by"
}

kind record = process {
  compartment field { keepEmpty true }
}

kind template = process {
  compartment input { placement corner }
  compartment step
}
```

| Written                   | What it draws                                                                                                                                           |
| ------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `"risks"`, after the name | A heading over the lines, small, in italics and centred, as written                                                                                     |
| `{ keepEmpty true }`      | The compartment even when the element has no line in it, so the element is always a box, except [with children in the view](#with-children-in-the-view) |
| `{ placement corner }`    | The lines in a dashed box in the top right corner, as a class's template parameters                                                                     |

A kind can name a compartment of the kind it is built on, to change it. The compartment keeps its
place, and what the kind doesn't say stays as it was. `""` takes a title away, and
`keepEmpty false` hides the compartment when it is empty:

```
import "uml"

kind entity = uml:class {
  compartment attribute "columns" { keepEmpty false }
  compartment method "triggers"
}
```

One compartment of a kind at most goes in the corner, counting those of the kinds it is built on.
A compartment that is in the corner in the base stays there.

These get a warning or an error where the kind is declared:

| Written                                                         | What happens                                |
| --------------------------------------------------------------- | ------------------------------------------- |
| A second compartment in the corner                              | An error                                    |
| A title or `keepEmpty true` in the corner, written or inherited | A warning: the corner shows the lines alone |
| `title "risks"`                                                 | An error that shows where the title goes    |
| `keepEmpty` or `placement` outside the block                    | An error that shows the block               |
| A compartment written twice in one kind                         | A warning, and the last one wins            |
| A compartment of the base named again without an option         | A warning                                   |

## Writing the lines

- A compartment's lines are free text, which DiaDraw draws and does not read.
- A line is not something another relationship can point at: a part or a nested state that other
  things connect to is a child element.
- Clauses may go on lines of their own indented under the declaration's head, as in the first
  example.
- Each compartment's lines keep the order they are written in, and the kind's order is the
  drawing's.

## How the element is drawn

An element is drawn as a box of compartments when it has a line in one, or when its kind draws
one even empty:

| Kind                                                        | Always shows              |
| ----------------------------------------------------------- | ------------------------- |
| `uml:class`, `uml:datatype`, `uml:signal`, `uml:stereotype` | its attribute compartment |
| `uml:enumeration`                                           | its literals              |
| `uml:object`                                                | its slots                 |

- A document's kind draws one even empty with
  [`keepEmpty true`](#a-compartments-title-and-options).
- A view's [notation](provided-and-required-interfaces.md#interfaces-as-lists) can add lines too.
- A `uml:state` keeps its rounded corners.
- A `uml:interface` with operations is a box, and without them a lollipop.

### With children in the view

With children in the view too, an element that has a line in a compartment is a frame in its own
look: its name, its compartments, then its children under them. A class shows its members above
its nested classes, and a state its behaviour above its substates.

- The frame is as wide as its longest line and takes `bodyFill` behind its children.
- As on a box of compartments, its classifiers are over its name (`«Go»`).
- It shows no type (`[Container]`) and no icon of its kind's, except a `uml:component`'s.
- A child pinned over the compartments covers them. Its `pin` counts from the frame's corner.
- A UML kind with a container drawing of its own (a package, a node, a state) keeps it, with its
  other compartments under its name.
- A compartment in the corner stays there, above the name. A package's is in the corner of its body,
  under the tab.
- A shape without a square corner, as a `uml:collaboration`'s ellipse, has that compartment under
  the name.

An element with children and no lines of its own is drawn as a boundary, without its empty
compartments.

Once it has children, an element does not show its compartments when it is drawn:

- as a `frame`, a `swimlane`, a `lifeline`, a `looplimit` or a `table`;
- as an `octagon` or a `folder` that a kind other than a UML one gives it;
- with a look of its own under the `drawio` theme.

## Errors

| Written                                          | What happens                                                                                                                                              |
| ------------------------------------------------ | --------------------------------------------------------------------------------------------------------------------------------------------------------- |
| A word the element's kind has no compartment for | An error that says which compartments the kind has, or which clause was meant (`tech "Go"` on a container: did you mean classifier?). The line is dropped |
| A compartment's line on a kind nobody knows      | The lines are kept, after the unknown kind's warning                                                                                                      |
| A compartment's word on a line between elements  | An error: a line has no compartments                                                                                                                      |
| `compartment` with a name from the table below   | An error                                                                                                                                                  |

A compartment's title and options have
[warnings and errors of their own](#a-compartments-title-and-options).

The core knows the built-in kinds, the kinds a document declares and the built-in libraries'
kinds. A library on disk is checked by the apps and `diadraw check`, which report its kinds' lines
as errors too.

### Names a compartment cannot have

Each of these words reads as itself on a line of its own, so none can name a compartment:

| Kind of word                   | Words                                                                                                                                                                   |
| ------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Another clause                 | `classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `in`, `source`, `target`                                                            |
| An end's fact                  | `navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`                                                                                                         |
| A word that starts a statement | `group`, `use`, `import`, `model`, `view`, `theme`, `kind`                                                                                                              |
| The kind block's own word      | `compartment`                                                                                                                                                           |
| An element style key           | `fill`, …, the keys [Style keys for elements](element-style-keys.md) lists, and `abstract`, `interface`, `aspect`, `horizontal`, `whiteSpace`, `iconBackground`, `side` |

## What the importers and exporters write

| Importer or exporter | What it writes                                                                                                                                       |
| -------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------- |
| PlantUML import      | Class members as `attribute` and `method` lines, an object's as `slot`, an enumeration's values as `literal`                                         |
| PlantUML import      | Multiplicities as [ends](relationship-ends.md), and stereotypes as classifiers                                                                       |
| draw.io import       | A class box's rows the same way. A class box is draw.io's stacked list with a UML member, a divider or a «keyword» header                            |
| draw.io export       | The lines back as rows                                                                                                                               |
| draw.io export       | A component's `provided` and `required` names as a class box headed «component», each list under a row with its heading. They are read back from one |

Members of a kind without compartments for them are dropped with a note. That is
`class Dev <<device>> { … }`, or a kind whose only compartments have a heading, as a use case's.

The draw.io export has limits:

- A component that holds other elements is exported without its lists of interfaces, with a
  note.
- A component imported from another draw.io shape becomes a class box too once it lists
  interfaces. Of its `drawio.style` the export then keeps only the colours.
- draw.io's class box has two sections, so the export leaves out a kind's other compartments: a
  class's `parameter`, an enumeration's `attribute`, a state's `behavior`.
