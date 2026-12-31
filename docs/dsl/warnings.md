# Warnings

A warning is for a line that would otherwise do nothing, or something else than it says. The
diagram is still drawn. `diadraw check` prints a warning like this:

```text
shop.draw:9:11: warning: Unknown style key "fil"; did you mean fill?
```

[Diagnostics](diagnostics.md) has the errors, and how a message gives its line and column.

## Kinds and shapes

- An unknown element kind, with the kind it likely means, or the kind that draws a shape used as
  one.
- A library kind whose alias no `import` declares.
- A built-in library's kind that its library does not have. The warning shows the closest one, or
  what to write for its relationship kind or its shape.
- A `shape` that contradicts its kind.

## Interfaces

- A `uml:provides` or `uml:requires` line that ends at anything but an interface.
- A name in a component's `provided` or `required` list that an interface has, when no line of that
  sort joins the two. The warning shows the line to write.

[Provided and required interfaces](provided-and-required-interfaces.md) has the rules.

## Style keys and colours

- A style key close to a known one.
- A colour that is neither hex nor a web colour name. The warning shows the name it likely
  misspells, the `#` hex needs, or the name a `#` stands before.
- A colour name not in lower case, in a block.
- A word where a style key takes a number.
- `1` or `0` for an on-off key in a block.

## Style blocks

- A key that a note, text, box or arrow does not draw.
- A style block for a kind that no element has and that is not built in, declared in the
  document or a used library's.
- A style block for a tag no element has.
- A port's `side` that is not `north`, `south`, `east` or `west`.
- A `side` in a block for an element or kind that is not a port.

## A clause written twice

A clause that holds one value, written twice, is a warning, and the last valid one wins (see
[A clause written twice](semantics.md#a-clause-written-twice)):

| Where                      | What is written twice                                                               |
| -------------------------- | ----------------------------------------------------------------------------------- |
| On one declaration         | `description`, `shape`, `style`, `on`, `in` or a `prop` key, or a fact of one value |
| In one block               | A key                                                                               |
| In one view                | `layout`, `theme`, `notation` or `autonumber`                                       |
| In a view, for one element | `pin … at`, `size`, `rotate`, `layout of`, or `pin … first` or `last`               |
| In a view, for one line    | `route`                                                                             |
| For the model              | Its title or `description`, in the same `model` head or in another `model` block    |

## Views

- A view's `notation` whose alias no `import` declares, or one its library does not have.
- A scoped view that can show nothing.
- An element `include` names that is inside one the view's `exclude` leaves out.
- A kind or a tag in `include` when everything it picks is left out, and some of it only because
  of what it is inside.

A `layout of` that moves nothing is a warning too. It moves nothing:

- In a view whose layout is not `layered`.
- For the view's own scope. The warning shows the `layout` line to write instead.
- For an element the view does not draw, or draws nothing inside.
- With a `spacing`, which is the view's.

A `pin … first` or `last` is a warning in a view whose layout is not `layered`, which has no
layers, and when it names an element twice. When a `tag "…"` in one of two such lines picks an
element the other pins too, the later line says so, and wins.

A `tag "…"` in an `align` or a `pin … first` or `last` is a warning:

- When the view draws nothing it picks.
- When it is on the line twice, or the line has its tag without the kind too.
- When all it picks is inside or around the other elements of an `align`.
- When it leaves an `align` with one element.
- When the tags of the view's lines pick more than 100,000 elements in all, an
  element counted once for each line.

## Closed elements and loops

- A closed element with children (a predefined process) that no view draws inside: no
  `view … of` it, and no view naming a step in it.
- A line between an `fc:loop` and a step inside it.

## Imports

- A file imported twice by one file.
- One library that two files use in two ranges.

## Sequence views and scenarios

- A participant a sequence view excludes, or its `include` does not pick.
- An `include` there that lists lifelines in another order than they are drawn. The warning shows
  the `order` to write.
- `autonumber` in a view that draws no scenario.

In a view that draws its scenario on the boxes, these are warnings too:

- `autonumber`, since it is always numbered there.
- A `connector` or a `route`.
- Each message with an end the view does not draw.

## Connectors

- A second `connector` for one line in a view. The last one wins.
- A `route` for a line the view draws as connectors.
- A connector with an empty label, or with a label that lines to other elements already have.
- A connector the view cannot draw.
- A connector on a line that ends on a line.

[Connectors](connectors.md) has the rules.

## Arrows

- An arrow that ends at an element the view does not draw.
- The same arrow written twice, or the other way round, which a `{ startArrow classic }` says
  once.
- An arrow from a note to the element it is placed beside, which draws that line already.
- An arrow between a box and an element it is drawn around, which has no room to be drawn.

[Arrows](decoration-arrows.md) has the rules.

## Relationships

`shape` or `description` on a relationship is ignored, with a warning.

## The notation check

On request, the notation check adds warnings for an element, a line or a shape that is not of the
library most of its view's boxes are of. A view's `notation` breaks a tie.

| Where                           | How to run it                       |
| ------------------------------- | ----------------------------------- |
| The command line                | `diadraw check --lint`              |
| The web app and the desktop app | **Edit ▸ Check notation**           |
| VS Code                         | The setting `diadraw.checkNotation` |

It is off by default and changes nothing that is drawn. See
[Checking a view's notation](../guide/notation-check.md).
