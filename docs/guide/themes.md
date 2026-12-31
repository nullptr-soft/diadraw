# Themes on the canvas

A **theme** picks the background, the fonts and the colours every kind starts with. You can pick
one of the built-in themes for the whole document or for one view, and make your own from any of
them. Every choice lands in your text.

```diadraw example
theme blueprint

model {
  customer = person "Customer"
  shop = system "Shop"
  bank = system "Bank" tag "external"
  customer -> shop "orders from"
  shop -> bank "charges cards at"
}
```

[Styles and themes on the canvas](styles-and-themes.md) is about style blocks, which change the
look of a kind, a tag or one element. The
[DSL reference](../dsl/your-own-themes.md) has every key of a theme.

## Picking a theme

Click an empty part of the canvas. While nothing is selected, the Properties panel shows the
document.

| To                                       | Do this                                                            | In the text                     |
| ---------------------------------------- | ------------------------------------------------------------------ | ------------------------------- |
| Set the document's theme                 | Under **General**, pick or type a name in **Theme**                | `theme ocean`                   |
| Go back to the `default` theme           | Clear **Theme**                                                    | The statement is removed        |
| Give this view a theme of its own        | Under **Advanced**, pick or type a name in **This view's theme**   | `theme forest` in the view      |
| Give the view the document's theme again | Clear **This view's theme**, which then shows **Document default** | The view's statement is removed |

Both fields list the built-in themes and the themes the document declares. Type a library's
theme with its alias, as in `acme:corporate`.

**View ▸ Appearance…** has a shorter choice, **Diagram theme**. **Light** removes the document's
`theme` statement and **Dark** writes `theme dark`. A third entry shows another theme when the
document has picked one.

### This view's notation

**This view's notation**, also under **Advanced**, draws a library's kinds another way in this
view: picking `er:chen` writes `notation er:chen` in the view. The field lists the notations of
the libraries the document imports, and an empty one shows **Library default**. See
[Notations](../dsl/notations.md).

## Built-in themes

Every theme sets its own background, so a diagram looks the same in a light or a dark app and in
an exported file. Every theme after `mono` keeps each label at a contrast of at least 4.5:1
against what it sits on.

| Theme       | Background | Look                                                              |
| ----------- | ---------- | ----------------------------------------------------------------- |
| `default`   | light      | Slate grey and blue, the theme every view uses until you pick one |
| `dark`      | dark       | The default colours on a dark slate page                          |
| `mono`      | light      | Black on white with grey fills, for print                         |
| `ocean`     | light      | Cyan and teal on a pale blue-white page                           |
| `forest`    | light      | Emerald greens on a soft green-white page                         |
| `sunset`    | light      | Warm oranges and rose on a cream page                             |
| `lavender`  | light      | Violet and purple on a lilac-white page                           |
| `sand`      | light      | Earthy browns and stone greys on a warm beige page                |
| `graphite`  | light      | Neutral greys with a sky-blue accent, for technical documents     |
| `pastel`    | light      | A different soft pastel per kind, with dark text                  |
| `vivid`     | light      | A different saturated colour per kind, with white text            |
| `contrast`  | light      | Black on white with bold fills and larger text, for accessibility |
| `blueprint` | dark       | White lines on blueprint blue                                     |
| `midnight`  | dark       | Violet and fuchsia on a near-black indigo page                    |
| `aurora`    | dark       | Teal and violet on a dark sea-green page                          |
| `ember`     | dark       | Orange and red on a dark brown page                               |
| `terminal`  | dark       | Phosphor green on black                                           |
| `drawio`    | light      | draw.io's defaults, black on white in 12px Helvetica              |

A theme of your own can start from any of them: `theme brand extends blueprint { … }`.

### The draw.io theme

A diagram imported from draw.io picks `drawio`. Under it the blocks the import wrote are each
item's own look, and it is drawn as draw.io draws it, in every view. In a view, `theme drawio`
changes only its colours and fonts; see
[Diagrams imported from draw.io](../dsl/drawio-diagrams.md#the-drawio-theme).

## A theme of your own

Type a name that is not a theme yet, say `night`, into **Theme** or **This view's theme**.
DiaDraw declares it for you, starting from the theme it replaces, and picks it:

```
theme night extends dark {}

theme night
```

While the view is drawn with a theme that the document declares, **Advanced** shows that theme,
as **Theme night**, with four parts:

| Part           | What it changes                                                    |
| -------------- | ------------------------------------------------------------------ |
| **Name**       | The theme's name, one word that no other theme has                 |
| **Extends**    | The theme it starts from. Empty means `default`                    |
| **Theme keys** | The theme's own keys: its background, fonts and a few more colours |
| **Rules**      | The theme's `style` rules, for kinds and tags                      |

Built-in and library themes cannot be edited in place, and **Advanced** says so. Make your own
theme that extends one. A theme from an imported file is renamed and removed in that file.

### Renaming and removing a theme

To rename a theme, type another word into **Name**. Every view, every other theme and the document's
own `theme` statement that name it take the new name along.

**Remove theme**, below the rules, takes the theme's declaration out of the text. Whatever used the
theme takes the one it extends in its place, so the diagram keeps as much of its look as it can:

| The theme you remove    | What used it is drawn with |
| ----------------------- | -------------------------- |
| `night extends dark`    | `dark`                     |
| `night`, extending none | The `default` theme        |

The panel shows the theme that the view is drawn with. To rename or remove another one, pick it for
the view first. One **Undo** takes back a rename or a removal, in every place it changed.

### Theme keys

Each key shows by its name, such as **Font family**, **Small text size** and **Boundary text**.
Hover over a name to see its key in the text, such as `fontFamily`. The
[DSL reference](../dsl/your-own-themes.md#theme-keys) says what each key colours.

| Key                                    | Its control                                                                   |
| -------------------------------------- | ----------------------------------------------------------------------------- |
| A colour, such as **Background**       | A colour button with the preset palette, and **Custom…** for any other colour |
| **Font family** and the two text sizes | A text field                                                                  |

A key that the theme does not set shows **Inherited**: it comes from the theme it extends. The
**×** beside a colour button removes the key, so the theme falls back to that one. Keys that the
panel does not list are kept.

### Rules

**Rules** is a list like the document's [style blocks](styles-and-themes.md#style-blocks), with
one row for each rule of the theme. Pick or type a row's selector, open the row with **▸** to
change its keys, and remove it with **−**.

| A rule can name                                         | A rule cannot                |
| ------------------------------------------------------- | ---------------------------- |
| `*`, a kind, a tag, `relationship`, a relationship kind | Name one element or one line |
| Any style key but `shape`                               | Set a shape                  |

A person's `fontColor` colours its label only when a `shape` draws it as a filled box. The stick
figure's label sits on the canvas, as any label outside its shape does (an actor's, one under an
icon), and is drawn in `labelText`.

## The look of the canvas

**Appearance**, in the same panel, and the **View ▸ Appearance…** dialog change how the canvas
shows the diagram:

| Control              | What it does                                                                    | In the text                   |
| -------------------- | ------------------------------------------------------------------------------- | ----------------------------- |
| **Canvas workspace** | Makes the canvas around the diagram light or dark, or lets it follow the editor | Nothing: the app remembers it |
| **Show kind text**   | Unticked, no element writes its kind beside its name                            | `style * { kindText false }`  |
| **Preview export**   | Opens the export dialog                                                         | Nothing                       |

With **Show kind text** unticked, `[Container: Java]` shows as `[Java]`. Ticking it again takes
the block out, and a style block for a kind or an element can still turn the text on or off for
just those.

Only the diagram's theme and its styles change the colours of an exported file. **View ▸ Theme**
is the app's own light or dark look, and changes no diagram.

Fields here apply as the page on styles says under
[Applying a change](styles-and-themes.md#applying-a-change), and the text changes as little as it
can: see [What happens to your text](styles-and-themes.md#what-happens-to-your-text).
