# Views

A view is a picture of the model. This chapter says what a view shows, and
[Keywords](keywords.md#view-statements) lists a view's other statements. A view `of` a scenario
draws the scenario's steps: see [Scenarios](scenarios.md).

## Views and selectors

`include` and `exclude` pick what a view shows, with the selectors style blocks use:

```
view services {
  include container component      // every container and component
  exclude tag "legacy"             // …but none tagged legacy
}
view people {
  include person tag "customer" shop.web
}
```

| Selector                                    | Picks                                                                   |
| ------------------------------------------- | ----------------------------------------------------------------------- |
| `*`                                         | Every element in the view's scope                                       |
| `**`                                        | In a `view … of x`, what `*` picks, the scope itself and its neighbours |
| A name (`shop.web`)                         | That element                                                            |
| A kind (`container`, `c4:browserapp`)       | The elements of that kind, and of the kinds built on it                 |
| A tag (`tag "legacy"`)                      | The elements with that tag                                              |
| A kind and a tag (`container tag "legacy"`) | The elements of that kind with that tag                                 |

In `include`, a kind, a tag or both pick from the elements `*` picks. `exclude` picks from
whatever the view holds: see [What `exclude` removes](#what-exclude-removes).

A view can have several `include` and `exclude` lines, which add up. A view without `include`
includes `*`.

### What `*` picks

| The view        | `*` is                                                    |
| --------------- | --------------------------------------------------------- |
| A `view … of x` | The children of `x`, not its ports, which are on its edge |
| Any other view  | Every element, except what is inside a closed element     |

A closed element is one of a library kind marked `closed`, as `fc:predefined` is. Its children are
its definition, which a `view … of` it shows, so a view of everything draws it closed. A view that
names one of them shows it, and only the ones it names.

### Kinds and tags

A kind picks the kinds built on it too: `include bpmn:task` picks the user tasks and the service
tasks, and `include process` the elements of `kind phase = process`.

A `c4:instance` is picked as written: by `c4:instance`, a kind declared on it and its own tags. It
is still drawn as the element its `of` names.

A name right before `tag "…"` is its kind. So a tag on its own after a name goes on a line of its
own: `include mail`, then `include tag "legacy"`.

### Names

| A name in the list                                                                                      | Is read as                                                 |
| ------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------- |
| Resolves from the view's scope: `shop.web`, or `web` inside `view … of shop`                            | That element                                               |
| Does not, and is a kind: built in, under a used library's alias, declared in the file or some element's | That kind                                                  |
| Is a kind of a library that is not imported (`zz:thing`)                                                | That kind, with a warning that shows the `import` to write |
| Anything else                                                                                           | An `Unknown element` error                                 |

No element is named after a kind, so the two never meet. An element's id written with a colon
(`shop:web`) is an error that shows the dot to write.

## The scope and its neighbours

In a `view … of x`, `**` adds to `*`:

| `**` adds        | Drawn as                                        |
| ---------------- | ----------------------------------------------- |
| The scope itself | An outline round its children                   |
| Its neighbours   | Each as itself, inside an outline of its parent |

The neighbours are the elements outside the scope with a line to or from it or anything inside
it, at any depth and in either direction.

- A neighbour that is a port is drawn as its owner, whole and with its ports.
- A parent's outline goes one level up, and no further. A top-level neighbour is a plain box.
- Lines that reach only such an outline are not drawn.
- The second star means the neighbours, not a deeper level: what is inside the scope's children
  is still lifted to them.
- Without a scope `**` is `*`.

```
view containers of shop {
  include **          // the shop's containers, in an outline of the shop, and who they talk to
}
```

## A container and what is inside it

`include shop` draws the shop alone; `*` and the other names say what else is drawn. To draw what
is inside a container without its frame, leave the container out of `include`:
`include shop.web shop.db`.

## What `exclude` removes

`exclude` removes from whatever the view holds, the neighbours and their parents too: `include **`
with `exclude person` leaves out the people around a system. `exclude **` is `exclude *`, with a
warning.

### What is inside goes too

An element that `exclude` picks, by its name, its kind, a tag or `*`, takes everything inside it,
whether or not the view would draw that element.

| Written          | Leaves out                                    |
| ---------------- | --------------------------------------------- |
| `exclude shop`   | The shop, its containers and their components |
| `exclude system` | Every system with what it holds               |

Inside means written in the element's block; an element that belongs to a group by `in` is not
inside it.

### `exclude` wins

`exclude` wins. `include shop.web` with `exclude shop` does not draw `shop.web`, and a warning
says so. A kind or a tag in `include` gets one too when everything it picks is left out and some
of it only because of what it is inside.

What `exclude` picks itself gets none: `include mail` with `exclude mail`.

### The scope of a `view … of`

In a `view … of x`, `x` and the elements it is in are excluded alone, since the view is of what
they hold.

| The view             | With `include **` and | Result                                                    |
| -------------------- | --------------------- | --------------------------------------------------------- |
| `view … of shop`     | `exclude shop`        | The shop's containers and neighbours, without its outline |
| `view … of shop.api` | `exclude system`      | No other systems; the shop's other containers are kept    |

## When nothing is picked

| Written                                                                                                                | Warning                |
| ---------------------------------------------------------------------------------------------------------------------- | ---------------------- |
| A kind or a tag in `include` that picks nothing in the view                                                            | It adds nothing        |
| A kind or a tag in `exclude` that leaves nothing out                                                                   | It removes nothing     |
| A scoped view whose element has nothing inside it, or only ports, and that has no `**` and names no element of its own | The view shows nothing |

## Lines between C4 instances

A view draws a line between two `c4:instance`s in one `c4:environment` for each line between what
they are `of`. It has that line's label, classifiers, kind, tags and look, the blocks that name
the line included.

Like a line lifted to a visible ancestor, it is drawn, not written:

- renaming or removing the container's line changes every deployment diagram;
- a line written between the two boxes is drawn instead;
- a drawn line cannot be named by `route` or `connector` yet.

A line between elements inside what they are `of`, or a view that draws only the nodes, gives one
line between two boxes, the first, as any lifted line does.

## A view of a scenario

A view `of` a scenario draws the scenario's steps, as a sequence diagram or as numbered lines
between boxes. [Scenarios](scenarios.md#a-view-of-a-scenario) has both.
