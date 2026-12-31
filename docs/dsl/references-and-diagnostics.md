# References

A line is named by its ends or by a name of its own. An element is named by a dotted path, which
is looked for from where it is written outwards, or from the top level with a `.` in front:

```
model {
  db = database "Top DB"
  shop = system "Shop" {
    web = container "Web"
    db = database "Shop DB"
    web -> db "inner"          // shop.db, the nearest db
    web -> .db "top"           // the top-level db
    pay = web -> .shop.db      // a named relationship
  }
}
```

What the tool reports is in [Diagnostics](diagnostics.md) and [Warnings](warnings.md), and how a
canvas edit changes the text in [Round-trip rules](round-trip-rules.md).

## A relationship's id

A relationship's id comes from its endpoints unless it is named. Derived ids follow the
relationship: moving an endpoint changes the id, and deleting the first of two parallel ones turns
`a->b#2` into `a->b`.

### A line named by its ends

A route names an unnamed line by its ends, `route a -> b`, never by its derived id, and only when
no other line joins those ends. The ends follow the elements:

- Renaming an element renames the ends there too.
- Moving an element into another container renames them as its id changes.
- Reconnecting a line on the canvas rewrites its route's ends.

One of several lines between the same ends is referred to by its name and nothing else. Deleting
or reordering the others then never moves a route or a connector to another line.

A `route` by the ends of such a line is an error that asks for the line's name, and so is a number
after the ends (`route a -> b #2`). A derived id in quotes (`route "a->b#2"`) is an error that
shows the route to write.

### A named relationship

Naming the relationship, `pay = a -> b`, gives it the id `pay` for good: it survives endpoint
changes and reordering, and `route pay …` keeps applying.
[Relationship ids](../guide/relationships.md#relationship-ids) in the user guide says when to name
one.

- The name is used as is, wherever the relationship is declared. It is not prefixed with the
  enclosing element's path.
- It must be unique among relationships.
- It may not repeat an element's id or a kind's name, since a style block names the line by it.
- Naming one relationship does not shift the derived ids of the others.
- `print` writes an id that is a name as `name = …`. Ids that are not names (from JSON, say)
  cannot be written and come back derived.

### A line that is named for you

Where a route or a connector would need a line that has no name, `print` (and so an import) and
canvas edits name it. The Properties panel names a line without a name the same way when it gives
it a style.

| The name                                                                                                                                                    | For example                           |
| ----------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------- |
| Comes from up to four words of the line's label, accents folded                                                                                             | `authenticate`, `Prufen` for "Prüfen" |
| Comes from the line's ends when its label gives no name                                                                                                     | `a_b`                                 |
| Takes `_` after it when it is a keyword                                                                                                                     | `via_`                                |
| Takes `2`, `3`, … when a line, an element, a kind or a style block has that name, or when a reader would take it for a statement's word or a value (`true`) | `true2`                               |

Clearing the name of such a line in the Properties panel is refused.

## Naming an element

A dotted reference resolves from the innermost scope outwards: inside `shop { … }`, `web` means
`shop.web`, and `shop.web` works anywhere that no nearer element takes that path.

A port is a child, so `api.http` names the port `http` of `api` as it names any child.

### From the top level

A reference that starts with a `.` is an element's whole id read from the top level, wherever it
is written. Inside `shop { … }`, where `db` means `shop.db`, `.db` is the top-level `db`, and
`.shop.db` is `shop.db` from anywhere.

- The `.` touches the name, and no name comes right before it: `g.db` is one name and `g .db`
  two, as in `in g .db`.
- A statement starts with such a reference only at the start of a line or right after a body's `{`:
  `web -> g .db` is an error that shows `g.db`.

It works wherever an element is named: a line's ends, `on`, `in`, a fact's element, a scenario's
steps and a view's selectors, hints, routes and decorations.

### Written by the tools

`print`, imports and canvas edits write a reference from the top level only where no shorter name
reaches the element.

A canvas edit that would otherwise make a reference read another element writes that reference
this way, in place, instead of printing the file. Such an edit is a reconnect, a rename, a move
into a container, or a new element that takes the name.

### In a view

View selectors and hints resolve against the view's scope the same way, so both of these are
valid:

```
model {
  shop = system "Shop" {
    web = container "Web"
    db = database "DB"
    web -> db
  }
}
view checkout of shop {
  pin db below web
}
view routed of shop {
  layout fixed
  route web -> db via 10, 10
}
```
