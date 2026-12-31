# Relationships

A relationship is a line between two elements: a call, a data flow, a dependency. You declare it
once in the `model` block, and every view that shows both ends draws it.

```diadraw example
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db  = container "Orders DB"
    web -> db "writes" classifier "SQL"
  }
  customer -> shop.web "places order"
}

view main {
  include customer shop.web shop.db
}
```

After the target come an optional label and any of `classifier`, `tag`, `style` and `prop`, as on
elements. The label and the classifiers are what the diagram shows on the line.

In the web app and in the desktop app, the canvas writes the same text for you:

| To                           | Do this                                                               | What is written       |
| ---------------------------- | --------------------------------------------------------------------- | --------------------- |
| Draw a line                  | Drag the round handle on the right of a selected element onto another | `web -> db`           |
| Draw it without dragging     | Choose **Connect** in the bar by the selection, then click the other  | `web -> db`           |
| Label it                     | Select the line and choose **Edit label** in the bar by it            | `web -> db "writes"`  |
| Turn it around               | Choose **Reverse** in the same bar                                    | `db -> web "writes"`  |
| Point it at something else   | [Drag the circle on one of its ends](reconnecting-lines.md)           | `web -> api "writes"` |
| Give it an arrow at each end | Pick **Both ways** for **Arrow** in Properties                        | `web <-> db "writes"` |

## Arrows

| Arrow       | Drawn as                       | Typical use                     |
| ----------- | ------------------------------ | ------------------------------- |
| `->`        | Solid line, one arrowhead      | A call, a request, a dependency |
| `->>`       | Dashed line (the kind `async`) | An asynchronous flow            |
| `<->`       | Arrowheads at both ends        | A two-way exchange              |
| `-[kind]->` | In the notation of that kind   | What the line means in UML      |

The kind in `-[kind]->` says what the line means and brings its notation. With the uml library,
`-[uml:inherits]->` draws a hollow triangle and `-[uml:composes]->` a filled diamond.

`->>` is short for `-[async]->`, and `<-[kind]->` has arrowheads at both ends. See
[Relationship kinds](../dsl/relationship-kinds.md).

In the model `-->` is an error: write `->>` for an asynchronous flow or `->` for a plain arrow.
Inside a scenario `-->` is a reply (see [Scenarios](../dsl/scenarios.md)).

In Properties, a selected line's **Arrow** field makes it go **One way** or **Both ways**. It
writes the arrow in the text, and the rest of the line stays (see
[A relationship's properties](relationship-properties.md#general)).

## Line ends and line styles

The arrow gives a line its usual look. For anything else, such as an open arrow, a diamond, crow's
foot ends, a dotted or double line, or a curve, give the relationship a style. See
[Line ends and line styles](line-styles.md).

## Endpoints and ports

An endpoint is an element, written as you would refer to it from where the relationship is
declared: `web` inside `shop { … }`, `shop.web` anywhere.

A port is a child of kind `port`, drawn as a small square on the edge of its owner. A line to
`api.http` attaches to that port:

```diadraw example
model {
  web = container "Web app"
  api = container "API" {
    http = port "HTTP"
  }
  web -> api.http "calls"
}

view main {
  include *
}
```

A style block puts the port on a side: `style api.http { side north }` (see
[Ports](../dsl/ports-and-groups.md)).

### Adding ports and interfaces on the canvas

Select one element and choose a command in the **Diagram** menu. A UML interface goes on a port
the same way: select the port first.

| Command                    | What it adds                | What is written                                                                     |
| -------------------------- | --------------------------- | ----------------------------------------------------------------------------------- |
| **Add port**               | A port on the element       | `port1 = port "New port"`, in the element's body                                    |
| **Add provided interface** | A ball beside the element   | `interface1 = uml:interface "New interface"` and `api -[uml:provides]-> interface1` |
| **Add required interface** | A socket beside the element | The same, with `uml:requires`                                                       |

**Add port** is also in the right-click menu and in **⋯** beside the selection. What you added is
selected, so Properties can rename it at once.

These hold for a port:

- Clear its label, on the canvas or in Properties, for a port without a name (`port1 = port ""`).
- A port holds nothing, so a port cannot be given ports of its own.
- **Side**, in Properties, is the side of its owner it sits on.
- **From its line**, the first choice for **Side**, lets its first line decide. A port with no
  line sits on the west side.

These hold for an interface:

- It is written beside the element, or beside a port's owner, with its line.
- The document gets `import "uml"` if it had no uml library yet.
- To turn a ball into a socket or back, select its line and choose **Diagram ▸ Switch
  interface**.

A line you draw yourself between an interface and another element is written by what that element
is:

| The other end                                                                            | The line is written as                                      |
| ---------------------------------------------------------------------------------------- | ----------------------------------------------------------- |
| A port, or a uml class, component, part, node, device, execution environment or artifact | That element providing the interface                        |
| Anything else, such as a C4 `component` or a comment                                     | A plain line. Use the menu commands to give it an interface |

See [Provided and required interfaces](../dsl/provided-and-required-interfaces.md).

### Joining a socket to a ball

Drag the socket's interface onto the ball's, or the ball onto the socket, and let go. While you
drag, the target is outlined, with **join** and its name. The two are then drawn as one ball in a
socket.

It is one change in the text:

| What                                                      | What happens to it                             |
| --------------------------------------------------------- | ---------------------------------------------- |
| The lines that provide or require the dragged interface   | They move to the other interface               |
| A moved line that repeats one already there word for word | It goes, when it has no name and nothing on it |
| The dragged interface                                     | It goes too, unless something still needs it   |

A line counts as providing or requiring through a declared kind too, such as
`kind uses = uml:requires`.

The dragged interface stays in the text in two cases:

- It says more than its name: a description, tags or a style block.
- Something else still names it: a note or a hint by it, a line of another kind, or another view
  that includes it by name.

A line between the same two elements may take a new derived id (`shop->pay#2`). There is no way to
drag the two apart again, because an interface is one symbol. Undo brings them back, and a line
can be pointed at another interface by dragging its end.

## Reconnecting a line

To point a line at a different element, port or line, select it and drag the small circle on one
of its ends there. The text changes only where that end is written.
[Reconnecting lines](reconnecting-lines.md) has the steps, where an end can go and how the new end
is written.

## Ending a line on a line

A dependency on an association, or a check on a call, ends on a line and not on an element. Drop
the end on that line, and the text says the end by the line's name: `audit -> calls`. See
[Ending a line on a line](reconnecting-lines.md#ending-a-line-on-a-line).

## Drawing a line as connectors

A long line, or one that crosses the whole diagram, can be drawn as a pair of small labelled
circles instead. One is at the source with a short line into it, and one at the target with a
short line out of it.

1. Select the line and choose **Diagram ▸ Draw connectors…**.
2. Type the label the two circles share, such as `A`. The app suggests one that no other
   connector in the view has.

The view gets `connector "A" a -> b`. Any `route` the line had there goes, since connectors have
no bend points.

| To                        | Do this                                                |
| ------------------------- | ------------------------------------------------------ |
| Change the label          | Choose **Draw connectors…** again and type another one |
| Draw it as one line again | Choose **Draw connectors…** again and clear the label  |

Connectors belong to the view: the line stays as it is in the model and in every other view. A
sequence view draws steps, not lines, so it draws no connectors. See
[Connectors](../dsl/connectors.md).

## Relationship ids

Every relationship has an id. You never see it on the diagram, but a `route`, the canvas and
exported SVG use it to point at one particular line.

| The line                   | Its id                                             |
| -------------------------- | -------------------------------------------------- |
| `web -> api`, with no name | `web->api`, from its ends. It changes when they do |
| `calls = web -> api`       | `calls`, for good                                  |

[Relationship ids and names](relationship-ids.md) has the rest: when to name a line, how a `route`
names one, and what reconnecting does to both.

## See also

- [DSL reference: semantics](../dsl/semantics.md) for the exact rules.
- [Routes](../dsl/routes.md) for `route`, and [Freeform diagrams](../dsl/freeform.md) for the
  other layout hints.
- [Drawing by hand in fixed views](fixed-views.md) for bending lines on the canvas.
- [Reconnecting lines](reconnecting-lines.md) for moving a line's end on the canvas.
