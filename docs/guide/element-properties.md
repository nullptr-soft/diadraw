# Editing properties on the canvas

An element is more than a box with a name. Its kind decides how it is drawn, `classifier` and
`description` add detail, `shape` picks an outline, tags group it for styling, `style` changes
its look and `prop` stores anything else you want to keep with it:

```diadraw example
model {
  web = container "Web app" classifier "React"
  db = database "Orders DB" classifier "Postgres" tag "pii" prop "owner" "Ann" description "Orders and their lines."
  web -> db "writes"
}
```

You can write all of that in the text, but you do not have to. Select one element on the canvas,
and the [Properties panel](panels.md#the-properties-panel) beside the canvas shows its fields.

## What the panel shows

| Selected       | The panel shows                                                                                                                                                              |
| -------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Nothing        | The document: its [view, theme and styles](styles-and-themes.md#theme-and-styles-of-the-document) and the model's [title and description](#the-models-title-and-description) |
| One element    | [The element's fields](#an-elements-fields), under its label, its kind and its id                                                                                            |
| One line       | [The relationship's fields](relationship-properties.md)                                                                                                                      |
| One annotation | [Its own fields](annotating-a-view.md#editing-one)                                                                                                                           |
| Several items  | How many are selected, and nothing to edit                                                                                                                                   |

The panel stays beside the canvas whatever is selected, so selecting never moves the diagram.

## An element's fields

The fields are in four sections. **General** and **Appearance** start open, and **Layout** and
**Advanced** start folded.

Click a section's title to open or fold it. The app remembers which sections you opened, in this
browser, for every document. Hover over a field's title to see what the text calls it.

### General

| Field     | Writes                        | How to fill it in                                                                                        |
| --------- | ----------------------------- | -------------------------------------------------------------------------------------------------------- |
| **Label** | The label in quotes           | Any text. Left empty, the label is `""` and the box has no text of its own; type the id to show it again |
| **Kind**  | The kind after `=`            | `container`, `database`, `person`, … or a library's `alias:kind`                                         |
| **Shape** | `shape …` in `style ID { … }` | A base shape such as `cylinder` or `hexagon`, or a library's shape. See [its own look](element-look.md)  |

**Kind** is a list to pick from that still takes a value typed in. It has the built-in kinds and
the kinds of the document's libraries.

### Appearance

**Appearance** is the element's own look: its colours, its line, its text and, for a port, its
side. [The look of one element](element-look.md) describes its controls and its colour picker.

### Layout

| Field                          | Writes                                | How to fill it in                                                                   |
| ------------------------------ | ------------------------------------- | ----------------------------------------------------------------------------------- |
| **Direction**, for a container | `layout of … direction …` in the view | Which way what is inside it flows; see [Containers](layouts.md#containers)          |
| **Attached to**                | `on …`                                | The full id of the element this one is attached to, such as a boundary event's task |
| **In groups**                  | `in …`                                | The full ids of the groups it belongs to, comma-separated: `finance, europe`        |

### Advanced

**Advanced** starts with the swatches of the
[predefined styles](styles-and-themes.md#predefined-styles) and ends with
[Shared styles](styles-and-themes.md#shared-styles-of-an-element), the style blocks that apply to
the element.

| Field            | Writes                         | How to fill it in                                                                              |
| ---------------- | ------------------------------ | ---------------------------------------------------------------------------------------------- |
| **Id**           | The identifier before `=`      | A name such as `orders`. Every reference follows: see [Renaming an element](renaming.md)       |
| **Classifiers**  | One `classifier "…"` per entry | [Chips](#chips-and-rows), such as `entity` and `Java`                                          |
| **Description**  | `description "…"`              | Any text. See [below](#descriptions)                                                           |
| **Tags**         | One `tag "…"` per tag          | Chips, such as `external` and `legacy`                                                         |
| **Facts**        | One `name value` clause each   | One per line, the facts its kind declares, such as `trigger message`                           |
| **Compartments** | One line under the head each   | One per line, the word for its part of the box first: `attribute + id: UUID`, `method + pay()` |
| **Properties**   | One `prop "…" "…"` per key     | A row for each key                                                                             |

The hint under **Facts** lists the facts of the element's kind.

### Chips and rows

**Classifiers** and **Tags** show each entry as a chip, and **Properties** is a table of keys and
values.

| To                        | Do this                                                                             |
| ------------------------- | ----------------------------------------------------------------------------------- |
| Add a classifier or a tag | Type it, then press Enter or a comma. The field suggests the ones the document uses |
| Remove one                | Click its **×**, or press Backspace in the empty field to remove the last one       |
| Add a property            | Click **+**, then type its key and its value                                        |
| Change a property         | Edit its key or its value, and press Enter                                          |
| Remove a property         | Click its **−**                                                                     |

## Applying a change

| Field                                        | When it applies                                                                          |
| -------------------------------------------- | ---------------------------------------------------------------------------------------- |
| A field of one line                          | When you press Enter, or move to another field after changing it                         |
| **Label**                                    | The same. Shift+Enter starts a new line                                                  |
| **Description**, **Facts**, **Compartments** | When you leave the field, or press Ctrl+Enter (⌘Enter on a Mac). Enter starts a new line |
| A list, a tick box, a colour, a chip         | At once                                                                                  |

Escape puts a field back as it was. Each change is one undo step, shared with the text editor:
Ctrl+Z (⌘Z on a Mac) on either side takes it back.

A label can have several lines, in the **Label** field of an element or a relationship and in the
field that a double-click on a shape or a line opens on the canvas. In the text the line break is
`\n`: `web -> db "reads\nand writes"`.

Clearing **Shape**, **Description** or **Attached to** removes that property. Emptying
**Compartments**, or removing every chip or row, removes them all.

### Values that are refused

A value that would be refused is outlined in red while you type it, and the field's tooltip says
why. The outline goes once the value is valid.

| Field               | Refused                                                                        |
| ------------------- | ------------------------------------------------------------------------------ |
| **Id**              | A value that is not a name, or a name that is taken                            |
| **Kind**, **Shape** | A value that is not a name, such as one with spaces or other punctuation       |
| **Other**           | A key with `=` or `;` in it. A value cannot contain `;` either, as in the text |
| **Shared styles**   | A line that cannot be read, or that does not apply to the element              |
| **Compartments**    | A line whose first word is not one of the kind's compartments                  |

A `uml:class` has the compartments `parameter`, `attribute` and `method`, and a `container` has
none. When a kind or a shape is refused, the status line says why too, and nothing is written.

An edit that would put an error in the text is refused too. A message at the bottom of the canvas
says why, and nothing is written. Two examples:

- The fact `abstract true`, because the text reads `abstract` as a part of the element's look.
- A new **Kind** that does not take the compartments the element has. Clear **Compartments** first.

## Descriptions

In **Description**, Enter starts a new line. A description of several lines is written back as a
block string, one line of text per line, indented under the element:

```
model {
  db = container "Orders DB" classifier "Postgres" description """
    Orders and their lines.

    Archived after two years.
  """
}
```

You can type it that way in the text too. `"""` opens and closes it, and the indentation that
the lines share is not part of the description (see the
[DSL reference](../dsl/syntax.md#block-strings)).

The canvas draws the description under the label and the classifiers, in smaller type. It makes
the box taller to fit it, and wider for long lines: up to 240 px, or 320 px for a diamond or an
ellipse. Longer lines wrap, and line breaks and blank lines are kept.

These show the label only:

- circles;
- labels drawn outside the shape: actors, `labelPosition` and `verticalLabelPosition`;
- drawings with their label inside;
- draw.io imports with a `style` of their own;
- elements drawn as boundaries around their children.

## The model's title and description

A model can say what it is called and what it is about. Both go in the head of the `model` block,
written as an element's label and description are:

```
model "Order system" description """
  How an order goes from the shop to the warehouse.

  Owned by the checkout team.
""" {
  shop = system "Shop"
}
```

Click an empty part of the canvas, and the Properties panel shows them as the first two fields
under **General**:

| Field           | Writes                            | How to fill it in                                   |
| --------------- | --------------------------------- | --------------------------------------------------- |
| **Title**       | The label after `model`           | Any text on one line. Empty removes it              |
| **Description** | `description "…"` after the title | Any text. Enter starts a new line, empty removes it |

The title changes as you press Enter or leave the field, and the description as you leave it.
Escape puts the field back. A description of more than one line is written as a block string.

Both belong to the model, not to a view. They say nothing about how the diagram is drawn, and no
view draws them: a view's heading is a [`text`](../dsl/decorations-and-connectors.md) decoration.

## Relationships

Select one line, and the panel shows the relationship. See
[A relationship's properties on the canvas](relationship-properties.md).

## What happens to your text

The text stays the source of truth, so every change in the panel becomes a change in the file,
and the panel writes as little as it can:

| Change               | In the text                                                                     |
| -------------------- | ------------------------------------------------------------------------------- |
| A changed value      | Replaced where you wrote it: a new kind replaces just the kind, in an arrow too |
| A cleared property   | Deleted, together with the space before it                                      |
| A new property       | Added after the last one on the line, before any `{ … }` body or comment        |
| A line's new label   | Goes right after its target, where labels are written                           |
| Tags and classifiers | The ones you keep stay where they are, and new ones go at the end               |

Comments, alignment, the element's body and everything else in the file are left alone. If you
change the label from the panel,

```
    web = container "Web app" classifier "React" tag "edge"  // storefront
```

becomes

```
    web = container "Storefront" classifier "React" tag "edge"  // storefront
```

## Things to know

| About                 | What to know                                                                                                                      |
| --------------------- | --------------------------------------------------------------------------------------------------------------------------------- |
| One item at a time    | Select a single element or line to edit it. With several selected, the panel only says how many                                   |
| Deleting an element   | Its own style block goes along, as it does when you [rename it](renaming.md)                                                      |
| A whole kind's look   | It belongs in a `style` block, not in each element's **Appearance**. **Shared styles** edits the blocks that apply to the element |
| A port                | Add one with [**Diagram ▸ Add port**](relationships.md#adding-ports-and-interfaces-on-the-canvas)                                 |
| Where it is available | The web app and the desktop app                                                                                                   |
