# Styles and themes on the canvas

A diagram's look comes from three places: the **theme**, the **style blocks** for kinds and
tags, and the block that names one element or line. You can change all three from the canvas, and
every change lands in your text.

```diadraw example
theme brand extends dark {
  background "#101418"
  style person { fill "#08427b" stroke "#052e56" fontColor "#ffffff" }
}

theme brand

style container { fill "#438dd5" }
style tag "external" { fill "#999999" dashed true }
style relationship tag "legacy" { dashed true }
style shop.db { shape cylinder fill "#f5a623" }

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db  = container "Orders DB"
    web -> db "writes" tag "legacy"
  }
  mail = system "Mail service" tag "external"
  customer -> shop.web "places order"
  shop.web -> mail "sends receipts"
}

view main {
  include customer shop.web shop.db mail
}
```

A colour is hex, as above, or one of the web's named colours: `fill aliceblue` and
`stroke forestgreen` draw the same as `"#f0f8ff"` and `"#228b22"`.

[Themes on the canvas](themes.md) is about picking a theme and making your own, and the
[DSL reference](../dsl/styles-and-themes.md) has every selector and key.

## When to use which

| The look belongs to                           | Use                                                                                                | In the text            |
| --------------------------------------------- | -------------------------------------------------------------------------------------------------- | ---------------------- |
| A kind or a tag: "every database is orange"   | A [style block](#style-blocks), also in an element's [shared styles](#shared-styles-of-an-element) | `style database { … }` |
| The one element or line that is different     | Its [own block](#the-look-of-one-element)                                                          | `style shop.db { … }`  |
| An item that only needs a colour              | A [predefined style](#predefined-styles)                                                           | `tag "blue"`           |
| The whole diagram: background, fonts, colours | A [theme](themes.md)                                                                               | `theme ocean`          |

New elements of the kind, or with the tag, pick a style block up by themselves.

When several apply, the more specific one wins: the theme, then `*` blocks, kind blocks, the
theme's [predefined styles](#predefined-styles), tag blocks, kind-and-tag blocks, and last the
element's own block.

## Predefined styles

The quickest way to colour something is a **predefined style**. Select an element or a line and
open **Advanced** in the Properties panel. It starts with a row of swatches: grey, red, orange,
yellow, green, teal, blue, purple and pink.

| Click              | What happens                                                               |
| ------------------ | -------------------------------------------------------------------------- |
| A swatch           | The item is tagged with it, `tag "blue"` in the text, and takes its colour |
| Another swatch     | Its tag replaces the first one                                             |
| The pressed swatch | The tag is taken off                                                       |

Other tags, `external` among them, stay as they are. An element imported from draw.io keeps its
own look and shows no swatches.

```diadraw example
model {
  api = container "API" tag "blue"
  db  = database "Orders DB" tag "green"
  jobs = queue "Jobs" tag "orange"
  api -> db "writes" tag "red"
  api -> jobs "queues"
}
```

The colours come from the theme. A blue box is light blue with dark text in a light theme, and
dark blue with light text in a dark one.

A predefined style counts as a tag block. It wins over a kind's own colours, so it works on
library shapes too, and over your `*` and kind blocks. Your own tag blocks and the blocks that
name the item still win over it.

### Predefined styles of your own

A theme of your own can add more, with any keys, by giving a tag a rule:

```
theme brand extends default {
  style tag "critical" { fill "#fee2e2" stroke "#b91c1c" strokeWidth 3 }
}
```

Its swatch shows after the nine colours. A style that says more than a colour, like `critical`,
stays when you click a colour. If it sets the same colours, the click is refused and the status
line asks you to take it off first.

## The look of one element

Select one element. **Shape**, under **General**, and the controls under **Appearance** write the
block that names it, such as `style shop.web { fill "#15803d" }`.
[The look of one element](element-look.md) describes the controls, the colour picker and the
labels that say where each value comes from.

A line's own look is under **Connection style**; see
[Line ends and line styles](line-styles.md#picking-them-in-the-app).

## Shared styles of an element

Select one element and open **Advanced**. Its **Shared styles** field lists the style blocks that
apply to that element, one per line, in the order they are written:

```
container: fill=#438dd5
tag "external": fill=#999999;dashed=1
```

Each line is a selector, a colon, and the keys as `key=value`, separated by `;`. Editing the
field edits the blocks:

| You                                      | The text                                     |
| ---------------------------------------- | -------------------------------------------- |
| change a value                           | that line of the block is rewritten          |
| add a key to a line                      | the key is added at the end of the block     |
| remove a key                             | its line in the block is deleted             |
| add a line, such as `database: fill=red` | a new `style` block, after the blocks shown  |
| delete a line                            | its block is deleted                         |
| change a line's selector                 | the block's selector changes, its body stays |

A change here restyles **every** element the block applies to, not just the selected one; that
is the point. To change only this element, use [its own look](#the-look-of-one-element) instead.

### Selectors the field takes

The field takes only selectors that apply to the selected element:

| Selector                                 | Example                    |
| ---------------------------------------- | -------------------------- |
| Its kind                                 | `container`                |
| One of its tags                          | `tag "external"`           |
| Its kind, or its id, and one of its tags | `container tag "external"` |
| Every element                            | `*`                        |
| Its id                                   | `shop.db`                  |

A line with its id, such as `shop.db: fill=#fee2e2`, styles only this element, as a block in the
text. A `shape` key gives its outline, as a `shape` clause does. The field does not list that
block: it is the element's own look.

A line for another kind, or for relationships, is refused, and the status line says why:
`style person does not apply to shop.db; edit it with nothing selected`.

## Theme and styles of the document

Click an empty part of the canvas. While nothing is selected, the Properties panel shows the
document, in seven sections:

| Section        | What it holds                                                                                                                                      |
| -------------- | -------------------------------------------------------------------------------------------------------------------------------------------------- |
| **View**       | What the current view shows, and its [layout](layouts.md#setting-the-layout-from-the-canvas)                                                       |
| **General**    | The model's [title and description](element-properties.md#the-models-title-and-description), and the document's [theme](themes.md#picking-a-theme) |
| **Appearance** | [The look of the canvas](themes.md#the-look-of-the-canvas): its backdrop, **Show kind text** and **Preview export**                                |
| **Styles**     | Every [style block](#style-blocks) of the document                                                                                                 |
| **Kinds**      | Every [kind you declared](#your-own-kinds)                                                                                                         |
| **Imports**    | The [libraries and files](../libraries/importing.md#imports-in-the-diagrams-properties) that the document imports                                  |
| **Advanced**   | This view's theme and notation, and [the theme you declared](themes.md#a-theme-of-your-own)                                                        |

**Styles**, **Kinds**, **Imports** and **Advanced** start folded, and the app remembers which
sections you opened.

### Style blocks

**Styles** has one row for every style block in the document, the relationship ones too. A row
shows the block's selector and a one-line summary of its keys, such as `fill=#438dd5`.

| To                         | Do this                                                                |
| -------------------------- | ---------------------------------------------------------------------- |
| Change what a block styles | Pick or type its selector                                              |
| Change its keys            | Open the row with **▸** and use its controls, the ones an element has  |
| Remove the block           | Click **−**                                                            |
| Add a block                | Click **Add style block**, give the new row a selector, then set a key |

A selector is `*`, `relationship`, a kind, a relationship kind such as `relationship async`, or
a tag such as `tag "external"` or `relationship tag "legacy"`. A new row is written to the text
when it has its first key.

### Your own kinds

**Kinds** has one row for every [kind the document declares](../dsl/your-own-kinds.md), those for
relationships too. A row shows the kind's name and a one-line summary: what it is built on, its
shape and its look.

| To                  | Do this                                                                                  |
| ------------------- | ---------------------------------------------------------------------------------------- |
| Add a kind          | Click **Add kind**, pick what it is built on, and type its name                          |
| Rename a kind       | Type over its name. Everything that has the kind follows                                 |
| Change what it says | Open the row with **▸**: what it is built on, its shape, its compartments and its look   |
| Add a compartment   | Click **Add compartment** in the open row and name it. Then it can have a heading        |
| Remove a kind       | Click **−**. What has the kind becomes what it was built on, and its style blocks go too |

A new kind is in the text once it has a name, and then the Add palette and the **Kind** field of
an element offer it. A kind for relationships is built on `relationship`, `async` or another
relationship kind, and has no shape and no compartments.

The app says why when a change cannot be made, and leaves the text alone:

- The name is taken by another kind, a built-in one included, an element, a relationship or a
  scenario, or the text uses it as a kind already without declaring it.
- An element or a relationship has the kind, and the kind it would be built on does not fit it.
- The kind to remove is one that a view picks its elements by, or elements have it and it is built
  on nothing or on `note`.
- Elements have lines in a compartment that would go, or that would get another name.

A kind from an [imported file](../dsl/models-in-several-files.md) is listed too, and is changed in that file.

## Built-in themes

[Themes on the canvas](themes.md#built-in-themes) lists the eighteen built-in themes, from
`default` to `terminal`, and says how to pick one.

## Applying a change

A text field applies when you press Enter, or leave it after a change, and Escape puts it back.
**Shared styles**, which has several lines, applies when you leave it or with Ctrl+Enter (⌘Enter
on a Mac). A colour, a choice or a tick box applies at once.

Each change is one undo step, shared with the text editor: Ctrl+Z (⌘Z on a Mac) on either side
takes it back.

## What happens to your text

The text stays the source of truth, and the panel changes as little of it as it can:

| Change                | In the text                                                             |
| --------------------- | ----------------------------------------------------------------------- |
| A changed value       | Rewritten where it is, so comments and alignment on that line stay      |
| A removed key         | Its line is deleted. A block written on one line stays on one line      |
| A new key             | Goes at the end of its block                                            |
| A new block           | Goes after the other style blocks, or above `model` when there are none |
| A new theme statement | Goes after the theme declarations                                       |
| A renamed theme       | Its name changes wherever the text names it                             |
| A removed theme       | Its lines go, and what named it names the theme it extends              |
| A new kind            | Goes after the other kinds, or above the style blocks                   |
| A renamed kind        | Its name changes wherever the text names it                             |
| A removed kind        | Its lines and its style blocks go, and what named it names its base     |

The order you wrote things in is kept, whatever order you type them in a field. Changing the
container fill from the panel turns

```
style container {
  fill "#438dd5"   // brand blue
  stroke "#3c7fc0"
}
```

into

```
style container {
  fill "#1168bd"   // brand blue
  stroke "#3c7fc0"
}
```

## Things to know

| About                            | What to know                                                                                                                                     |
| -------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------ |
| `true` and `false`               | They show as `1` and `0` in the fields, as draw.io writes them: `dashed true` is `dashed=1`. An entry you do not change keeps the word you wrote |
| `;` in a value                   | Not possible in **Shared styles** and **Other**, where `;` separates the keys                                                                    |
| A kind's name                    | No element has one: `database = component "…"` is an error, so `style database { … }` always means the kind                                      |
| Kinds built on a kind            | A block for the kind reaches them: `style container` styles a `kind store = container` too, and `style bpmn:task` the user tasks                 |
| Several blocks with one selector | They show as several rows. The later one wins where they set the same key                                                                        |
| Where it is available            | The web app and the desktop app                                                                                                                  |

### Pools and lanes

Pools and lanes draw as swimlanes by their kind. A `bpmn:pool` or `bpmn:lane` has its name down
the left side, as BPMN tools draw it, and `style bpmn:pool { horizontal true }` puts it across
the top.

A lane that an automatic layout places is a band across the flow, so its name goes where the flow
leaves room: down the side when the flow goes right, on top when it goes down.
