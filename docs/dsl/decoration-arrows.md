# Arrows to and from decorations

An arrow is a line from a note, text, box or legend to an element, or to another of them: a note
pointing at the element it explains, a caption pointing at a box, two notes linked. Like the
decorations it joins, it belongs to the view, and the model and its exports know nothing of it.

```
view checkout of shop {
  include *
  note memo "Eventually consistent" below db
  text title "Checkout"
  memo -> api                                        // a note to an element
  memo -> web                                        // and to another: one arrow each
  title -> memo { dashed false startArrow classic }  // two decorations, a head at each end
  plain = title -> db { endArrow none }              // a plain line, with a name
}
```

## Writing an arrow

An arrow is written in the view as a relationship is in the model, with no keyword: `memo -> api`,
or `plain = title -> db` with a name. A view's statement that starts with a name and `->` is an
arrow. It may go on over lines indented under its first, as any statement does.

### Its ends

- Each end is a decoration's name in the view or an element the view draws.
- At least one end is a decoration: between two elements, write the relationship in the model.
- A decoration needs a name to be an end. The name may be written below the arrow, as the view's
  statements may come in any order.
- A decoration's name comes before an element's id of the same name, which is warned about where
  the decoration is written.
- An element end may be read from the top level, as `.db`, as a relationship's may.
- With the dot, an arrow reaches an element that shares a decoration's name: `t -> .memo`.

The arrow has an optional name (`plain = title -> db`), as every decoration does, but it is never
an end itself. An arrow's name never hides an element of the same id.

### Its heads

An arrow is written with `->` alone, which draws a head at its end. `startArrow` and `endArrow` in
its look set the heads. The other arrows of the language are errors here:

| Written              | The error shows                                       |
| -------------------- | ----------------------------------------------------- |
| `<->`                | `{ startArrow classic }`                              |
| `->>` or `-[kind]->` | the look that sets the heads, as an arrow has no kind |

## How it is drawn

An arrow is drawn after the layout and after the other decorations, so it never moves an element.
It is a straight line between the outlines of its ends, along the line between their middles. It
is drawn in the theme's frame colour, dashed as a note's line is, over the elements.

Its look takes `stroke`, `strokeWidth`, `dashed` (`dashed false` for a solid line), `dashPattern`,
`opacity`, `startArrow` and `endArrow` (the heads a line takes, `none` for none). Any other key is
a warning and is left out.

The SVG gives an arrow the class `dd-decoration dd-arrow` and its `data-decoration` index. The
draw.io export leaves arrows out for now.

## Warnings and errors

| Written                                                          | What happens                                                               |
| ---------------------------------------------------------------- | -------------------------------------------------------------------------- |
| An end that names a relationship, or another arrow               | An error                                                                   |
| The same arrow twice                                             | A warning                                                                  |
| An arrow already written the other way (`b -> a` after `a -> b`) | A warning: for a head at each end, give the first `{ startArrow classic }` |
| An arrow between a note and the element it is placed beside      | A warning: the note draws its dashed line there already                    |
| An arrow between a box and an element it is drawn around         | A warning: it has no room to be drawn                                      |
| An end at an element the view does not draw                      | A warning, and the arrow is not drawn                                      |

## On the canvas

- A click near an arrow's line selects it, and Delete removes it.
- A selected arrow has a handle on each end: drag one onto an element or another decoration to
  move that end there.
- A selected note, text, box or legend has a handle on its right: drag it onto an element or
  another decoration to draw an arrow there.
- Drag an element's handle onto a decoration to draw an arrow from the element.

### When an end is named, renamed or removed

- A decoration without a name is given one (`note1`, `text1`) when it becomes an end.
- Removing a decoration removes the arrows that end at it.
- Renaming a decoration in Properties renames the ends of its arrows. A decoration keeps a name
  while an arrow ends at it.
- Removing an element removes the arrows that end at it, or at a decoration attached to it or
  framing it.
