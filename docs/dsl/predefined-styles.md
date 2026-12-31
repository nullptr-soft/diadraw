# Predefined styles

Every built-in theme gives a look to the colour tags `grey`, `red`, `orange`, `yellow`, `green`,
`teal`, `blue`, `purple` and `pink`, so a tag is all an element or a line needs to take one:

```
model {
  api = container "API" tag "blue"
  db  = database "Orders DB" tag "green"
  api -> db "writes" tag "red"
}
```

## What an item takes

| Item       | What it takes                           |
| ---------- | --------------------------------------- |
| An element | The colour's fill, line and text colour |
| A line     | The colour's line and label colour      |

The shades come from the theme:

| Theme                           | Shades                             |
| ------------------------------- | ---------------------------------- |
| Built in, on a light background | Light fills with dark text         |
| Built in, on a dark background  | Dark fills with light text         |
| One you declare                 | The shades of the theme it extends |

`external` says what an element is (an external system), so it is not offered as a style.

## Where they come in the order

The predefined styles are the theme's tag rules without a kind: `style tag "blue" { … }` and
`style relationship tag "blue" { … }` in it.

They apply at the tag step of the document's order: over a kind's look and the document's `*` and
kind blocks, under its tag blocks and the blocks that name the item.
[A theme's tag rules](which-style-wins.md#a-themes-tag-rules) has the whole rule.

So `style container { fill … }` does not hide a blue container, and a document's own
`style tag "blue"` restyles it.

## Labels outside a shape

A style's text colour is for text on its fill. A label drawn on the canvas, such as a person's name
under the figure or an icon's, takes another colour:

| The document                                                                          | The label's colour      |
| ------------------------------------------------------------------------------------- | ----------------------- |
| Gives the item a `fontColor` without the predefined style: a `*`, kind or tag block's | That `fontColor`        |
| Gives it none                                                                         | The theme's `labelText` |

## Predefined styles of your own

[Your own theme](your-own-themes.md) adds predefined styles of its own, with any keys, and changes
a built-in one by restating it:

```
theme brand extends default {
  style tag "critical" { fill "#fee2e2" strokeWidth 3 }
}

theme brand
```

## On the canvas

The Properties panel shows the predefined styles of the view's theme as swatches, at the start of
**Advanced**. It shows those for elements when an element is selected, and those for lines when a
line is.

| Click                                                                                           | What happens                                                |
| ----------------------------------------------------------------------------------------------- | ----------------------------------------------------------- |
| A swatch                                                                                        | The selection is tagged with that style                     |
| The swatch of the style the selection has                                                       | The style is taken off                                      |
| A swatch, when the selection has a style that says more than a colour and sets the same colours | The click is refused, and says to take that style off first |

The new style takes the place of the other styles that only set colours and set one of the same
keys. A colour replaces a colour, and a style that only dashes the line stays.

- A style that says more than a colour, such as `critical` with its wide outline, is never taken
  off by another.
- Other tags stay.
- An item drawn with a draw.io import's own look, the blocks the importer wrote for it, shows no
  swatches.

Completion after `tag "` offers the styles too, on a declaration and in a `style … tag`, and those
for lines on a line. The guide shows the swatches in
[Predefined styles](../guide/styles-and-themes.md#predefined-styles).
