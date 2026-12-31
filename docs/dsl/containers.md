# Containers and nesting

A **container** is not a kind of element: it is any element with other elements declared inside
it. Write a body in braces after an element and the elements in it are its **children**; the
element is their **parent**.

```
model {
  shop = system "Shop" {
    web = container "Web app"
    api = container "API" {
      orders = component "Orders"
    }
  }
  pay = queue "Payments" {        // a queue can hold elements too
    retry = process "Retry"
  }
  alice = person "Alice" {
    phone = component "Phone"     // error: "alice" (person) can't contain other elements
  }
  shop.api.orders -> pay "publishes"
}
```

## What can be a container

An element can be a container when its kind can contain others, whatever its shape: `shop`,
`shop.api` and `pay` above are containers.

| The kind                                                                                                                                                                                                             | Can it hold elements?                                        |
| -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------ |
| `person`, `decision`, `start`, `end` or `port`                                                                                                                                                                       | No                                                           |
| A library kind whose manifest says `canContain: false`: a UML actor or action, a BPMN task or event, most flowchart symbols ([the full list](../libraries/kind-contents.md#in-the-libraries-that-come-with-diadraw)) | No                                                           |
| A kind built on one of these                                                                                                                                                                                         | No, unless its library says it can. A kind of port never can |
| Any other kind                                                                                                                                                                                                       | Yes                                                          |

An element other than a port declared inside one that can't is an error and is left out. A line
or a scenario written there is not an element and stays. See
[What can contain other elements](what-can-contain-other-elements.md).

### Not the C4 kind `container`

The C4 kind `container` (`web = container "Web app"`) is something else: a rounded box labelled
`[Container]`, which has nothing to do with holding elements. A `container` with no children is
an ordinary box, and a `system` with children is a container.

### Parents and ids

Nesting goes as deep as needed, and an element has exactly one parent, or none at the top level
of the `model` block. Its id is the dotted path of names from the top: `shop.api.orders`.

Inside `shop`, `api` names `shop.api` and `api.orders` names `shop.api.orders`. See
[References](references-and-diagnostics.md#naming-an-element) for how a name resolves.

A child is declared in its parent's body. To make an element a child of another, move its
declaration into that body and rename what refers to it to its new id, as
[the canvas](#on-the-canvas) does for you.

### Kinds that limit what goes inside

A library kind can limit what goes inside it
([`owns`](../libraries/kind-contents.md#what-a-kind-owns)). A `bpmn:lane` holds only lanes, and a
flow node declared in one is an error that shows the `in` to write.

## How a container is drawn

Where a view draws its children, an element draws as a boundary around them, whatever shape it
has without children. Its name and its type or classifier go in the top left corner:
`Shop [Software System]`.

Some shapes and kinds keep their own drawing round their children:

- a `frame`, a `lifeline` or a `looplimit`;
- an `octagon` or a `folder` that a kind gives it (`cmmn:stage`);
- a UML kind;
- an element with compartment lines, which it shows above its children
  ([Compartments](compartments-and-ends.md));
- an element with a look of its own under the `drawio` theme;
- a `table` whose children are all `row`s, which draws them as rows under its name. A row's own
  children are rows set in under it.

A category set or an exclusive arc holds lines, not elements. The er library's `er:category` and
`er:arc` can't contain others. A document's own kind drawn as one, with elements inside it, is
drawn as their container with a warning
([Category sets and exclusive arcs](category-sets-and-exclusive-arcs.md)).

[Boundaries](boundaries.md) has the full rule.

### Look and size

A style block for a container restyles its boundary (`fill`, `stroke`, `strokeWidth`, `dashed`,
`rounded`, `fontColor`); see [Styles and themes](styles-and-themes.md#a-containers-frame).

Its size comes from its children: the layout wraps the boundary round them. A view's `size` is
the least it takes. Pinned in a `fixed` view, it takes the size it is given exactly
([Resizing](../guide/resize-and-rotate.md)).

## In a view

| The view                                | Draws                                                                                                                      |
| --------------------------------------- | -------------------------------------------------------------------------------------------------------------------------- |
| Has no scope                            | Every element in its parent's boundary                                                                                     |
| Is a `view … of shop`                   | `shop`'s children, each as a box, and not `shop` itself. What is inside them is drawn as lines to them                     |
| Is a `view … of shop` with `include **` | Those children, `shop` as an outline round them, and the outside elements with a line to or from it or something inside it |

See [Views and selectors](views-and-scenarios.md#views-and-selectors).

### A child the view leaves out

When a view leaves out a child, a line to it is drawn to its nearest ancestor the view draws:
`shop.api.orders -> pay` above is drawn from `shop` in a view that draws `shop` but not what it
holds. That is how a view zooms out.

### Excluding a container

| Written                              | Leaves out                                                |
| ------------------------------------ | --------------------------------------------------------- |
| `exclude shop`                       | `shop` and everything inside it                           |
| `exclude shop` in a `view … of shop` | Only its outline                                          |
| `exclude` and a group's name         | The group. Its members (`in`) are not inside it, and stay |

See [What `exclude` removes](views-and-scenarios.md#what-exclude-removes).

### Layout

The automatic layouts lay out each container's inside first, then place the container as one box
among its neighbours. In a `layered` view, `layout of shop direction right` gives one container's
children a flow of their own. See [Layouts](../guide/layouts.md#containers).

### Closed kinds

A closed kind's children are its definition: the flowchart library's predefined process is one.
A view of everything draws the element closed, and a `view … of` it draws them. A view that names
one of them shows it.

## Parent and child, and membership

An element relates to the elements around it in three ways. Only the first makes a container.

|                              | Parent and child                                    | Member of a group (`in`)                                                                      | In a `group "…" { … }` block             |
| ---------------------------- | --------------------------------------------------- | --------------------------------------------------------------------------------------------- | ---------------------------------------- |
| Written as                   | the child declared in the parent's body             | `in` and the group's name on the member's line                                                | the declaration written inside the block |
| How many                     | one parent at most                                  | as many groups as needed                                                                      | the innermost block (blocks nest)        |
| The other side is            | an element whose kind can contain others            | for an element, one whose kind can contain others; for a line, any element but a port         | a box with a label, not an element       |
| The id                       | the parent's path and the child's name (`shop.web`) | unchanged (`bill` stays `bill`)                                                               | unchanged                                |
| A line                       | is never a child                                    | can be a member (`bill -> pack in cancellable`)                                               | is never in one                          |
| In a view that leaves it out | its lines are drawn to its parent                   | its lines are drawn to its parent, not to the group                                           | the same                                 |
| Drawn as                     | a boundary round the children                       | by the group's shape: a lane, a box round its members, or a set's or arc's marks on its lines | a box round what is in it                |

### Parent and child is ownership

The child is part of its parent:

- its id starts with the parent's;
- a view of the parent draws it;
- moving the parent's declaration takes it along;
- deleting the parent deletes it.

This is the model's hierarchy: a system and its containers, a pool and its tasks.

### Membership cuts across the hierarchy

An element stays where it is declared and names the groups it belongs to:
`bill = process "Bill" in finance europe` is in two swimlanes and still the child of whatever it
is declared in.

An element's group is one whose kind can contain others, and a line's any element but a port.

A group is an ordinary element, so it has lines, and children when its kind allows. But it cannot
be its member, nor contain it or be contained by it.

Removing the group takes it off its members, and renaming it rewrites their `in`. See
[Belonging to groups](belonging-to-groups.md).

### A `group "…" { … }` block

The block gathers the declarations written in it under a label, as a box round them. It is not an
element: it has no id, no line can end on it, and two blocks with the same label are two boxes.
The elements in it keep the parent they would have without it.

On the canvas, **Group selection** and **Ungroup** write and remove one, and dragging a shape onto
the frame or off it moves its declaration into the block or out of it: see
[Grouping shapes](../guide/grouping.md).

### A port

A port is a child of the element it sits on, but it is not contained in it. It sits on the
owner's edge, and the owner stays a box rather than a container.

So any element but a port can have ports, even one that can't contain others: a person, or a UML
action with its pins (`uml:inputpin`, `uml:outputpin`), which are ports, as `uml:entrypoint` and
`uml:exitpoint` are. See [Ports](ports-and-groups.md).

## On the canvas

Both apps write the same text.

### Moving an element into another

| To                      | Do this                                                     | While you drag                                  |
| ----------------------- | ----------------------------------------------------------- | ----------------------------------------------- |
| Move a box into another | Drag it over the box it should go into and let go           | That box is outlined and yours says `into Shop` |
| Move a box out          | Drag it off the container it is drawn in, onto empty canvas | Yours says `out of Shop`                        |

The box's declaration moves into the new body and every reference follows its new id.
[Moving a box into a container](../guide/moving.md#moving-a-box-into-a-container) says where it
is placed, what happens to its `pin`, `align` and `order` lines, and what takes nothing in.

The canvas refuses to give a container a kind that can't contain others.

### Adding a child

Select the element and choose **Diagram ▸ Open inside**. It shows the `view … of` the element,
and writes one the first time, so what **Add shape** makes there is created inside it.

It is greyed out for an element that can't contain others, unless a view of it exists already.
