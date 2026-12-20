# Relationships

A relationship is a line between two elements: a call, a data flow, a dependency. Like elements,
relationships are declared once in the `model` block, and every view that shows both ends draws
them.

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db  = container "Orders DB"
    web -> db "writes" classifier "SQL"
  }
  customer -> shop.web "places order"
}
```

## Arrows

| Arrow               | Drawn as                                 | Typical use                     |
| ------------------- | ---------------------------------------- | ------------------------------- |
| `->`                | solid line, one arrowhead                | a call, a request, a dependency |
| `->>`               | dashed line (the kind `async`)           | an asynchronous flow            |
| `<->`               | arrowheads at both ends                  | a two-way exchange              |
| `-[uml:inherits]->` | in the notation of the relationship kind | what the line means in UML      |

The kind in `-[…]->` says what the line means and brings its notation: the uml library's
`inherits` draws a hollow triangle, `composes` a filled diamond. `->>` is short for `-[async]->`.
`<-[kind]->` has arrowheads at both ends. See [Relationship kinds](../dsl.md#relationship-kinds).
In the model `-->` is an error: write `->>` for an asynchronous flow or `->` for a plain arrow.
Inside a scenario `-->` is a reply (see [Scenarios](../dsl.md#scenarios)).

After the target come an optional label and any of `classifier`, `tag`, `style` and `prop`, as
on elements. The label and the classifiers are what the diagram shows on the line.

## Line ends and line styles

The arrow gives a line its usual look. For anything else, such as an open arrow, a diamond, crow's
foot ends, a dotted or double line, or a curve, give the relationship a style. See
[Line ends and line styles](line-styles.md).

## Endpoints and ports

An endpoint is an element, written as you would refer to it from where the relationship is
declared: `web` inside `shop { … }`, `shop.web` anywhere. A port is a child of kind `port`
(`api = container { http = port }`), so `api.http` attaches the line to that port, a small square
on the edge of `api`. A style block puts it on a side: `style api.http { side north }` (see
[Ports](../dsl.md#ports)).

To add a port from the canvas, select the element and choose **Edit > Add Port** (in the web app,
**Edit ▸ Add port**, or **Add port** in the toolbar while one element is selected). The new port is
written in the element's body (`port1 = port "New port"`) and selected, so the inspector can rename
it. A port holds nothing, so a port cannot get one of its own. A port's style editor has a **Side**: the side of its owner
it sits on, or **From its line** to let its first line decide (the west side when it has none).

## Reconnecting a line

To point a line at a different element or port, click the line to select it. A small circle
appears on each of its ends. Drag one of them onto another element or port and let go; the
element or port under the pointer is highlighted while you drag. Drop it on empty space, or back
on an element the line already touches, and nothing changes.

The text changes only where that end is written:

```
web -> legacy "REST" classifier "HTTPS"  // being migrated
```

becomes, after dragging the arrowhead from Legacy API to API,

```
web -> api "REST" classifier "HTTPS"  // being migrated
```

The label, classifiers, tags, comments and the arrow stay as they were. The new end is written the
shortest way that reaches the element from where the line is declared: `api` inside
`shop { … }`, `shop.api` outside it. In the rare case that no name works from there (inside
`shop`, a top-level `db` is hidden by `shop.db`), the file is reformatted instead, and the
status line says so.

Some things to know:

- **Ports.** Dropping an end on a port (`api.http`), or within a few pixels of one, attaches the
  line to that port; elsewhere on `api` it attaches to `api` itself. An end on a port moves to
  another port of the same element the same way. Dropping it on the port's own element keeps the
  port: to take the line off the port, edit the text.
- **Containers count.** Dropping on a container's frame, away from the elements inside it,
  connects the line to the container.
- **No self-loops.** You cannot drop an end on the element the other end is on, nor on one of
  its ports.
- **Lines a view draws for you cannot be reconnected.** When a view hides an element, it draws
  its lines to the nearest visible ancestor instead (an implied relationship). Those lines are not
  in your text as drawn, so they have no handles; reconnect the real line in a view that shows
  both ends, or in the text.
- **Undo** (⌘Z, or Ctrl+Z) puts the end back, in the text and on the canvas, like any other
  canvas edit.

What happens to the line's id, and to anything that refers to it, depends on whether it is
named; the next section explains ids, and [what reconnecting does to them](#what-reconnecting-does-to-ids)
follows it.

## Drawing a line as connectors

A long line, or one that crosses the whole diagram, can be drawn as a pair of small labelled
circles instead: one at the source with a short line into it, one at the target with a short
line out of it. Select the line and choose **Edit > Draw as Connectors…** (in the web app,
**Edit ▸ Connectors…**, or **Connectors…** in the toolbar while a line is selected). Type the label the two circles share, such as `A`; the dialog suggests
one that no other connector in the view has. The view gets `connector "A" a -> b`, and any
`route` the line had there goes, since connectors have no bend points. Choosing it again changes
the label. **Edit > Draw as Line** (in the web app, an empty label) draws it as one line again.

Connectors belong to the view: the line stays as it is in the model and in every other view. A
sequence view draws steps, not lines, so it draws no connectors. See
[Connectors](../dsl.md#connectors).

## Relationship ids

Every relationship has an id. You never see it on the diagram, but other parts of DiaDraw use it
to point at one particular line:

- **Hand-made routing.** When you [drag a line's bend points](fixed-views.md#bending-lines) on
  the canvas, or import a draw.io diagram, the shape of the line is saved in the view as a
  `route`, which names the line by its name (`route calls via …`) or else by its ends
  (`route web -> db via …`), as `pin` names elements (see [Routing by name](#routing-by-name)).
- **Canvas edits.** Selecting, relabelling and deleting a line work by its id, and so do the
  small text changes the canvas writes back into your file.
- **Exported SVG.** Each line is drawn as `<g class="dd-edge" data-id="<id>">`, so a web page,
  a test or a stylesheet can find it, for example to highlight `[data-id="checkout"]`.
- **Reviews.** With a stable id, a diff shows "this line now goes somewhere else" rather than
  one line removed and another added.

### Derived ids

Unless you name it, a relationship's id comes from its endpoints: `web -> db` is `web->db`,
`web -> api.http` is `web->api.http`, and a second line between the same two elements is
`web->db#2`, then `#3`, and so on.

That is convenient, but the id follows the endpoints. It changes when you:

- **reconnect the line**: `web -> legacy` becomes `web -> api`, so its id goes from
  `web->legacy` to `web->api`;
- **delete an earlier parallel line**: with `order -> billing` and a second
  `order -> billing`, deleting the first renumbers the second from `order->billing#2` to
  `order->billing`.

A `route` names an unnamed line by its ends, never by this id, and only when no other line joins
the same ends; one of several parallel lines is routed by its name (see
[Routing by name](#routing-by-name)). So editing the text never moves a route to another line.
What finds the line by its id from outside the file, such as exported SVG, sees the new one.

### Named relationships

Put a name and `=` in front of a relationship to give it an id of its own:

```
model {
  web    = container "Web"
  api    = container "API"
  legacy = container "Legacy API"

  calls = web -> legacy "REST" classifier "HTTPS"
}

view main {
  route calls via 200, 80
}
```

Now the id is `calls` for good. Change the line to `calls = web -> api` and the route still
applies. You can also name a line from the canvas: select it and type the name in the
inspector's Name field, which updates its routes for you (see
[Naming a relationship from the inspector](element-properties.md#naming-a-relationship-from-the-inspector)). Named and unnamed lines can sit side by side:

```
order -> billing "charge"
refund = order ->> billing "refund"
order -> billing "audit"
```

These have the ids `order->billing`, `refund` and `order->billing#2`. Naming one line does not
renumber the others.

Rules for names:

- A name is an identifier (letters, digits and `_`, not starting with a digit).
- It is used exactly as written, even inside an element: `writes = web -> db` inside
  `shop { … }` has the id `writes`, not `shop.writes`.
- It must be unique among relationships; a second `x = …` is an error. It may repeat an
  element's name, since elements and relationships have separate ids.
- Words like `group` or `layout` are fine as names; the arrow tells DiaDraw that the line is a
  relationship. A kind's name, such as `port` or `queue`, is not.

### Routing by name

A `route` can name its line two ways:

```
model {
  shop = system {
    web = container
    db  = database
    api = container
    web -> db "reads"
    web -> api "authenticate"
    submit = web -> api "submit"
  }
}

view main of shop {
  layout fixed
  route web -> db via 200, 80        // the one line from web to db
  route submit via 240, 160          // one of the lines from web to api, by its name
}
```

The ends resolve in the view's scope, like every other hint, so `web` inside `view … of shop`
is `shop.web`. Ends name a line only when no other line joins them: every line from `web` to
`db` counts, named or not, and a `<->` line counts in both directions. When two lines join the
same ends, `route web -> api` is an error that asks you to name the line you mean and route it
by that name. A number after the ends, `route web -> api #2`, is an error too: the second line
would become another line as soon as one before it was deleted, and the route would quietly move
to it. Lines that nothing refers to need no name.

Renaming an element renames its ends in the route too, and dragging bend points on the canvas
keeps the route's head as you wrote it. A line the route cannot find is an error that says so, or
that the line goes the other way. The id in quotes, `route "web->db"`, was the old spelling: it
is an error that shows the route to write.

The canvas, `format` and importers write a line's name when it has one, and its ends otherwise.
When you drag the bend points of an unnamed line that shares its ends with another, the canvas
names it first, from its label (`authenticate = web -> api "authenticate"`) or else from its ends
(`web_api`), and writes `route authenticate`. An importer does the same for the parallel lines it
routes. A `connector` names its line the same way.

### When to name a relationship

Name a relationship when something outside the line itself depends on it:

- it is one of several lines between the same two elements and a `route` or a `connector`
  refers to it (DiaDraw requires the name then);
- you have routed it by hand, or expect to;
- you expect to reconnect it as the design changes, for example while migrating from one
  service to another;
- a page, test or stylesheet refers to it through the exported SVG.

If none of these apply, leave it unnamed: the derived id is fine, and the text stays shorter.

### What reconnecting does to ids

When you reconnect a line on the canvas:

- **A named line keeps its name.** `calls = web -> legacy` becomes `calls = web -> api`, and
  `route calls …` still applies.
- **An unnamed line takes the id of its new endpoints**, `web->legacy` becomes `web->api`, and
  its `route web -> legacy …` is rewritten to `route web -> api …`, so the bend points stay with
  the line.
- **A routed line that gains a parallel line takes a name.** Moving a line onto the ends of a
  line routed by its ends, as in `route order -> billing`, would leave that route naming neither
  of them. The routed line is named instead, `charge = order -> billing "charge"`, and its route
  is rewritten to `route charge`, so the route never ends up on the other line.
- **The line stays selected**, under its new id.

A route keeps its bend points when its line is reconnected. They were drawn for the old ends, so
the line may now take a detour; drag the bend points again, or delete the `route` line from the
view to let the layout route it.

Routes are the only place your text names an unnamed line, so they are the only thing rewritten.
A page, test or stylesheet that finds the line in exported SVG by `data-id` is outside the file
and is not updated: name the line if something like that depends on it.

### Ids that cannot be written as names

A model can also be loaded from JSON or built by a program, and its relationship ids may not be
valid names (`edge-1`, for example). When such a model is printed as text, those lines are
written without a name, so reading the text back gives them derived ids.

## See also

- [DSL reference: semantics](../dsl.md#semantics) for the exact rules.
- [Freeform diagrams](../dsl.md#freeform-diagrams) for `route` and the other layout hints.
- [Drawing by hand in fixed views](fixed-views.md) for bending lines on the canvas.
