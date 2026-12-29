# Completing as you type

The text pane offers what fits where the caret is, as you type: the statements a block takes, an
element's clauses, the kinds an element can be, the names of the elements you can reach from
there, a style key's values, the libraries an `import` can name, and more. Every app does the same, as
the list comes from one engine in DiaDraw's core: the web app, the desktop app,
the Confluence macro's editor and, through the language server, VS Code. The design is in
[one completion engine for every editor](../decisions/one-completion-engine-for-every-editor.md).

## When the list opens

The list opens by itself, under the word being typed, when something fits there:

- after `:`, `.`, `=`, `[`, `"` or a space, where a new part of a statement starts (a library's
  kinds after `uml:`, an element's members after `shop.`, a kind after `=`, a line's kind after
  `-[`, a library after `import "`, the next clause after a space);
- at the first letter of a word.

Ctrl+Space opens it wherever the caret is (⌥Esc works too on a Mac). Typing on filters it, best first; it closes when the caret leaves the word,
at a line break, or when nothing fits any more.

| Key                      | What it does                                    |
| ------------------------ | ----------------------------------------------- |
| ↑ and ↓                  | Select the item above or below (round the list) |
| Page Up and Page Down    | Move the selection a page                       |
| Enter or Tab, or a click | Write the selected item over the word           |
| Esc                      | Close the list                                  |

An item replaces the whole word the caret is in, also the part after the caret. A library's
fragment writes its fields, and the first one is selected for you to type over.

## What it offers where

- **At the start of a statement**: the statements the block takes (`model`, `view`, `style`, …
  at the top; `include`, `layout`, `notation`, … in a view), and the names of the elements a
  statement in a model can start with.
- **After `=`**: the kinds an element can be declared as, your own and those of the libraries the
  document uses (`uml:class`, `aws:lambda`), each with what it is drawn as.
- **After a declaration's kind**, or on a line indented under it: the clauses not written yet
  (`description`, `tag`, `in`, …), and a class's compartment words (`attribute`, `method`). A
  line indented under any other statement goes on with it too, so nothing that starts a
  statement is offered there.
- **After an arrow**: the elements a line can reach, by the shortest name that reaches them from
  where the line is. After a `.` that starts a name, the top-level elements, named from the top
  level (`.db`).
- **In a view**: the elements and kinds `include` and `exclude` take, the layouts and their
  options, the themes and the notations.
- **In a style block**: the keys the block styles (`side` only where ports are styled, `labelAt` where lines or
  ports are) and, after a key, its values (`shape` lists the shapes, `endArrow` the line ends,
  `labelAt` `start`, `middle` and `end` for a line and `inside` and `outside` for a port). A style block's selector
  takes kinds, elements, tags and named lines; a named line's rule takes a line's keys.
- **In a scenario**: the step words, the frames, the participants after `activate`,
  `deactivate`, `destroy`, an arrow, `new`, `over` and `left of` or `right of`, with `lost` and
  `found` where a message's end may be one; after `new`, only the participants that have not
  taken part yet.
- **In `import "…"`**: the libraries there are, by name without a range; picking one writes
  the alias DiaDraw gives it too (`import "flowchart" as fc`), unless the line has an `as` or the
  document already writes the library's kinds under its own name.
- **In `tag "…"`**: the tags the document uses.

The list follows the language's rules: it leaves out what the text would refuse or warn about,
such as a look on a declaration, a removed spelling, a relationship kind after `=`, or a
participant that `new` cannot create. A few rules that hang on the order of a scenario's steps
are left to the diagnostics, such as naming a participant destroyed above.
