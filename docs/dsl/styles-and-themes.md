# Styles and themes

`theme` picks the colours a document is drawn with. A `style` block gives a look to every element
of a kind, every element or line with a tag, every relationship, or one element or line:

```
theme dark

style container {
  fill "#438dd5"
  stroke "#3c7fc0"
}
style tag "external" { fill "#999999" dashed true }
style relationship async { endArrow open }   // every asynchronous flow
style component { shape hexagon }   // every component, as a hexagon
style shop.db { fill "#fee2e2" }    // one element, by its id

model { … }

view checkout of shop {
  include *
  theme default        // this view only
}
```

Five chapters carry on from this one:

| Chapter                                     | What it holds                                           |
| ------------------------------------------- | ------------------------------------------------------- |
| [Which style wins](which-style-wins.md)     | The order in which themes, kinds and blocks apply       |
| [Predefined styles](predefined-styles.md)   | The colour tags every theme has, such as `tag "blue"`   |
| [Your own themes](your-own-themes.md)       | `theme name { … }`, its keys and its rules              |
| [Your own kinds](your-own-kinds.md)         | `kind name = base { … }` for elements                   |
| [Relationship kinds](relationship-kinds.md) | `->>`, `-[kind]->` and `kind name = relationship { … }` |

## Themes

`theme` names a built-in theme, [a theme of your own](your-own-themes.md) or a library's:

| Themes                                                                         | What they are                                                                |
| ------------------------------------------------------------------------------ | ---------------------------------------------------------------------------- |
| `default`, `dark`, `mono`                                                      | The default, a dark background, and black on white with grey fills for print |
| `ocean`, `forest`, `sunset`, `lavender`, `sand`, `graphite`, `pastel`, `vivid` | Light                                                                        |
| `contrast`                                                                     | Light: black on white with larger text, for accessibility and projectors     |
| `blueprint`, `midnight`, `aurora`, `ember`, `terminal`                         | Dark                                                                         |
| `drawio`                                                                       | draw.io's own defaults, which a draw.io import picks                         |

Under `drawio` an item's blocks are its own draw.io style (see
[Diagrams imported from draw.io](drawio-diagrams.md#the-drawio-theme)). The
[styles and themes guide](../guide/styles-and-themes.md#built-in-themes) describes each theme.

| Written                           | What happens                                            |
| --------------------------------- | ------------------------------------------------------- |
| `theme dark` at the top level     | The document is drawn with it                           |
| `theme default` in a view         | That view is drawn with it: it overrides the document's |
| No `theme` statement              | Every view uses `default`                               |
| An unknown name                   | A warning, and the drawing uses `default`               |
| A second `theme` at the top level | A warning, and the last one wins                        |

## Selectors

A block starts with a selector, which says what it styles:

| Selector                                                       | What it picks                                                 |
| -------------------------------------------------------------- | ------------------------------------------------------------- |
| `*`                                                            | Every element                                                 |
| `container`                                                    | Every element of the kind                                     |
| `shop.db`                                                      | The element with that id                                      |
| `calls`                                                        | The line with that name, `calls = a -> b`                     |
| `tag "legacy"`                                                 | Every element with the tag                                    |
| `container tag "legacy"`, `shop.db tag "legacy"`               | The kind's elements, or the element, when they have the tag   |
| `relationship`                                                 | Every line                                                    |
| `relationship async`, `relationship uml:inherits`              | Every line of that [relationship kind](relationship-kinds.md) |
| `relationship tag "legacy"`, `relationship async tag "legacy"` | Every line, or every line of the kind, with the tag           |

A view's `include` and `exclude` take the same element selectors (see
[Views](views-and-scenarios.md#views-and-selectors)).

### What a name picks

A word means one thing, because a kind's name is not an id (see [Semantics](semantics.md)):

- A kind's name picks that kind and every kind built on it. `style container` reaches
  `kind store = container`, `style bpmn:task` the user tasks, and `style bpmn:event` every event.
- Any other name picks the one element or line that has it.

In a selector, `relationship` and `tag` are keywords, so no kind, element, line, scenario or
library alias may take either name. `include`, `exclude`, `align` and `pin … first` or `last` read `tag` the same way.

### Blocks that apply to nothing

| Selector                                                            | What happens                                                                     |
| ------------------------------------------------------------------- | -------------------------------------------------------------------------------- |
| A kind that is not built in, not a used library's and on no element | A warning, since the block applies to nothing                                    |
| A tag no element has                                                | The same warning. When lines have the tag, it shows `style relationship tag "…"` |

### When an element is renamed or deleted

Renaming an element renames the selector that names it, and deleting the element deletes the
block. A line's name works the same way.

A rename that undo could not reverse is refused. That is a rename onto a block's name that no
element uses as a kind, or onto a kind in use while a block names the element.

## What a block holds

Each line in a block is `key value`. The keys are the ones
[Style keys for elements](element-style-keys.md) and [Style keys for lines](line-style-keys.md)
list, and unknown keys are kept. A block only changes what it sets: the element keeps the theme's
other colours and its bold label.

A value is a string, a number, a word, a dotted name or, for a key of several numbers, numbers
joined by commas (`labelOffset 0, 10`). `true` and `false` are stored as `1` and `0`, as draw.io
writes them. Writing `1` or `0` for a key that is on or off is a warning that shows the word.

### `shape`

`shape` in an element block gives the outline: a base shape or `alias:shape`
(`style container { shape cylinder }`, `style review { shape c4:database }`).

- The block that names the element wins over the others, and all of them win over the kind's.
- In a `relationship` block it is ignored, with a warning.

### A container's frame

Blocks for a kind that has children restyle its boundary: `fill`, `stroke`, `strokeWidth`,
`dashed`, `rounded` and `fontColor`. A frame's corners are rounded unless `rounded` is `false`, or
the kind draws an icon in the corner and `rounded` is not set.

## Colours

These keys take a colour:

| Where                                    | Keys                                                                            |
| ---------------------------------------- | ------------------------------------------------------------------------------- |
| A style block                            | `fill`, `stroke`, `fontColor`, `bodyFill`, `iconBackground`                     |
| [A theme](your-own-themes.md#theme-keys) | `background`, `boundary`, `boundaryText`, `surface`, `dividerFill`, `labelText` |

| Written                                                            | What it is                                               |
| ------------------------------------------------------------------ | -------------------------------------------------------- |
| `"#dae8fc"`, `"#abc"`                                              | Hex                                                      |
| `"#dae8fc80"`, `"#abcd"`                                           | Hex with alpha                                           |
| `aliceblue`, `forestgreen`                                         | One of the 148 named colours of the web, in lower case   |
| `none`                                                             | No colour: it draws none                                 |
| `rgb(…)`, `transparent`, `currentColor`, `inherit`                 | Passed as written                                        |
| `default`, `swimlane`, `fillColor`, `strokeColor`, `light-dark(…)` | Passed as written: the words draw.io writes in an import |

SVG, PNG and PDF draw every name, and the colour buttons show it. Completion offers the names with
their hex.

Each of these is a warning:

| Written                                              | What happens                                                                                     |
| ---------------------------------------------------- | ------------------------------------------------------------------------------------------------ |
| A name in another case, `ForestGreen`                | It draws all the same. The warning shows it in lower case, as `print` and the importers write it |
| A word that names no colour, `forrestgreen`          | The warning has the name it most likely misspells: did you mean forestgreen?                     |
| Hex without its `#`, `"438dd5"`                      | A warning                                                                                        |
| A name after `#`, `"#Orange"`, as PlantUML writes it | A warning                                                                                        |
| A colour that names an address, such as `url(…)`     | It is not drawn                                                                                  |

A colour name is not a colour tag: `fill red` is `#ff0000`, while `tag "red"` takes the theme's red
look (see [Predefined styles](predefined-styles.md)).

## Where the statements go

`style` and `theme` are top-level statements, and `theme` may also appear in a view. Inside
`model { … }` they stay ordinary names.

`print` writes theme declarations first, then the chosen theme, then
[kind declarations](your-own-kinds.md), then the style blocks in order, one `key value` per line.
