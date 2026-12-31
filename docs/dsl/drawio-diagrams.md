# Diagrams imported from draw.io

A diagram imported from draw.io is written as any [freeform diagram](freeform.md) is, with its
looks in style blocks. It picks the `drawio` theme. The importer writes each look it meets once,
shape and all, as a block for a tag named by the look's colour and shape, and tags the items that
have it:

```
theme drawio

model {
  a = process "Billing" tag "blue ellipse" prop "drawio.id" "2" prop "drawio.style" "ellipse;fillColor=#dae8fc;strokeColor=#6c8ebf;"
  b = process "Ship" tag "blue ellipse" prop "drawio.id" "3" prop "drawio.style" "ellipse;fillColor=#dae8fc;strokeColor=#6c8ebf;"
  a_b = a -> b "paid" tag "black line" prop "drawio.id" "4" prop "drawio.style" "endArrow=classic;"
}

style tag "blue ellipse" {
  shape ellipse
  fill "#dae8fc"
  stroke "#6c8ebf"
}

style relationship tag "black line" {
  endArrow classic
}

style a_b {
  labelAt -0.5
}
```

What only one item has goes in a block that names it: where its label or its box is, and its
label's own runs of bold and strike-through.

## What the import writes

| In the text                             | What it is                                                                                                               |
| --------------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| A tag block                             | One look. A look on two shapes is two blocks, so a tag's name says the shape                                             |
| A tag with a number, `"blue ellipse 2"` | The second of two looks of one name                                                                                      |
| A block that names an item              | The six keys an import writes there: `labelAt`, `labelOffset`, `anchor`, `anchorOffset`, `fontRuns` and `lineFontStyles` |
| A line's name, such as `a_b`            | The name an import gives a line that needs a block of its own                                                            |
| `drawio.id`                             | The cell's id, for the export. It does not change how the item is drawn                                                  |
| `drawio.style`                          | draw.io's string as it was, for the export                                                                               |

An import writes its style blocks last, after the model and its views, so the diagram comes first.
**Format source** (**Format Document** in VS Code) leaves them there. A whole-file reprint in
canonical order (`diadraw format`, or a canvas edit that reformats the file) moves them back to
the top.

## The drawio theme

Under the `drawio` theme, or a theme the document declares that extends it, the tag and
kind-and-tag blocks of an item are its own draw.io style, with the blocks that name it over them.

| An item                                     | How it is drawn                                                                                                       |
| ------------------------------------------- | --------------------------------------------------------------------------------------------------------------------- |
| With such a look of its own                 | The draw.io way, white fill and black line where the blocks say nothing, in every view, whatever theme the view picks |
| A container with such a look                | As its own shape, instead of a dashed boundary                                                                        |
| With no such tag, such as one added by hand | With the theme's look. A block that names it changes only what it says                                                |

A tag block that no item has is a warning. In a document with another theme a tag block restyles
the theme's look, as every block does.

## Importing without draw.io properties

Importing without draw.io properties leaves every `drawio.*` property out.

| Where                                | How                                   |
| ------------------------------------ | ------------------------------------- |
| On the command line                  | `--drawio-properties drop`            |
| In the apps' import dialog           | **Keep draw.io properties**, unticked |
| Where VS Code asks in a list instead | **Leave out draw.io properties**      |

- The diagram draws the same, but for the type line of a cell from draw.io's C4 palette, which
  still reads `drawio.style`.
- The export gives the cells new ids, and writes a style made from each look.

A diagram imported with them can lose them later: see
[Removing import properties](../guide/import-properties.md).

## A file from an older import

A file imported when an import still kept looks on its declarations reports one error. It asks
to import the diagram again, or to mend the file by hand:

1. Write `theme drawio` at the top.
2. Move each `shape`, and what items share, into the block of their tag.
3. Move what one item has into the block that names it.
