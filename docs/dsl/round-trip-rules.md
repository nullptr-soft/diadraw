# Round-trip rules

Five rules say how the text comes through a canvas edit or an import:

| Rule                                                 | What it says                                                                                                                                                                                   |
| ---------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **1. Lossless parse**                                | The tree keeps comments and whitespace                                                                                                                                                         |
| **2. Semantic edits become text patches**            | A canvas add, rename or reconnect changes the smallest span of text at the right place                                                                                                         |
| **3. Geometric edits become hints, not coordinates** | A drag writes `pin`, `align` or `order` (in a layered view, past the first or the last layer, `pin … first` or `last`), except into or out of a container, where the layout places the element |
| **4. Freeform items still live in text**             | Notes, text, boxes, legends and the arrows between them are view-level items: `note`, `text`, `box`, `legend`, and `memo -> api`                                                               |
| **5. Importers, not compatibility**                  | PlantUML, Mermaid, Structurizr and draw.io are imported into the model. Their syntax is not parsed natively                                                                                    |

The rest of this chapter says what the second and third rule mean for each kind of edit.
[Notes and decorations](decorations-and-connectors.md) has the freeform
items.

## Reconnecting a line

Reconnecting rewrites only the moved endpoint. It is written as the shortest reference that
resolves to the new element from where the relationship is declared, or from the top level
(`.db`) when no other does.

A `route` by the line's ends is written by its new ends, and a named relationship keeps its id and
its `route name`. Derived ids are derived again, so parallel relationships may renumber. A route's
`from` or `to` for the moved end goes, and with it a route that says nothing else.

[Reconnecting a line](../guide/relationships.md#reconnecting-a-line) in the user guide has the
steps.

## Editing properties

### An element's properties

Editing an element's properties in the Properties panel (kind, label, `classifier`, `tag`,
`description`, `prop`) rewrites just the clauses that changed. Its **Shape** field and the
controls under **Appearance** edit the block that names it.

| A value that is | What happens to it                                 |
| --------------- | -------------------------------------------------- |
| Changed         | It is replaced where it is written                 |
| Cleared         | It is deleted                                      |
| New             | It is appended after the declaration's last clause |

So comments, clause order and the element's body stay as they were (see
[Editing properties on the canvas](../guide/element-properties.md)).

### A relationship's properties

A relationship's label, `classifier`, `->` and its kind, `tag` and `prop` are edited the same way.
Its style is the block that names it, and a line without a name is named first (see
[A line that is named for you](references-and-diagnostics.md#a-line-that-is-named-for-you)).

A new name is written as `name = ` before the line (or deleted with it). Every `route` of the line
follows:

- A new name is written as the route's.
- A route by a name that goes is written by the line's ends.

### Style blocks and themes

Style blocks and themes edited from the canvas work the same way, entry by entry:

| What is edited                 | What happens in the text    |
| ------------------------------ | --------------------------- |
| A changed value                | It is rewritten in place    |
| A dropped key                  | Its entry is deleted        |
| A new key                      | It is appended to its block |
| A new block or theme statement | It goes next to its kind    |

Two edits are about a declared theme as a whole:

- A new name changes only that word: in the declaration, in every `theme` statement and in every
  `extends` that names it. A name that a `theme` or an `extends` already has, though nothing
  declares it, is refused.
- Removing the theme deletes its declaration, with the comments inside it and at the end of its
  line. Comments above it stay. Each `theme` and
  `extends` that names it names the theme it extends instead. When it extends none, the statement or
  clause goes, and a view that would then take the document's theme says `theme default`. Where a
  place then has no known theme, the statements that the removed one overrode go too. A theme
  that lacks its `}` is not removed.

See [Styles and themes on the canvas](../guide/styles-and-themes.md).

### Kinds

A [kind the document declares](your-own-kinds.md) is edited from the canvas entry by entry too: a
changed base, shape, key or compartment is rewritten in place, one with a new name included, a
dropped one is deleted, and a new one is appended to the kind's block. A new kind goes after the
others.

- A new name changes only that word: in the declaration, in the elements and lines of the kind, in
  the kinds built on it, in the style blocks for it and in the views' statements that pick elements
  by it. A name that something in the text gives as a kind already, though nothing declares it, is
  refused.
- Removing the kind deletes its declaration, with the comments inside it and at the end of its
  line, and the style blocks for it, a theme's included. Comments above it stay. The elements,
  lines and kinds that name it name its base instead, and a line of a kind built on `relationship`
  is written as a plain one.
- A kind is not removed when a view picks elements by it, since the view would then show others,
  when elements have lines in a compartment that only it declares, or when elements have it and it is
  built on nothing or on `note`, which they cannot be instead.
- Compartments in a new order are not moved: the text is printed afresh, without its comments.

See [Your own kinds in the properties](../guide/styles-and-themes.md#your-own-kinds).

### Imports

An `import` line is written, changed and removed on its own:

- A new library goes on the line after the last library, and a new file on the line after the last
  file. The first library goes after the last file, and the first file after the last library. The
  first import of all goes above the first statement and the comments right above that.
- A new alias changes the `as` of the import and the alias in each name of the library: kinds,
  shapes, themes and notations. The library's own alias is written without an `as`. An alias that
  the text gives a library already, though nothing imports it, is refused.
- New versions change only the import's text in quotes.
- Removing an import deletes its line, with the comment at its end. Comments above it stay. A
  library stays while the text names something of it, and a file while the text names something of a
  library that only this file imports, or while the text without it would have a new error or
  warning, such as an element that nothing declares.
- A file is imported only when it can be read, has no error and declares nothing that the document
  has already.

See [Imports in the diagram's properties](../libraries/importing.md#imports-in-the-diagrams-properties).

## Editing a scenario's steps

A scenario's steps edited from the **Steps** panel or a sequence view's canvas change only the
lines of the steps the edit is about:

- A changed step is rewritten on its line, keeping its indentation and a trailing comment.
- A new step is a line of its own.
- A moved step takes the comments above it along.

When the block does not put each step on a line of its own (for example a frame on one line or a
block comment), it is printed afresh instead, without the comments inside it, and the app says so.
See [Editing a sequence diagram's steps](../guide/scenario-steps.md).

Two edits are about the scenario as a whole:

- A changed title changes only the quoted text after `scenario`. A title that is empty or the
  scenario's own name is not written.
- Removing the scenario deletes its declaration and every view of it, with the comments inside them
  and at the end of their lines. Comments above them stay. It is refused while the declaration has an
  error or one of the views lacks a `}`, because they can then hold lines that the model doesn't have.

## Moving an element into another container

Moving an element into another container on the canvas cuts its declaration and writes it last in
the new container's body, or in the model block. The comment at the end of its line goes with it,
and so do the comment lines, or the block comment, right above it.

### The references

| A reference                                                                                            | What happens to it                                                                                                         |
| ------------------------------------------------------------------------------------------------------ | -------------------------------------------------------------------------------------------------------------------------- |
| Names the element or something inside it, is written inside it, or is one that its name would now hide | It is written again as the shortest reference that resolves from where it stands, or from the top level when no other does |
| Still resolves                                                                                         | It stays as written                                                                                                        |

A rename and a new element write the references their name would hide the same way.

When the text cannot be changed in place this way (a view names a scenario inside the element),
the move is refused rather than printing the whole file. See
[Moving a box into a container](../guide/moving.md#moving-a-box-into-a-container).

### The hints

The layout places the element in its new container, so the hints that placed it before go, in
every view that drew it where it was:

- Its `pin`.
- Each `pin` between it, or what it holds, and what stayed behind.
- Their names in an `align` or `order` that also names something that stayed.

The `pin … at` lines of what it holds stay, since they count from its corner. Only the lines about
it change. Sequence views keep theirs.

| A `layout fixed` view             | What it does                                                                                                                                                    |
| --------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| The one the element is dropped in | Pins the element                                                                                                                                                |
| Another one                       | Writes the size the element's `pin` had as a `size`, and loses the bend points of the lines between what the element holds, which were drawn round where it was |

## A line with an error

A line with an error keeps its error.

- It goes whole with the block it is in (a scenario with one is not removed), or when its statement is only about what an edit deletes
  or hides.
- Otherwise only names in it change: those of what an edit renames, moves, deletes or hides.

## Edits that are refused

A move that cannot be written in place is refused, as above. So are these:

- Any other edit whose text would not say what the edit does, such as an element that hides the
  name of a line a view routes to.
- In a text with an error, an edit that can only be made by writing the whole file again. The
  message names the line and the error to mend.
- In any text, an edit that would add an error.
- An edit that would change an imported item, which is not written into the file. The message
  names the file that declares it (see
  [Models in several files](models-in-several-files.md)).

## Dragging

A drag along a box's own layer writes `order` with the boxes it passed and the one it now lies
beside:

- It keeps the pins along the flow and the alignments along the layer.
- It takes the box out of the other `order` lines, and out of an `align` across the layer.
- It goes into the last `order` that named the box, when that line has room for it there.

See [Placing by the neighbours](../guide/moving.md#placing-by-the-neighbours).

A note, text or legend, or a box placed at a point, is the exception. It is placed after the
layout, so a drag pins it with its own `at X, Y`, or attaches a note, text or legend that is
dropped on an element (see
[Notes and decorations](decorations-and-connectors.md#on-the-canvas)).
