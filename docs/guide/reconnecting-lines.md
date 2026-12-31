# Reconnecting lines

To point a line at something else, drag one of its ends there on the canvas, in the web app and
in the desktop app. The line keeps its label, its kind and its style, and this page says where an
end can go and what is written.

## Reconnecting a line

To point a line at a different element, port or line:

1. Click the line to select it. A small circle appears on each of its ends.
2. Drag one of the circles onto another element, port or line. What is under the pointer is
   highlighted while you drag.
3. Let go.

The text changes only where that end is written:

```
web -> legacy "REST" classifier "HTTPS"  // being migrated
```

becomes, after dragging the arrowhead from Legacy API to API,

```
web -> api "REST" classifier "HTTPS"  // being migrated
```

The label, classifiers, tags, comments and the arrow stay as they were. Undo (⌘Z, or Ctrl+Z) puts
the end back, in the text and on the canvas, like any other canvas edit.

## Where the end can go

| You drop the end                                           | What happens                                                                             |
| ---------------------------------------------------------- | ---------------------------------------------------------------------------------------- |
| On empty space, or back on what the line already touches   | Nothing changes                                                                          |
| On a port (`api.http`), or within a few pixels of one      | The line attaches to that port                                                           |
| Elsewhere on `api`                                         | The line attaches to `api` itself                                                        |
| From one port onto another port of the same element        | The end moves to that port                                                               |
| From a port onto the port's own element                    | The end keeps its port. To take the line off the port, edit the text                     |
| On a container's frame, away from the elements inside it   | The line connects to the container                                                       |
| On the element the other end is on, or on one of its ports | Nothing: a line cannot loop back to its own element                                      |
| On another line                                            | The end goes on that line: see [Ending a line on a line](#ending-a-line-on-a-line)       |
| On its own box, in a `layout fixed` view                   | It is [fixed on the border or let go again](fixed-views.md#where-a-line-meets-its-boxes) |

## How the new end is written

The new end is written the shortest way that reaches the element from where the line is declared:
`api` inside `shop { … }`, `shop.api` outside it. When no such name works from there, it is
written from the top level, `.db`. That happens inside `shop`, where a top-level `db` is hidden by
`shop.db` (see [References](../dsl/references-and-diagnostics.md#from-the-top-level)).

What happens to the line's id, and to anything that refers to it, depends on whether the line is
named. See [What reconnecting does to ids](relationship-ids.md#what-reconnecting-does-to-ids).

## Lines a view draws for you

When a view hides an element, it draws its lines to the nearest visible ancestor instead (an
implied relationship). Those lines are not in your text as drawn, so they have no handles and
cannot be reconnected. Reconnect the real line in a view that shows both ends, or in the text.

## Ending a line on a line

A dependency on an association, or a check on a call, ends on a line and not on an element.

| To                                  | Do this                                                                 |
| ----------------------------------- | ----------------------------------------------------------------------- |
| Draw a new line that ends on a line | Select the element it starts at and drag its round handle onto the line |
| Draw it without dragging            | Choose **Connect** in the bar by the selection, then click the line     |
| Move an end of a line already there | Select that line and drag the circle on its end onto the other line     |

Let go when the line under the pointer is highlighted. The text says the end by the line's name:

```
model {
  web = system "Web app"
  api = system "API"
  audit = system "Audit"
  calls = web -> api "calls"
  audit -> calls "records"
}
```

### What the drop does

| Case                                                                                      | What happens                                                                               |
| ----------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------ |
| The line you drop on has no name                                                          | It takes one in the same change, and one undo takes back the name and the new end together |
| An element or a port is under the pointer                                                 | The end goes to that: an element wins over a line                                          |
| A line inside a container is under it                                                     | The end goes to the line                                                                   |
| The drop would make a ring                                                                | The line is not highlighted. A line cannot end on itself, nor on a line that ends on it    |
| The other end is already on that line                                                     | The line is not highlighted: a line is not twice on one line                               |
| That line comes from an `import` of another DiaDraw file                                  | It cannot be ended on from here, and the canvas says which file declares it                |
| The line you move is [drawn as connectors](relationships.md#drawing-a-line-as-connectors) | It is drawn whole from then on, and a warning at its `connector` says so                   |
| Your notation draws the line you drop on as a box                                         | A line dropped on the box, such as a Chen diamond, ends on that line                       |

Above, the call was written `web -> api "calls"` before the drop, and `calls = ` was put in front
of it. The name comes from the line's label (up to four words of it) or else from its ends
(`web_api`), as for a [routed line](relationship-ids.md#routing-by-name). Choose another in
**Name**, under **Advanced** in Properties.

The end is drawn at the middle of the line it is on, wherever you drop it. It has no place of its
own to fix there in a fixed view.

### Where an element has the name

Anywhere inside a container that holds an element `enrol`, that name is the element's and not the
line's.

| Case                                                                                                      | What happens                                                                          |
| --------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------- |
| An end of a line declared in the container is dropped on the line `enrol`                                 | It cannot go there. The canvas says so, and the text stays until one has another name |
| The canvas writes a `route` or a `connector`, in a view of the container, for a line that ends on `enrol` | Neither can name that line by its ends, so the line takes a name of its own first     |
| The same, for a line that an `import` brings in                                                           | It takes no name, and the canvas says why                                             |

### A note or an association class

A note about a line, or a UML association class, is not a line on it. Write `on` and the line's
name on the element, or fill in **Attached to**, under **Layout** in its properties. See
[Lines on lines](../dsl/attached-elements.md#lines-on-lines).

## See also

- [Relationships](relationships.md) for arrows, ports and connectors.
- [Relationship ids and names](relationship-ids.md) for what a `route` and exported SVG make of a
  reconnected line.
- [Drawing by hand in fixed views](fixed-views.md) for fixing where a line meets its box.
