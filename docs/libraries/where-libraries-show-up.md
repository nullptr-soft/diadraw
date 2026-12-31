# Where libraries show up

A document's libraries are used wherever the document is read.

| Where               | What libraries do there                                                       |
| ------------------- | ----------------------------------------------------------------------------- |
| The CLI             | `render` and `check` resolve the document's libraries; `render` draws them    |
| The language server | Completes a library's names, and warns about a name the library does not have |
| The web editor      | **Add shape** lists the built-in libraries' kinds, shapes and fragments       |
| A view              | `notation alias:name` draws the library's kinds another way                   |
| A document, a view  | `theme alias:name` picks a theme of the library                               |
| The renderer        | Draws a library's shapes, kinds and relationship kinds through its resolvers  |

## The language server

Completion offers what the document's libraries hold:

| After                       | It offers                                                    |
| --------------------------- | ------------------------------------------------------------ |
| `import "`                  | Library names                                                |
| `shape`                     | The libraries' shapes                                        |
| An alias and its colon      | That library's names                                         |
| `=`                         | Library kinds                                                |
| `-[`                        | The libraries' relationship kinds                            |
| A new line in `model { … }` | Fragments as snippets, with their parameters as placeholders |
| `notation`                  | The libraries' notations                                     |
| `theme`                     | The libraries' themes                                        |

A place with more than 400 names to offer lists each library's alias and colon instead. The names
come once something is typed.

A missing library, an unknown shape and an unknown kind are warnings. So are a notation and a theme
the library does not have, which `diadraw check` and `diadraw render` report too.

## The web editor

**Add shape** opens a list of the built-in kinds and of every built-in library's kinds, shapes,
composites and fragments. Its search field looks through them all, by name and by keyword.
[Adding a symbol](../guide/flowcharts.md#adding-a-symbol) shows the list.

| Clicked    | What it writes                                        |
| ---------- | ----------------------------------------------------- |
| A shape    | An element, and a style block that gives it the shape |
| A kind     | An element of that kind                               |
| A fragment | The fragment's text, at the end of the model          |

The first item from a library also writes the library's `import`. Undo takes the item back in one
step, and the `import` in a second.

### The order of a library's list

**Add shape** lists a library's items by category. The order depends on the items that are not
kinds: the shapes, composites and fragments.

| The items that are not kinds               | The order                                                |
| ------------------------------------------ | -------------------------------------------------------- |
| Each is in a category that holds kinds too | The categories as the manifest's `kinds` first name them |
| One is in a category without kinds         | The core's order: shapes first, then kinds               |

In the first case each category lists its kinds in the manifest's order, then its other items.

## Notations and themes

A view picks a library's notation with `notation alias:name`. A document or a view picks a
library's theme with `theme alias:name`. The web app, the desktop app and the VS Code extension
offer the notations in the theme and styles panel, under **This view's notation**.

## In a program

[DiaDraw's code](../guide/code.md#libraries-in-c) lists what a program that calls the core
asks a library for.
