# Editing properties on the canvas

An element is more than a box with a name. Its kind decides how it is drawn, `classifier`
and `description` add detail, `shape` picks an outline, tags group it for styling, `style` changes
its look and `prop` stores anything else you want to keep with it:

```
model {
  db = database "Orders DB" classifier "Postgres" tag "pii" prop "owner" "Ann"
}
```

You can write all of that in the text, but you do not have to. Select one element on the canvas
and its properties appear in a panel beside it: the inspector. Select one relationship (click its
line) and the inspector shows the relationship instead; see [Relationships](#relationships).

## The inspector

The properties panel stays beside the canvas whatever is selected, so selecting never moves the
diagram. It shows the inspector when exactly one element or one relationship is selected. With
nothing selected it shows the document: the [layout of the view](layouts.md#setting-the-layout-from-the-canvas),
the model's [title and description](#the-models-title-and-description),
then its [theme and styles](styles-and-themes.md#theme-and-styles-of-the-document); with several
items selected it says how many. For an element, the inspector's title is the
element's id.

| Field         | Writes                         | How to fill it in                                                                    |
| ------------- | ------------------------------ | ------------------------------------------------------------------------------------ |
| Id            | the identifier before `=`      | a name such as `orders`; every reference to the element follows (see below)          |
| Kind          | the kind after `=`             | `container`, `database`, `person`, … or a library's `alias:kind`                     |
| Name          | the label in quotes            | left empty, an empty label (`""`): no text of its own; type the Id to show it again  |
| Classifiers   | one `classifier "…"` per entry | comma-separated: `entity, Java`                                                      |
| Shape         | `shape …` in `style ID { … }`  | a base shape such as `cylinder` or `hexagon`, or a library's shape                   |
| Tags          | one `tag "…"` per tag          | comma-separated: `external, legacy`                                                  |
| Description   | `description "…"`              | any text                                                                             |
| Compartments  | one line under the head each   | one per line, its compartment's word first: `attribute + id: UUID`, `method + pay()` |
| Attached to   | `on …`                         | the full id of the element this one is attached to, such as a boundary event's task  |
| In groups     | `in …`                         | the full ids of the groups it belongs to, comma-separated: `finance, europe`         |
| Facts         | one `name value` clause each   | one per line, the facts its kind declares, such as `key true`; the hint lists them   |
| Style         | the keys of `style ID { … }`   | `key=value` pairs separated by `;`: `fill=#dae8fc;stroke=#6c8ebf`                    |
| Properties    | one `prop "…" "…"` per key     | one `key=value` per line                                                             |
| Shared styles | the `style` blocks that apply  | one `selector: key=value;…` per line (see [styles and themes](styles-and-themes.md)) |

In the web app, Kind and Shape suggest the built-in names as you type. Shape and Style edit the
element's own style block, the one that names it (`style orders { shape cylinder fill "#fff" }`):
the first change writes the block above the model, and clearing both removes it. Shared styles
lists the other blocks that apply. Style takes the keys the
[DSL reference](../dsl/freeform.md) lists. In a diagram imported from draw.io the
import wrote each look once, shape and all, in the block of a tag such as
`style tag "blue ellipse" { … }`; a change in the inspector goes in the element's own block, over
it.

### Sections in the web app

The web app folds the inspector into sections, so the fields you change most come first:

- An element has **General** (Label, which is the Name above, Kind, Id, Shape, Classifiers and
  Description), **Appearance** (the style editor), **Layout** (Attached to, In groups and, for a
  container in a layered view, the [Direction](layouts.md#containers) of what is inside it) and
  **Advanced** (Tags, Facts, Compartments, Properties and Shared styles).
- A relationship has **General** (Label and Arrow), **Connection style** (with the line's Start
  and End arrowheads), **Ends** (each end's role, multiplicity and the rest) and **Advanced**
  (Kind, Name, In groups, Classifiers, Tags, Facts and Properties).

Advanced and Ends start folded. Click a section's title to open or fold it: the web app remembers
which sections you opened, in this browser, for every document. Hover over a field's title to see
what the text calls it.

A colour the item does not set shows the colour the canvas draws it with, in a dashed outline
marked **Inherited**: it comes from the theme or from a style block. Picking a colour sets it on
the item, and **Inherited** in the palette (or the ×) removes it again.

### Controls in the macOS, web and Linux apps

The apps edit most fields with controls instead of text; each control writes the same text the
field above describes.

- **Kind and Shape** are lists to pick from that still take a new value typed in. Kind lists the
  built-in kinds and the kinds of the document's libraries, Shape the base shapes and the
  libraries' shapes (empty means the kind's shape).
- **Classifiers and Tags** are token fields: type an entry and a comma, and each suggests the
  classifiers or tags the document already uses.
- **Description** and **Compartments** grow with their text; Return starts a new
  line, and leaving the field applies it.
- **Style** is a visual editor. Elements get colour buttons for the fill, line and text, line width,
  line style (solid, dashed, dotted, …), rounded corners, opacity, font size, bold, italic and underline, the label's alignment
  and position, and **Kind text**, which unticked hides the kind's text beside the name
  (`[Container: Java]` shows `[Java]`, writing `kindText false`). Relationships get the line's colour, width, line style (solid, dashed, dotted,
  dash and dot, …), a double line, right-angle routing, curves and rounded corners, the start and
  end (arrows, diamonds, circles, bars, crow's foot ends, each shown with a preview) and whether
  they are filled, and the label's colour, size and position along the line (start, middle or
  end). A port also gets its side and whether its name sits inside or outside its owner. Each control
  writes one key and leaves the others as they are; setting a control back to its default (or the
  ⓧ beside a colour) removes its key. Keys without a control are kept in **Other**, as
  `key=value;…`, and **Clear style** removes the whole style.
- **Colour buttons** open a palette of preset colours: greys from white to black, then light,
  bright and dark shades of ten hues. Picking the same swatches keeps colours consistent across
  elements and diagrams. **Custom…** opens a colour picker for any other colour, and
  **Default** (**Inherited** in the web app) removes the key.
- **Properties** is a table of keys and values: edit a cell, add a row with +, or select one and
  remove it with −.

The web app differs in a few details: Tags are chips with × to remove one (Enter or a comma adds
the tag typed, Backspace in the empty field removes the last), and each property row has its own −.
Its **Custom…** turns the palette into a colour picker of its own, beside the button: a square
for saturation and brightness (arrow keys move it too), a hue slider, and a field for a hex colour
or a web colour name such as `forestgreen`. **Use** or Enter writes the colour (a name typed there
is written as the name), and **Back** returns to the swatches. A colour button shows a named
colour in its colour.
A relationship's Name field shows the
id DiaDraw derives from its ends, greyed, until you type a name.

### Applying a change

A field is applied when you press Enter or move to another field after changing it. Escape puts
the field back as it was. Clearing Shape, Description, Attached to or Style removes that
property; clearing Classifiers, Tags, Compartments or Properties removes them all.

In the description field, Enter starts a new line: leave the field to apply it (or press ⌘Enter /
Ctrl+Enter in the web app). In the properties table, Enter applies the cell.

The canvas draws the description under the label and classifiers, in smaller type, and makes the
box taller to fit it (and wider for long lines, up to 240 px; a diamond or an ellipse up to 320 px). Longer lines wrap; line breaks
and blank lines are kept. Circles, labels drawn outside the shape (actors, `labelPosition`,
`verticalLabelPosition`), drawings with their label inside, draw.io imports with a `style` of their own, and
elements drawn as boundaries around their children show the label only.

A description that spans lines is written back as a block string, one line of text per line,
indented under the element:

```
model {
  db = container "Orders DB" classifier "Postgres" description """
    Orders and their lines.

    Archived after two years.
  """
}
```

You can type it that way in the text too; `"""` opens and closes it, and the indentation the
lines share is not part of the description (see the [DSL reference](../dsl/syntax.md#lexical-rules)).

Each change is one undo step, shared with the text editor: ⌘Z on either side takes it back.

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

Click an empty part of the canvas and the properties panel shows them as the first two fields
under **General**:

| Field       | Writes                            | How to fill it in                                    |
| ----------- | --------------------------------- | ---------------------------------------------------- |
| Title       | the label after `model`           | any text on one line; empty removes it               |
| Description | `description "…"` after the title | any text; Return starts a new line, empty removes it |

The title changes as you press Return or leave the field, and the description as you leave it.
Escape puts the field back. A description of more than one line is written as a block string.
Both belong to the model, not to a view: they say nothing about how the diagram is drawn, and no
view draws them (a view's heading is a [`text`](../dsl/decorations-and-connectors.md) decoration).

## Relationships

A relationship's inspector is titled with its line as you would write it, such as
`web -> db` or `checkout = web -> db`, and has these fields:

| Field                                            | Writes                         | How to fill it in                                                                                 |
| ------------------------------------------------ | ------------------------------ | ------------------------------------------------------------------------------------------------- |
| Label                                            | the label in quotes            | any text; left empty, the line has no label                                                       |
| Arrow                                            | `->` or `<->`                  | pick one: one way, or both ways with an arrowhead at each end                                     |
| Source role                                      | `source "…"`                   | the role the source plays, such as `owner`; left empty, it has none                               |
| Source multiplicity                              | `source multiplicity "…"`      | the text at the source's end, such as `1`; left empty, that end is bare                           |
| Source navigable                                 | `navigable` or `not navigable` | pick one: an open arrowhead, a cross, or unspecified                                              |
| Source aggregation                               | `shared` or `composite`        | pick one: a hollow or filled diamond at this end, or unspecified (the kind's preset, if any)      |
| Source owned                                     | `owned`                        | owned draws the ownership dot; unspecified writes nothing (the kind's preset may still own it)    |
| Source qualifiers                                | one `qualifier "…"` per line   | one per line, such as `id: UUID`                                                                  |
| Target role                                      | `target "…"`                   | the role the target plays, such as `lines`                                                        |
| Target multiplicity                              | `target multiplicity "…"`      | the text at the target's end, such as `0..*`                                                      |
| Target navigable, aggregation, owned, qualifiers | the same on `target`           | as for the source                                                                                 |
| In groups                                        | `in …`                         | the full ids of the groups the line belongs to, comma-separated                                   |
| Classifiers                                      | one `classifier "…"` per entry | comma-separated: `HTTPS, JSON`                                                                    |
| Kind                                             | the kind in the arrow          | `async`, `uml:inherits`, …; left empty, the line has no kind                                      |
| Name                                             | `name =` before the line       | an identifier such as `checkout`; left empty, the id is derived                                   |
| Tags                                             | one `tag "…"` per tag          | comma-separated: `async, legacy`                                                                  |
| Style                                            | the keys of `style NAME { … }` | `key=value` pairs separated by `;`: `stroke=#c00;dashed=1`                                        |
| Properties                                       | one `prop "…" "…"` per key     | one `key=value` per line                                                                          |
| Facts                                            | one `name value` clause each   | one per line, the facts the line's kind declares, such as `identifying true`; the hint lists them |

Picking the arrow, or an end's navigability, aggregation or ownership, applies it at once; the
other fields apply as for elements. Changing the arrow keeps the line's kind (`->>` becomes
`<-[async]->`) and everything else on the line. When the line's own style hides the arrowhead at
the source (`startArrow none`), a note under Arrow says so and has a button that takes it back. A
`bpmn:association` says its direction in Facts instead (`towards both`).

The elements at the ends of a line are not in the inspector: to reconnect it, edit the text. An end
that a line's kind presets (`uml:composes` presets a composite source) is not shown in its pop-ups,
which show only what the line itself writes. A line's style is the style block that names it, so a
line needs a Name before it can have one. Styling a line without a name names it first, as DiaDraw
names a line a route needs: from up to four words of its label, or else from its ends (`a_b`), with
`2`, `3`, … after a name already taken. The line's `route` follows the new name. Type a Name of
your own first to choose it.

### Naming a relationship from the inspector

The Name field is the relationship's id when you gave it one (see
[Named relationships](relationships.md#named-relationships)), and empty when the id is derived from
the ends. Typing a name writes `name = ` in front of the line; clearing it deletes that again. The
line stays selected under its new id, and its `route` takes the new name (or, when you clear the
name, the line's ends), so hand-made bend points are kept. Naming the line in

```
model {
  …
  web -> db "writes"
}

view main {
  route web -> db via 200, 80
}
```

`calls` changes two places:

```
  calls = web -> db "writes"
  …
  route calls via 200, 80
```

Naming or unnaming a line can change the derived ids of other lines between the same two elements,
since their `#2`, `#3` count the unnamed lines before them. No route uses those ids, so nothing
that was routed by hand loses its route. A name that is not an identifier, or that another
relationship already has, is refused and the status line says why. So is clearing the name of a
line that a view routes or draws as connectors when other lines join the same ends: its route
could not say which line it means without it.

## What happens to your text

The text stays the source of truth, so every change in the inspector becomes a change in the
file, and the inspector writes as little as it can:

- a changed value is replaced where you wrote it, so `classifier "React" tag "edge"` stays in that
  order when you change the classifier, and a new kind replaces just the kind in the arrow;
- a cleared property is deleted together with the space before it;
- a new property is added after the last one on the line, before any `{ … }` body or comment (a
  relationship's new label goes right after its target, where labels are written);
- tags you keep stay where they are, and new tags go at the end; classifiers too, except that
  changing one of them rewrites it where it is.

Comments, alignment, the element's body and everything else in the file are left alone. If you
change a classifier from the inspector:

```
    web = container "Web app" classifier "React" tag "edge"  // storefront
```

becomes

```
    web = container "Web app" classifier "Vue" tag "edge"  // storefront
```

## Things to know

- **One item at a time.** Select a single element or relationship to edit it; with several
  selected, the panel only says how many are selected. Double-clicking a line still edits its
  label in place.
- **Renaming an element** changes its identifier and every reference to it: relationships,
  views, `pin`s, `route`s, notes and sequences, written where they are, so comments and layout
  stay. Its children move with it, and an element without a label keeps showing its id. Use the
  Id field, or **Edit ▸ Rename Element…** (F2) on the selected element or, in the text, on the
  name under the caret; in VS Code, Rename Symbol (F2) does the same. A name another element
  already has, or a keyword where the name is written, is refused and the status line says why.
  A reference the new name would hide (inside `shop`, a top-level `db` once a child of `shop` is
  renamed `db`) is written from the top level, `.db`. To move an element into another parent, drag it there on the canvas (see
  [Moving boxes](moving.md#moving-a-box-into-a-container)); adding ports is still done in the text.
- **Relationships ignore `shape` and `description`.** The inspector does not offer them, and the
  text reports them with a warning.
- **Kinds and shapes are names.** A kind or shape with spaces or other punctuation is refused,
  and the status line says why; nothing is written.
- **Style keys** cannot contain `=` or `;`, and values cannot contain `;`, as in the text.
- **A value that would be refused is outlined in red** while you type it, and the field's tooltip
  says why: an Id that is not a name or is taken, a Kind or Shape that is not a name, a Style key
  with `=` or `;`, a Shared styles line that cannot be read or does not apply to the element, a
  Compartments line whose first word is not one of the kind's compartments (a `uml:class` has
  `parameter`, `attribute` and `method`; a `container` has none), and a relationship's Name that
  is not a name or is taken. The outline goes once the value is valid.
- **Renaming or deleting** an element or a line takes its own style block along.
- **A whole kind's look** belongs in a `style` block rather than in each element's Style field:
  the inspector's Shared styles field edits the blocks that apply to the element (see
  [Styles and themes on the canvas](styles-and-themes.md)).
- **Where it is available:** the web app and the desktop app.
