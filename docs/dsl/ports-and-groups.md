# Ports

A port is a point on an element's edge where lines end. It is a child of the built-in kind `port`,
declared in the body of the element it sits on:

```
model {
  api = component "API" {
    http = port
    admin = port "Admin"
  }
  client = container
  client -> api.http "calls"
}
style api.http { side north }
```

Two chapters go on from here.
[Provided and required interfaces](provided-and-required-interfaces.md) has UML's balls and
sockets, and [Belonging to groups](belonging-to-groups.md) has `in`, for lanes and other groups.

## A port is an element

- `api.http` names the port as it names any child: as a line's end, in a selector, a style block
  or a hint.
- Being an element, a port has the clauses an element has: a `classifier` for its type, tags, a
  description.
- A port outside an element, or with children of its own, is an error.
- Its owner stays a box: ports do not make it a [container](containers.md).

## How it is drawn

A port is drawn as a small square across its owner's edge, with its name outside, beside it.

| Written                             | What is drawn                                                         |
| ----------------------------------- | --------------------------------------------------------------------- |
| `style api.http { labelAt inside }` | The name inside its owner, next to the port. `outside` is the default |
| A port labelled `""`                | No text beside it, as UML allows an unnamed port                      |

With the name inside, an owner whose size is not written grows to make room for it, measured in
the theme's default type size.

## In a view

| The view                                                      | What it draws                                                                                 |
| ------------------------------------------------------------- | --------------------------------------------------------------------------------------------- |
| Draws the owner                                               | Its ports too, unless it excludes them: `exclude api.http`, or `exclude port` for all of them |
| Names a port: `include api.http`, `include port`              | The port's owner with it                                                                      |
| Excludes the owner, or draws it only as a neighbour's outline | Not the port. A line to it goes to an element the view does draw, as for any child            |

In a sequence a port is a lifeline only when a step names it. Named in the view alone, it stands
for its owner's.

## Where a port sits

Where it sits is presentation, so it is a style key. `side` (`north`, `south`, `east` or `west`)
puts the port on that side, and lines to it leave and enter there. Another word is a warning.

Without `side` a port sits on the side where its first line meets its owner, or on the west side
when it has no line.

- Ports on one side keep the order they are declared in: the first is leftmost on the top and
  bottom sides, and topmost on the left and right ones.
- Ports on one side are kept apart.
- `order` lists boxes, not ports.
- A port with more lines than it holds 2 px apart grows along its side, unless its size is
  written: `size`, or `pin … at … size` ([Routes](routes.md#a-bundle-too-wide-for-the-side)).

### Ports and the layout

The flow is the `direction` of the view, or of the container the port's owner is laid out in.

| A line                                                                                      | What the layered layout does                                                      |
| ------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| Leaves its port on the side the flow leaves by, or enters it on the side the flow enters by | Puts the elements such lines lead to in the same order as the ports, where it can |
| Is at a port on another side                                                                | Routes the line afterwards. The line does not order the elements it leads to      |

In a fixed view the ports keep their order even where two lines then cross, and a `pin` on a port
is how to change it.

### Pinning a port

`pin api.http at X, Y` moves the port, and a drag on the canvas writes one. The point counts from
the top-left corner of `api`.

- With a `side`, the port moves along that side to the point nearest there.
- Without one, it moves to the nearest point of its owner's edge.
- The other ports keep their order around it.

## Kinds of port

A kind built on `port` makes ports too: `kind socket = port { … }`, whose look may say
`labelAt inside` for all its ports, or a library's kind built on it. The `uml` library's pins
(`uml:inputpin`, `uml:outputpin`) and `uml:entrypoint` and `uml:exitpoint` are such kinds, so an
action with pins stays the box it is:

```
import "uml"

model {
  ship = uml:action "Ship order" {
    order = uml:inputpin "order"
    parcel = uml:outputpin "parcel"
  }
}
```

Each keeps the symbol its kind gives it (a pin's box, an entry point's circle), with its name
where a port's goes.

### Another shape, and the size

A port the document gives another `shape`, in a style block or in a kind built on `port`, is drawn
as that shape at the port's size, or its kind's, with its name where a port's goes too.

- The shape changes how the port looks, not how large it is. A view's `size api.http 20, 20` is
  how to make it larger.
- A library's kind built on `port` without a size holds its name, as
  [How a kind is drawn](../libraries/kind-looks.md#size) says.

The keys that place a shape's label (`labelPosition`, `verticalAlign`, `spacingLeft`, …) move no
port's name. In a look that names a port or a kind of port they are a warning.

## The removed clause

The `port http north` clause that a child port replaces is an error. It shows the child to write,
`http = port`, and the style block for its side.

## What the importers write

| In the file                                                                     | What the importer writes                                                                  |
| ------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------- |
| PlantUML: `port`, `portin` and `portout` inside a component                     | The component's ports                                                                     |
| draw.io: a pin or an entry or exit point on a shape's edge                      | A port of that shape                                                                      |
| draw.io: a pin or an entry or exit point on no shape's edge, or holding a shape | A plain shape, with a note in the import report                                           |
| draw.io: a small empty square (at most 20 × 20) on a shape's edge               | That shape's port, on a UML page that has a component and is not a state or activity page |
| draw.io: a square with a name in it, on such a page                             | A port only on the edge of a component or a box headed «component»                        |
| draw.io: any other square                                                       | A plain shape, without a note                                                             |
