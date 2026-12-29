# Annotating a view

A view can carry things that belong to it and not to the model: a note beside an element, a
line of text such as a title, a dashed box around a few elements, and a legend of what the view
draws. They are drawn only in the view they are written in, and the model's elements and
relationships know nothing of them (see
[Decorations and connectors](../dsl/decorations-and-connectors.md) for the lines they write).

## Adding one from Add shape

In the web app and the desktop app, **Add shape** lists them under **Annotate**, after
**Common shapes**, each drawn as the canvas draws it. Searching for "note", "box" and so on finds
them too. Clicking one adds it to the view on the canvas, as one change that Undo takes back:

- **Note** goes beside the selected element, joined to it by a dashed line
  (`note "Note" right of lint`). With no element selected, or several, its top-left corner goes in
  the middle of what the canvas shows (`note "Note" at 587, 136`).
- **Box** goes around the selected elements (`box "Box" around lint unit e2e`). With nothing
  selected its top-left corner goes in the middle of what the canvas shows, 240 by 160 units
  (`box "Box" at 587, 136 size 240, 160`).
- **Text** and **Legend** go where the view puts them by default.

A view the text does not write yet, such as the `default` view of a model with no `view` block,
is written out at the same time, with the new line in it.

## Editing one

Select a note, text, box or legend on the canvas and the properties panel shows its own fields
under **In this view only**: its text (a legend has none, as it lists what the view draws) and
its look, the fill, line and text colours, the font size, bold (not on a legend) and italic. A look's
field left empty takes its look from the theme. Each change of the look writes the line's `{ … }`
block in the text, in that view only:

```
note "Retries twice" right of lint { fill "#ffe0e0" bold true }
```

A box's label left empty goes away (`box around lint unit e2e`), as a box needs none; a note's
or a text's text stays as it was.

A note repeated in several views is a line in each of them, and editing one leaves the others as
they are. A remark that belongs to the model, shown in every view of it, is an element instead:
a notation's comment such as `uml:comment` or `bpmn:annotation`.
