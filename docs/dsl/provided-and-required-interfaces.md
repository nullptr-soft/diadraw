# Provided and required interfaces

UML draws an interface that an element or a port provides as a ball (a lollipop) on a line from
it, and one that it requires as a socket (a half circle). Where one element gets the interface
from another, it draws a ball in a socket. DiaDraw draws them from the lines to a `uml:interface`:

```
import "uml"

model {
  shop = component "Shop" {
    pay = port
  }
  billing = component "Billing" {
    api = port
  }
  ipayment = uml:interface "IPayment"
  billing.api -[uml:provides]-> ipayment   // a ball on Billing's port
  shop.pay -[uml:requires]-> ipayment      // a socket on Shop's port, round that ball
}
```

To only list their names in the component's box, write
[`provided` and `required`](compartments-and-ends.md#a-components-interfaces). To draw the
lines themselves as such lists, pick a [notation](#interfaces-as-lists) for the view.

## What is drawn

| Lines that end at the interface | It is drawn as     |
| ------------------------------- | ------------------ |
| Only `uml:provides` lines       | A ball             |
| Only `uml:requires` lines       | A socket           |
| Both                            | A ball in a socket |

The interface is one symbol in a view, so its providers and its requirers meet at it, as UML's
channeled ball-and-socket draws them. Both lines are plain, and a requiring line ends on the
socket.

- A socket opens away from the line that requires the interface.
- Lines that end from one side share one socket. Lines from another side get a socket of their
  own there.
- The name stays plain, under the symbol, or above it or beside it when a line ends from below.
- The automatic layouts lay a requiring line out from the interface. A ball in a socket then comes
  between the element that provides it and the one that requires it.

### A name that is written too

A component can also [list the name](compartments-and-ends.md#a-components-interfaces) of an
interface that a line joins it to. It is the same interface, so it is drawn once:

```
import "uml"

model {
  shop = uml:component "Shop"
    provided "IOrders"    // drawn as the ball below
    provided "IAdmin"     // a row in Shop's box
  orders = uml:interface "IOrders"
  shop -[uml:provides]-> orders
}
```

| In a view that draws                     | The name is               |
| ---------------------------------------- | ------------------------- |
| The interface and the line               | The interface, and no row |
| The line as a row (`uml:interfacelists`) | One row                   |
| Neither, as it leaves the interface out  | A row                     |

- A line from a port of the component counts as the component's. A line from another component
  inside it does not.
- `provided` goes with `uml:provides` lines only, and `required` with `uml:requires` lines.

#### Names without a line

| The name in the list                                        | What happens                                             |
| ----------------------------------------------------------- | -------------------------------------------------------- |
| No interface has it                                         | It is only text                                          |
| An interface has it, and no line of that sort joins the two | A warning, which shows the line to write                 |
| Several interfaces have it                                  | No warning, once a line of that sort goes to one of them |

A list in an [imported file](models-in-several-files.md) is checked against the interfaces that the
file has or imports.

#### Renaming the interface

A list follows the lines of its own sort: `provided` those of `uml:provides`, `required` those of
`uml:requires`.

| Where you rename it | The lists that name it                                                                                      |
| ------------------- | ----------------------------------------------------------------------------------------------------------- |
| In the app          | Those of the components that such a line joins to it change too. One undo takes back the name and the lists |
| In the text         | Change them yourself: no warning finds a name that no interface has any more                                |

A list in an imported file stays as it is when an interface of the importing file gets another name.
Change it in its file.

### An interface drawn as a box

An interface with attributes or operations is a box of them instead. One given another `shape` is
drawn as that shape. The lines to either are drawn as UML draws them to a box:

| Line             | Drawn as                                      |
| ---------------- | --------------------------------------------- |
| A providing line | A realization: dashed, with a hollow triangle |
| A requiring line | A dependency: dashed, with an open arrowhead  |

### Changing the look

These looks go over the uml library's line kinds, and under a declared kind's own keys and the
style blocks. So `kind uses = uml:requires { dashed true }`,
`style relationship uml:requires { … }` and a line's own block still change them.

### A line that ends elsewhere

A `uml:provides` or `uml:requires` line that ends at anything but an interface is a warning: it
has no ball or socket to end at. An interface is the library's kind or a kind declared on it, and
a line is not one.

### In the SVG

The ball is the interface's, and so is a socket on its own. A socket round a ball is the requiring
line's (class `dd-socket`, in the line's group), so clicking it picks the line.

## Interfaces as lists

UML also draws a component's interfaces as two lists in its box. `notation uml:interfacelists`
draws a view that way, from the same lines:

```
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
  notation uml:interfacelists   // Billing lists IPayment as provided, Shop as required
}
```

The interface and its lines are not drawn. Each component has a row with the interface's name,
under "provided interfaces" or "required interfaces". Names
[written in the component](compartments-and-ends.md#a-components-interfaces) come first, and a name is listed once.

### An interface that stays drawn

An interface keeps its ball or socket, with all its lines, when a row would leave something out:

| What                | Keeps the ball or socket when                                                                                                                                                       |
| ------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| The interface       | It has attributes, operations, a classifier, a tag or a style block of its own, or a note, a box or an arrow in the view names it                                                   |
| Where it is         | It is in a package or a group in the view that no component listing it is in                                                                                                        |
| What its lines join | Something other than a `uml:component` (or a kind built on it) provides or requires it, such as a port or a class, or another line ends at it or starts from it                     |
| A line to it        | The line has a label, a classifier, a tag, a style, an end clause or a note on it, is drawn as a connector, or is drawn for something inside the component that the view leaves out |
| The component       | It holds others and is drawn in a shape with [no room for the lists](compartments-and-ends.md#with-children-in-the-view), such as a `frame`                                         |

An interface that no line ends at is drawn as a ball, as in any view.

### Working in such a view

- A hint that names a listed interface (`pin ipayment at 200, 0`) has nothing to place. It stays
  in the text for when the notation is taken off.
- **Add provided interface** and **Add required interface** on a component add a row. The new
  interface is shown in the properties, to name it.
- The draw.io export writes the view with balls and sockets, and says so in a note.

## On the canvas

| A line drawn between an interface and                                                    | Is written                            |
| ---------------------------------------------------------------------------------------- | ------------------------------------- |
| A port, or a uml class, component, part, node, device, execution environment or artifact | `-[uml:provides]->` from that element |
| Anything else                                                                            | A plain line                          |

**Diagram ▸ Add provided interface** and **Add required interface** write an interface and its
line, and **Switch interface** switches the line between the two kinds. In VS Code these are the
commands **DiaDraw: Add Provided Interface**, **DiaDraw: Add Required Interface** and
**DiaDraw: Switch Provided / Required**.

### Dropping one interface on another

An interface drawn as a ball or a socket, dragged onto another, joins them in one change:

1. The lines that provide or require the dragged interface move to the other one. That includes
   lines of a declared kind such as `kind uses = uml:requires`.
2. A component that also lists the dragged interface's name lists the other's instead.
3. A line that repeats one already there word for word, with no name and nothing on it, goes.
4. The dragged interface goes too, unless something else still names it or it says more than its
   name.

For example, it stays when it has a description, tags, a style block, a note or hint by it, a line
of another kind, or another view that includes it by name.

- Nothing drags them apart again.
- Two that the view draws as balls (both only provided) or as sockets (both only required) do not
  join, since that connects nothing. The drop moves the interface instead.
- Several elements may still provide or require one interface, written in the text or by dragging
  a line's end.

## draw.io

### What the import reads

The draw.io importer reads draw.io's ball (`lollipop`), socket (`requiredInterface`) and ball in
a socket (`providedRequiredInterface`) as a `uml:interface`.

| A plain line between an element and | Is read as                                                                                                                                   |
| ----------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| A ball                              | `uml:provides`                                                                                                                               |
| A socket                            | `uml:requires`                                                                                                                               |
| A ball in a socket                  | `uml:provides` from the ball's side, and `uml:requires` from the socket's or straight across, as the shape's `direction` and flips turn them |

A line with arrowheads, dashed or with a «keyword» says what it is by those instead. Either way
the line runs from the element. A socket alone, drawn in half the box round the ball it is for, is
pinned as that whole box.

A line can also carry the mark itself, a socket (`halfCircle`) or a hollow ball (`oval`) at its
end:

| The line ends at                       | What the mark is read as                                                                                                |
| -------------------------------------- | ----------------------------------------------------------------------------------------------------------------------- |
| An interface                           | `uml:requires` or `uml:provides`. At a ball or socket shape the mark says only that, and is not kept as the line's look |
| Anything else, such as a plain ellipse | Nothing: the mark stays the line's look                                                                                 |

On a UML page with a component, a small circle (at most 20 × 20) can be an interface drawn by
hand, as draw.io's component templates draw it. It is one when a line with such a mark ends at it,
or when it is painted and a plain solid line ends at it.

Such a circle is a `uml:interface` too, and a plain line to it is `uml:provides`.

### What the export writes

| An interface drawn as | Goes back as                |
| --------------------- | --------------------------- |
| A ball                | `lollipop`, with no stick   |
| A socket              | `requiredInterface`         |
| A ball in a socket    | `providedRequiredInterface` |

A socket and a ball in a socket are turned to the side most of their lines say, since draw.io's
sockets open one way only.

The interface's lines are plain, except a line that the shape alone would not read back as its
kind: one with a «keyword», or one to a ball in a socket from a side that reads as the other kind.
Such a line ends in draw.io's socket (`halfCircle`) or hollow ball (`oval`), which says it.

An interface read from a circle drawn by hand, with its draw.io properties kept, goes back as that
circle, and its lines with the ends that draw the ball and the socket there.

## Mermaid and PlantUML

| In a Mermaid or PlantUML file                                         | What it becomes                      |
| --------------------------------------------------------------------- | ------------------------------------ |
| A class's lollipop: `Pay ()-- Shop` or `Shop --() Pay`                | An interface that the class provides |
| PlantUML's half circle on a class: `Pay ))-- Shop` or `Shop --(( Pay` | An interface that the class requires |

PlantUML draws each lollipop as a symbol of its own. Here one name is one interface, and a class
declared `interface` that a lollipop names is that interface.

In a PlantUML component diagram, an interface is `() Pay`, or `interface Pay`, which it draws the
same. A line between an element and an interface reads like this:

| The line                                             | What it becomes                    |
| ---------------------------------------------------- | ---------------------------------- |
| Plain                                                | The element provides the interface |
| Ends in a socket at the interface, `[Shop] -( Pay`   | The element requires it            |
| A dashed use towards the interface, `[Shop] ..> Pay` | The element requires it            |

The line runs from the element, and a `[Shop]` component is a `uml:component` then. A socket on
any other line, or on one with multiplicities, is reported and left out.
