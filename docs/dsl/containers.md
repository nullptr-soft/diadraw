# Containers and nesting

A **container** is not a kind of element: it is any element with other elements declared inside
it. Write a body in braces after an element and the elements in it are its **children**; the
element is their **parent**. Many kinds can hold elements; some, such as a person or a decision,
are one thing and can't.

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

- An element can be a container when its kind can contain others, whatever its shape: `shop`,
  `shop.api` and `pay` above are containers. `person`, `decision`, `start`, `end` and `port`
  can't, nor can a library kind whose manifest says `canContain: false` (a UML actor or action, a
  BPMN task or event, most flowchart symbols; [Element kinds](../libraries.md#element-kinds) lists
  them), nor a kind built on one of these unless its library says it can (a kind of port never
  can). An element other than a port declared inside one that can't is an error and is left out;
  a line or a scenario written there is not an element and stays. See
  [What can contain other elements](ports-and-groups.md#what-can-contain-other-elements).
- Do not confuse this with the C4 kind `container` (`web = container "Web app"`), which draws a
  rounded box labelled `[Container]` and has nothing to do with holding elements: a `container`
  with no children is an ordinary box, and a `system` with children is a container.
- Nesting goes as deep as needed, and an element has exactly one parent (or none, at the top
  level of the `model` block). Its id is the dotted path of names from the top: `shop.api.orders`.
  Inside `shop`, `api` names `shop.api` and `api.orders` names `shop.api.orders`; see
  [References](references-and-diagnostics.md#references) for how a name resolves from where it is
  written.
- A child is declared in its parent's body. To make an element a child of another, move its
  declaration into that body (the canvas does this for you, see [On the canvas](#on-the-canvas))
  and rename what refers to it to its new id.
- A library kind can limit what goes inside it: a `bpmn:lane` holds only lanes, and a flow node
  declared in one is an error that shows the `in` to write
  ([`owns`](../libraries.md#element-kinds)). A kind marked closed, such as the flowchart
  library's predefined process, holds its own definition (see [In a view](#in-a-view)).

## How a container is drawn

Where a view draws its children, an element draws as a boundary around them, with its name and
its type or classifier in the top left corner (`Shop [Software System]`), whatever shape it has
without children. Some shapes and kinds keep their own drawing round their children instead: a
`frame`, a `lifeline`, a `looplimit`, an `octagon` or a `folder` that a kind gives it
(`cmmn:stage`), a UML kind, an element with a look of its own under the `drawio` theme, and a
`table` whose children are all `row`s, which draws them as rows under its name (a row's own
children are rows set in under it). A category set or an exclusive arc holds lines, not
elements: the er library's `er:category` and `er:arc` can't contain others, and a document's own
kind drawn as one, with elements inside it, is drawn as their container with a warning
([Category sets and exclusive arcs](ports-and-groups.md#category-sets-and-exclusive-arcs)).
[Semantics](semantics.md) has the full rule.

A style block for a container restyles its boundary (`fill`, `stroke`, `strokeWidth`, `dashed`,
`rounded`, `fontColor`); see [Styles and themes](styles-and-themes.md). Its size comes from its
children: the layout wraps the boundary round them, and only a `fixed` view gives it a size of
its own ([Resizing](../guide/resize-and-rotate.md)).

## In a view

- A view without a scope draws every element in its parent's boundary. `view … of shop` draws
  `shop`'s children, each as a box, and not `shop` itself: what is inside them is drawn as lines
  to them. `include **` adds `shop` as an outline round its children, and the elements outside it
  that have a line to something inside it. See
  [Views and selectors](views-and-scenarios.md#views-and-selectors).
- When a view leaves out a child, a line to it is drawn to its nearest ancestor the view draws:
  `shop.api.orders -> pay` above is drawn from `shop` in a view that draws `shop` but not what it
  holds. That is how a view zooms out.
- `exclude shop` leaves out `shop` and everything inside it, except in a `view … of shop`, where only
  its outline goes. The members of a group (`in`) are not
  inside it, so excluding the group keeps them. See
  [Views and selectors](views-and-scenarios.md#views-and-selectors).
- The automatic layouts lay out each container's inside first, then place the container as one
  box among its neighbours. In a `layered` view, `layout of shop direction right` gives one
  container's children a flow of their own. See [Layouts](../guide/layouts.md#containers).
- A closed kind's children are its definition: a view of everything draws the element closed,
  and a `view … of` it, or a view that names one of them, draws them.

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

- **Parent and child is ownership.** The child is part of its parent: its id starts with the
  parent's, a view of the parent draws it, moving the parent's declaration takes it along, and
  deleting the parent deletes it. This is the model's hierarchy, a system and its containers or a
  pool and its tasks.
- **Membership cuts across the hierarchy.** An element stays where it is declared and names the
  groups it belongs to: `bill = process "Bill" in finance europe` is in two swimlanes and still
  the child of whatever it is declared in. An element's group is one whose kind can contain
  others, and a line's any element but a port. A group is an ordinary element, so it has lines,
  and children when its kind allows, but it cannot be its member, nor contain it or be contained
  by it. Removing the group takes it off its members, and renaming it rewrites their `in`. See
  [Belonging to groups: `in`](ports-and-groups.md#belonging-to-groups-in).
- **A `group "…" { … }` block** gathers the declarations written in it under a label, as a box
  round them. It is not an element: it has no id, no line can end on it, and two blocks with the
  same label are two boxes. The elements in it keep the parent they would have without it.
- **A port** is a child of the element it sits on, but it is not contained in it: it sits on the
  owner's edge, and the owner stays a box rather than a container. So any element but a port can
  have ports, even one that can't contain others: a person, or a UML action with its pins (`uml:inputpin`,
  `uml:outputpin`), which are ports, as `uml:entrypoint` and `uml:exitpoint` are. See
  [Ports](ports-and-groups.md#ports).

## On the canvas

The web app and the desktop app write the same text:

- **Move an element into another:** drag its box over the box it should go into and let go. While
  you drag, that box is outlined and yours says `into Shop`. Drag a box off the container it is
  drawn in, onto empty canvas, and it moves out (`out of Shop`). Its declaration moves into the new
  body and every reference follows its new id. The layout places it there, and the `pin`, `align`
  and `order` lines that placed it before are removed or lose its name (a `layout fixed` view pins
  it instead). An element that can't contain others takes nothing in, and the canvas refuses to
  change a container's kind to one that can't. Which boxes take a drop is in [Moving a box into a
  container](../guide/moving.md#moving-a-box-into-a-container).
- **Add a child:** select the element and choose **Diagram ▸ Open inside**. It shows the
  `view … of` the element, and writes one the first time, so what **Add** makes there is created
  inside it. It is greyed out for an element that can't contain others, unless a view of it
  exists already.
