# Semantics

What each statement means, and the rules that hold wherever a clause is written.

| For                                                 | See                                                          |
| --------------------------------------------------- | ------------------------------------------------------------ |
| The built-in kinds, and what a kind's name may be   | [Element kinds](element-kinds.md)                            |
| The kinds of C4, UML, BPMN and the other libraries  | [Kinds of the built-in libraries](built-in-library-kinds.md) |
| How those kinds are drawn                           | [What the built-in libraries draw](library-drawings.md)      |
| How an element with children is drawn, and its size | [Boundaries](boundaries.md)                                  |
| What `rotate` turns                                 | [Turned elements](turned-elements.md)                        |
| Where a point inside a container counts from        | [Pins inside a container](pins-inside-a-container.md)        |

## What each statement means

### The model and its elements

| You write                             | It means                                                                                       |
| ------------------------------------- | ---------------------------------------------------------------------------------------------- |
| `model "Shop" description "…"`        | What the model is called, and what it is about                                                 |
| `web = container "Web app"` in `shop` | An element with the id `shop.web`, the kind `container` and the label `Web app`, inside `shop` |
| No label                              | The label is the element's name, `web`                                                         |
| `description`                         | A longer text about the element. On a relationship it is ignored, with a warning               |
| `classifier`, `tag`                   | Its classifiers and its tags, in the order written                                             |
| `prop "k" "v"`                        | A property of the element or the relationship                                                  |
| `group "Build" { … }`                 | A group of the elements inside it                                                              |
| `attribute "x"` under an element      | A line of the element's compartment `attribute`                                                |

A kind's name is not an id, so no element, line or scenario may be named after a kind: see
[A kind's name is not an id](element-kinds.md#a-kinds-name-is-not-an-id).

### Relationships and scenarios

| You write                         | It means                                                                                                |
| --------------------------------- | ------------------------------------------------------------------------------------------------------- |
| `a -> b "label"`                  | A relationship with the id `a->b` (`a->b#2`, `#3`, … for repeats)                                       |
| `pay = a -> b`                    | A relationship with the id `pay`                                                                        |
| `a.http -> b`                     | With `http = port` in `a`: the line ends at that port, on `a`'s edge (see [Ports](ports-and-groups.md)) |
| `login = scenario "Log in" { … }` | A scenario with the id `login`. In the element `shop`, the id is `shop.login`                           |

### Views

| You write                   | It means                                                                                                |
| --------------------------- | ------------------------------------------------------------------------------------------------------- |
| `view v of shop`            | A view of the children of `shop`                                                                        |
| `view v of login`           | A view of the scenario `login`, drawn as a sequence diagram, or on the boxes                            |
| `include *`                 | Every element in scope. No `include` means the same, or in a scenario's view every participant          |
| `include **`                | In `view … of x`: `*`, `x` as an outline, and the elements with a line to or from `x` or anything in it |
| `include container tag "x"` | The elements in scope of that kind with that tag                                                        |
| `notation er:chen`          | The notation that the view is drawn in                                                                  |

### The layout and the hints

| You write                                      | It means                                                                                                                            |
| ---------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------- |
| `layout …`                                     | The view's algorithm, direction and spacing: see [The layout](#the-layout)                                                          |
| `layout of api direction right`                | `api`'s children, and theirs, flow right (layered views)                                                                            |
| `pin a below b`                                | `a` is below `b`                                                                                                                    |
| `pin a b first`, `pin c last`                  | In the first (or last) layer of their container or lane grid row (layered views)                                                    |
| `pin a at 10, 20 size 120, 60`                 | A position, and a size if you like. In a container it counts [from its corner](pins-inside-a-container.md)                          |
| `route a -> b via 1, 2 from … to …`            | The line's bend points, and where it leaves and enters: a point of each box, 0 to 1 across and 0 to 1 down                          |
| `size a 200, 80`                               | The element's size in this view, kept by every layout. For a container, [the least it takes](boundaries.md#a-containers-size)       |
| `rotate a 30`                                  | Turned 30° clockwise about its centre, [with everything drawn in it](turned-elements.md)                                            |
| `connector "A" a -> b`                         | The line drawn as a pair of connectors, or off-page at one end                                                                      |
| `align a b`                                    | On one line across the flow: one layer in a layered view, whichever way it flows                                                    |
| `align a b horizontally`                       | In a row (or `vertically`, in a column)                                                                                             |
| `align tag "db"`, `pin database tag "db" last` | An `align` or a `pin` of the elements with that tag, or of that kind and tag: see [Hints that pick by tag](#hints-that-pick-by-tag) |
| `order a b c`                                  | The order of the elements. In a sequence, the lifelines' order                                                                      |

#### Hints that pick by tag

An `align` and a `pin … first` or `last` take `tag "db"`, or a kind and a tag
(`database tag "db"`), among their names. It picks the elements the view draws with that tag, at
any depth, in the order they are declared:

- An element drawn later with the tag joins the line without an edit.
- A port or a neighbour's outline is not picked.
- In an `align`, nothing inside or around another element of the line is picked, since the two
  cannot be on one line.
- A name just before `tag` reads as its kind, so a tag of its own goes before the names:
  `pin tag "db" cache last`.
- A kind takes a tag here: `align database` is an error. `include database` picks every database,
  but a line that places boxes says which ones.
- A selector that adds nothing to its line is a warning, and so is an `align` left with one
  element.
- The tags of one view's lines pick at most 100,000 elements in all. An element counts once for each
  line that picks it, and a line past the limit places nothing, with a warning.

Dragging an element that a selector picks writes the names of the others in its place, so the
line says what is drawn.

### Themes, kinds and styles

| You write                            | It means                                          |
| ------------------------------------ | ------------------------------------------------- |
| `theme dark`                         | The document's theme, or the view's inside a view |
| `theme brand extends dark { … }`     | A theme of your own, built on `dark`              |
| `kind phase = process { … }`         | A kind of your own, built on `process`            |
| `style container { fill "#438dd5" }` | A look for every element of the kind `container`  |

### Decorations

| You write                          | It means                                                        |
| ---------------------------------- | --------------------------------------------------------------- |
| `note n "x" right of a`            | A note with the name `n`, to the right of `a`                   |
| `note "x" right of a size 200, 80` | The same with a size. Without `size` it is as large as its text |
| `box "x" around a b`               | A box around `a` and `b`                                        |
| `legend below a`                   | A legend below `a`                                              |
| `memo -> a`                        | An arrow from the note `memo` to `a`                            |

What a program finds under each of these is in
[DiaDraw's code](../guide/code.md#names-in-the-model).

## The layout

The layout algorithm is one of `layered` (the default), `tree`, `grid`, `radial`, `force`, `fixed`
and `sequence` (see the [user guide](../guide/layouts.md) for what each does). Any other name is
kept but runs the layered engine, with a warning on the `layout` line.

Each part of `layout` is optional as long as one is written:

| Part          | Without it                                                 |
| ------------- | ---------------------------------------------------------- |
| The algorithm | `sequence` in a view of a scenario, `layered` in any other |
| `direction`   | `down`                                                     |
| `spacing`     | The engine picks the room                                  |

`diadraw format`, the canvas and the importers leave the defaults out, and a view with only defaults
gets no `layout` line. Writing a default means the same.

A `sequence` takes neither a direction nor a spacing. Either one, other than `direction down`, is
a warning there.

## A clause written twice

A clause that holds one value, written twice, gets a warning at the later one, and the last valid
value wins. The rule is the same everywhere:

| Where                                                           | The clauses that hold one value                                                              |
| --------------------------------------------------------------- | -------------------------------------------------------------------------------------------- |
| An element                                                      | `description` and `on`                                                                       |
| An element or a line                                            | `in`, and `prop` of one key                                                                  |
| A line's end                                                    | Each fact the end says                                                                       |
| A fact of a library kind                                        | A fact its kind gives one value: all but `elements`                                          |
| A `style` block, a kind's body, a theme and a decoration's look | A key set twice                                                                              |
| The model                                                       | Its title and `description`, in one `model` head or across `model` blocks                    |
| The document                                                    | Its `theme`                                                                                  |
| A view                                                          | `layout`, `theme`, `notation` and `autonumber`, and `direction` or `spacing` in one `layout` |
| A view, for one element                                         | A `pin … at`, `size`, `rotate`, `layout of`, or `pin … first` or `last`                      |
| A view, for one line                                            | A `route` or `connector`                                                                     |

A second `source` or `target` clause is a warning too, and adds its facts to the end's.

A `size` and a `pin … at … size` for one element both size it, which is a warning too. There the
layout decides, not the order: a `fixed` layout draws the pin's size, the others the `size`.

### A value the clause does not take

A value its clause does not take, with its own message, does not replace a valid one written
before it:

- After `trigger timer` and `trigger timr`, a word the kind does not list, the event is a timer.
- After `layout tree` and `layout treee`, the view is laid out as a tree.

The same goes for:

- An unknown `theme`, and a library's theme or notation it does not have.
- A `notation` whose alias no `import` declares.
- A style value its key does not take: `fontSize big`.
- An `on` or `in` that names no element it can take.
- A fact's value written in quotes where the kind takes a word, or the other way round.

The warning at the later clause then says to remove one. When no value is valid, the last
one is kept, as it would be on its own.

### Clauses that add

Clauses that add, rather than set, repeat freely:

- `tag`, `classifier`, `qualifier` and an `elements` fact
- a compartment's lines
- `include` and `exclude`
- the hints that place relative to other elements: `pin … below`, `align` and `order`

A `pin … first` or `last` names an element once. One that a later line pins first or last again gets
a warning, and the later line wins.
