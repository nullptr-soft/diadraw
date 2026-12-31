# The look of one element

An element takes its look from the theme and from the style blocks for its kind and its tags. Its
own look goes in the style block that names it, and the Properties panel writes that block for
you.

```diadraw example
style shop.db {
  shape cylinder
  fill "#f5a623"
  strokeWidth 3
}

model {
  shop = system "Shop" {
    web = container "Web app"
    db = container "Orders DB"
    web -> db "writes"
  }
}

view main {
  include shop.web shop.db
}
```

Select one element. **Shape** is under **General** in the
[Properties panel](element-properties.md), and the rest of its look under **Appearance**.
[Styles and themes on the canvas](styles-and-themes.md#when-to-use-which) says when a style block
for a kind or a tag is the better place, and [Line ends and line styles](line-styles.md) covers
a line's look.

## Shape

**Shape** takes a base shape such as `cylinder` or `hexagon`, or a library's shape, and writes
`shape …` into the element's block. It is a list to pick from that still takes a name typed in: the
base shapes and the shapes of the document's libraries. Empty means the kind's own shape.

## Appearance

Each control writes one key of the element's block and leaves the other keys as they are.

| Group                | Controls                                                                                                                                        |
| -------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------- |
| The box              | **Fill**, **Line**, **Line width**, **Line style**, **Rounded**, **Opacity**                                                                    |
| **Text**             | **Text colour**, **Size**, **Style** (bold, italic, underline), **Kind text**, **Align**, **Vertical**, **Label beside**, **Label above/below** |
| **Port**, for a port | Its **Side**, and whether its **Name** sits inside or outside its owner                                                                         |

Hover over a control's title to see its key in the text, such as `strokeWidth`.

| To                             | Do this                                                                                       |
| ------------------------------ | --------------------------------------------------------------------------------------------- |
| Hide the kind beside the name  | Untick **Kind text**: `[Container: Java]` shows `[Java]`, and the block gets `kindText false` |
| Set a key that has no control  | Type it into **Other**, as `key=value;…`                                                      |
| Remove the element's own block | Click **Clear style**                                                                         |

### Where a value comes from

Each key has a label that says where its value comes from:

| Label        | The value comes from                                |
| ------------ | --------------------------------------------------- |
| **Override** | The element's own block                             |
| **Kind**     | A style block for its kind, or the kind's own look  |
| **Tag**      | A style block for one of its tags                   |
| **Shared**   | Another style block that applies, such as `style *` |
| **View**     | The theme that this view picks                      |
| **Theme**    | The document's theme                                |

The button beside the control changes with the label:

| Button | What it does                                                                                |
| ------ | ------------------------------------------------------------------------------------------- |
| **+**  | Overrides the key for this element: it opens the control, and the value you pick is written |
| **↶**  | Takes the override out. Hover over it first to see the value the key goes back to           |

Setting a control back to its default takes its key out too.

## Colours

A colour that the element does not set shows the colour the canvas draws it with, marked
**Inherited**: it comes from the theme or from a style block. A colour button opens a palette.

| In the palette | What it does                                                                               |
| -------------- | ------------------------------------------------------------------------------------------ |
| A swatch       | Sets the colour: greys from white to black, then light, bright and dark shades of ten hues |
| **Custom…**    | Turns the palette into a picker for any other colour                                       |
| **Inherited**  | Removes the key, so the colour comes from the theme or a style block again                 |

Picking the same swatches keeps colours consistent across elements and diagrams.

### Any other colour

| In the picker     | What it does                                                        |
| ----------------- | ------------------------------------------------------------------- |
| The square        | Picks the saturation and the brightness. The arrow keys move it too |
| The slider        | Picks the hue                                                       |
| The field         | Takes a hex colour, or a web colour name such as `forestgreen`      |
| **Use**, or Enter | Writes the colour                                                   |
| **Back**          | Returns to the swatches                                             |

A name typed in the field is written as the name, and the colour button shows it in its colour.

## What the panel writes

| When                                   | In the text                                              |
| -------------------------------------- | -------------------------------------------------------- |
| The first change to the element's look | Its block is written above the model                     |
| A control goes back to its default     | Its key is removed, and the block goes with its last key |
| The element is renamed                 | The block follows the new name                           |
| The element is deleted                 | The block is deleted too                                 |

In a diagram imported from draw.io, the import wrote each look once, shape and all, in the block
of a tag such as `style tag "blue ellipse" { … }`. A change in the panel goes in the element's own
block, over it.
