# Freeform diagrams

Not every drawing has a notation. For a sketch, a room plan or a slide, put boxes where you want
them and give them the look you like. The view says `layout fixed`, and nothing moves by itself.

```diadraw example
style idea {
  fill "#fff2cc"
  stroke "#d6b656"
  rounded true
}

style plan {
  shape cloud
}

style ship {
  shape hexagon
  fill "#d5e8d4"
  stroke "#82b366"
}

model {
  idea = process "An idea"
  plan = process "Talk it over"
  ship = process "Do it"

  idea -> plan
  plan -> ship
}

view sketch {
  include *
  layout fixed
  pin idea at 20, 90 size 130, 60
  pin plan at 220, 20 size 170, 110
  pin ship at 460, 90 size 130, 70
  note "Still open: when?" at 230, 180
}
```

## Drawing one

1. Click an empty part of the canvas. In Properties, under **View**, set the layout to **Fixed**.
2. Add boxes with **Add shape**, and drag them into place.
3. Drag a corner to change a box's size, and the round handle off its top right corner to
   turn it.
4. Drag the round handle at a box's side to another box to connect them.
5. Drag a handle on a line to bend it.

Everything you do is written into the text, which you can ignore.

## What you can use

| To                                         | See                                                             |
| ------------------------------------------ | --------------------------------------------------------------- |
| Move, resize and bend exactly              | [Drawing by hand in fixed views](fixed-views.md)                |
| Line boxes up                              | [The grid](grid.md) and [Alignment guides](alignment-guides.md) |
| Give a box a colour or another shape       | [The look of one element](element-look.md)                      |
| Pick a shape by its name                   | [Base shapes](../dsl/base-shapes.md)                            |
| Give a line dots, curves or other ends     | [Line ends and line styles](line-styles.md)                     |
| Write text, notes and frames on the canvas | [Annotating a view](annotating-a-view.md)                       |
| Put shapes in a frame with a title         | [Grouping shapes](grouping.md)                                  |

## When to let DiaDraw lay it out

A drawing that keeps changing is easier without `layout fixed`: a new box then finds its own place,
and the others make room. You can still say where one box goes. See [Moving boxes](moving.md).

## Next

- **File ▸ Examples… ▸ C4 ▸ Freeform notes** puts a note at a place of its own.
- [Import and export](import-export.md#drawio) reads draw.io's files, which keep their places.
