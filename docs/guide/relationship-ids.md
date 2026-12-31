# Relationship ids and names

Every relationship has an id. You never see it on the diagram, but other parts of DiaDraw use it
to point at one particular line. A line you name keeps its id when its ends change, and this page
says when that matters.

| What uses the id  | How                                                                                                     |
| ----------------- | ------------------------------------------------------------------------------------------------------- |
| Hand-made routing | A `route` in the view saves the line's shape and names the line                                         |
| Canvas edits      | Selecting, relabelling and deleting a line work by its id, and so do the text changes the canvas writes |
| Exported SVG      | Each line is drawn as a group that carries its id                                                       |
| Reviews           | With a stable id, a diff shows that a line now goes somewhere else, not one removed and one added       |

A `route` is written when you [drag a line's bend points](fixed-views.md#bending-lines) on the
canvas, or import a draw.io diagram. It names the line by its name (`route calls via …`) or else
by its ends (`route web -> db via …`), as `pin` names elements: see
[Routing by name](#routing-by-name).

In exported SVG a web page, a test or a stylesheet can find the line by its id, for example to
highlight `[data-id="checkout"]`:

```html
<g class="dd-edge" data-id="checkout">…</g>
```

## Derived ids

Unless you name it, a relationship's id comes from its endpoints:

| You write                          | Its id                            |
| ---------------------------------- | --------------------------------- |
| `web -> db`                        | `web->db`                         |
| `web -> api.http`                  | `web->api.http`                   |
| `web -> db` inside `shop { … }`    | `shop.web->shop.db`               |
| A second line between the same two | `web->db#2`, then `#3`, and so on |

That is convenient, but the id follows the endpoints. It changes when you:

- **reconnect the line**: `web -> legacy` becomes `web -> api`, so its id goes from
  `web->legacy` to `web->api`;
- **delete an earlier parallel line**: with two lines `order -> billing`, deleting the first
  renumbers the second from `order->billing#2` to `order->billing`.

A `route` names an unnamed line by its ends, never by this id, and only when no other line joins
the same ends. One of several parallel lines is routed by its name (see
[Routing by name](#routing-by-name)). So editing the text never moves a route to another line.

What finds the line by its id from outside the file, such as exported SVG, sees the new id.

## Named relationships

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
applies.

You can also name a line from the canvas. Select it and type the name in **Name**, under
**Advanced** in Properties, which updates its routes for you. See [naming a relationship in
Properties](relationship-properties.md#naming-a-relationship).

Named and unnamed lines can sit side by side:

```
order -> billing "charge"
refund = order ->> billing "refund"
order -> billing "audit"
```

These have the ids `order->billing`, `refund` and `order->billing#2`. Naming one line does not
renumber the others.

### Rules for names

| Rule                                 | In practice                                                                     |
| ------------------------------------ | ------------------------------------------------------------------------------- |
| A name is an identifier              | Letters, digits and `_`, not starting with a digit                              |
| It is used exactly as written        | `writes = web -> db` inside `shop { … }` has the id `writes`, not `shop.writes` |
| It is unique among relationships     | A second `x = …` is an error                                                    |
| It is not an element's id            | `web = …` is an error where a top-level element is `web`                        |
| It is not a kind's name              | `port`, `queue` or `group` cannot name a line                                   |
| Other words of the language are fine | `layout` or `view` can: the arrow tells DiaDraw that the line is a relationship |

A name may repeat the name of an element inside a container, such as `enrol` beside `shop.enrol`.
Inside that container the name then means the element: see
[Where an element has the name](reconnecting-lines.md#where-an-element-has-the-name).

## Routing by name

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

The ends resolve in the view's scope, like every other hint, so `web` inside `view … of shop` is
`shop.web`. Ends name a line only when no other line joins them. Every line from `web` to `db`
counts, named or not, and a `<->` line counts in both directions.

| You write                                     | What you get                                                               |
| --------------------------------------------- | -------------------------------------------------------------------------- |
| `route web -> api`, where two lines join them | An error that asks you to name the line you mean and route it by that name |
| `route web -> api #2`                         | An error too: lines are named, not numbered                                |
| `route "web->db"`, the id in quotes           | An error that shows the route to write. This was the old spelling          |
| A route whose line cannot be found            | An error that says so, or that the line goes the other way                 |

A number would not stay with its line. The second line would become another line as soon as one
before it was deleted, and the route would quietly move to it. Lines that nothing refers to need
no name.

Renaming an element renames its ends in the route too, and dragging bend points on the canvas
keeps the route's head as you wrote it.

### What the canvas and the importers write

The canvas, `format` and importers write a line's name when it has one, and its ends otherwise.

When you drag the bend points of an unnamed line that shares its ends with another, the canvas
names it first. The name comes from its label (`authenticate = web -> api "authenticate"`) or
else from its ends (`web_api`), and the canvas writes `route authenticate`.

An importer does the same for the parallel lines it routes. A `connector` names its line the same
way.

## When to name a relationship

Name a relationship when something outside the line itself depends on it:

- it is one of several lines between the same two elements and a `route` or a `connector`
  refers to it (DiaDraw requires the name then);
- another line ends on it, or an element is `on` it (the name is required then too);
- you have routed it by hand, or expect to;
- you expect to reconnect it as the design changes, for example while migrating from one
  service to another;
- a page, test or stylesheet refers to it through the exported SVG.

If none of these apply, leave it unnamed: the derived id is fine, and the text stays shorter.

## What reconnecting does to ids

When you [reconnect a line](reconnecting-lines.md) on the canvas:

| The line                                        | What happens                                                           |
| ----------------------------------------------- | ---------------------------------------------------------------------- |
| Has a name                                      | It keeps it: `calls = web -> legacy` becomes `calls = web -> api`      |
| Has no name                                     | It takes the id of its new endpoints: `web->legacy` becomes `web->api` |
| Is routed by its ends and gains a parallel line | It takes a name, and its route is rewritten to that name               |
| Any of them                                     | It stays selected, under its new id                                    |

A named line's `route calls …` still applies. An unnamed line's `route web -> legacy …` is
rewritten to `route web -> api …`, so the bend points stay with the line.

A line gains a parallel line when another line is moved onto its ends. Where it was routed by its
ends, as in `route order -> billing`, that route would then name neither of them.

So the routed line is named, `charge = order -> billing "charge"`, and its route becomes
`route charge`. The route never ends up on the other line.

### What stays and what goes

A route keeps its bend points when its line is reconnected. They were drawn for the old ends, so
the line may now take a detour. Drag the bend points again, or delete the `route` line from the
view to let the layout route it.

Where a route in a [fixed view](fixed-views.md) also says where the moved end meets its box
(`from` or `to`), that goes: it was a place on the box the end left.

Routes are the only place your text names an unnamed line, so they are the only thing rewritten.
A page, test or stylesheet that finds the line in exported SVG by `data-id` is outside the file
and is not updated. Name the line if something like that depends on it.

## Ids that cannot be written as names

A model can also be loaded from JSON or built by a program, and its relationship ids may not be
valid names (`edge-1`, for example). When such a model is printed as text, those lines are
written without a name, so reading the text back gives them derived ids.

## See also

- [Relationships](relationships.md) for arrows, ports and connectors.
- [Reconnecting lines](reconnecting-lines.md) for moving a line's end on the canvas.
- [DSL reference: semantics](../dsl/semantics.md) for the exact rules.
- [Routes](../dsl/routes.md) for `route`, and [Freeform diagrams](../dsl/freeform.md) for the
  other layout hints.
- [Drawing by hand in fixed views](fixed-views.md) for bending lines on the canvas.
