# Completing as you type

As you type in the text pane, a list under the caret offers what fits there: the statements a
block takes, an element's kinds and clauses, the names of the elements you can reach, a style
key's values, the libraries an `import` can name. Pick an item, and DiaDraw writes it for you.

## Try it

Put the caret on an empty line inside a `model { }` block.

1. Type `shop =`. The list opens with the kinds an element can be.
2. Type a space and `sy`. The list narrows to `system`. Press Enter to write it.
3. Type ` "Shop"` and a space. The list shows the clauses a declaration takes.
4. Type `de` and press Tab. The list writes `description`.

The line now reads `shop = system "Shop" description`, ready for the description in quotes.

## When the list opens

The list opens by itself where something fits:

| After you type             | For example                        | The list shows                  |
| -------------------------- | ---------------------------------- | ------------------------------- |
| The first letter of a word | `v` at the top of the file         | `view`                          |
| A space                    | `shop = system "Shop"` and a space | The clauses a declaration takes |
| `=`                        | `shop =`                           | The kinds                       |
| `:`                        | `uml:`                             | The library's kinds             |
| `.`                        | `shop.`                            | The element's members           |
| `[`                        | `-[`                               | The kinds of line               |
| An opening `"`             | `import "`                         | The libraries                   |

To open it yourself, press Ctrl+Space or choose **Edit ▸ Show completions**. On a Mac, ⌥Esc
opens it too.

Right after a closing quote the list stays closed, so Enter there ends the line. Type a space to
see what can follow.

Typing on filters the list, with the best match first. The list closes when the caret leaves
the word, when nothing fits any more, and at Esc. After Esc it stays closed while you type the
rest of the word, and opens again at the next one.

## The keys

| Key                   | What it does                                               |
| --------------------- | ---------------------------------------------------------- |
| ↑ and ↓               | Select the item above or below, round the ends of the list |
| Page Up and Page Down | Move the selection a page                                  |
| Enter or Tab          | Write the selected item                                    |
| Esc                   | Close the list                                             |

A click on an item writes it too. An item replaces the whole word the caret is in, also the
part after the caret.

While the list is open, Enter writes the selected item and does not end the line. Press Esc
first to end the line as it is.

## What it offers where

Beside an item the list says what it is: an element's kind and label, what a library's kind
draws, a library's version and what it holds.

### In a model

| Where the caret is                                        | What the list offers                                                                   |
| --------------------------------------------------------- | -------------------------------------------------------------------------------------- |
| At the start of a line                                    | The elements, to start a line from one, `group`, and the libraries' fragments          |
| After `=`                                                 | The built-in kinds, your own, and each imported library's alias (`uml:`) for its kinds |
| After a kind, or on a line indented under the declaration | The clauses not written yet, such as `description`, `tag` and `in`                     |
| After an arrow                                            | The elements the line can reach, each by the shortest name that reaches it from there  |
| After `-[`                                                | The kinds of line: `async` and the libraries'                                          |
| After a `.` that starts a name                            | The top-level elements, named from the top level (`.db`)                               |

A class also gets its compartment words among the clauses: `attribute`, `method` and
`parameter`.

A fragment is a ready-made piece of a diagram from a library, such as `c4:context`. It writes
several lines and selects the first name in them for you to type over. The `bpmn`, `c4`, `cmmn`
and `dmn` libraries have fragments.

### In a view

| Where the caret is           | What the list offers                                                            |
| ---------------------------- | ------------------------------------------------------------------------------- |
| At the start of a line       | The statements of a view, such as `include`, `layout` and `theme`               |
| After `include` or `exclude` | The elements, the kinds, `*` and `tag`; after `include` also `**`               |
| After `align` or `pin`       | The elements, the kinds, `tag`, and the words that end the line, such as `last` |
| After `layout`               | The layouts and their options, `direction` and `spacing`                        |
| After `direction`            | `down`, `left`, `right` and `up`                                                |
| After `theme`                | The themes                                                                      |
| After `notation`             | The notations of the imported libraries, such as `er:chen`                      |

### In a style block

| Where the caret is            | What the list offers                                                                        |
| ----------------------------- | ------------------------------------------------------------------------------------------- |
| After `style`                 | What a block can style: elements and named lines, kinds, `*`, `relationship`, `tag`, `port` |
| At the start of a line inside | The keys of what the block styles: a box's (`fill`, `shape`) or a line's (`endArrow`)       |
| After a key                   | Its values: the shapes after `shape`, the line ends after `endArrow`                        |
| After `labelAt`               | `start`, `middle` and `end` for a line; `inside` and `outside` for a port                   |

Two keys are offered only where they apply: `side` in a block that styles ports, and `labelAt`
in one that styles lines or ports.

### In a scenario

| Where the caret is                          | What the list offers                                                              |
| ------------------------------------------- | --------------------------------------------------------------------------------- |
| At the start of a step                      | The participants, the frames (`alt`, `loop`), the step words (`note`) and `found` |
| After an arrow                              | The participants, `lost` and `new`                                                |
| After `new`                                 | The participants that have not taken part yet                                     |
| After `activate`, `deactivate` or `destroy` | The participants                                                                  |
| After `over`, `left of` or `right of`       | The participants                                                                  |

### In quotes

| Where the caret is | What the list offers                                                            |
| ------------------ | ------------------------------------------------------------------------------- |
| In `import "…"`    | The libraries, each with its version and what it holds                          |
| In `tag "…"`       | The tags the rest of the document uses, then the colour tags (`grey`, `red`, …) |

Where DiaDraw gives a library a short alias, picking the library writes the alias too:
`import "flowchart" as fc`. The alias is left out when the line has an `as` already, and when
the document writes the library's kinds under its full name (`flowchart:process`).

## What the list leaves out

The list follows the language's rules. It leaves out what the text would refuse or warn about:

- a look on a declaration, such as `shape`, which goes in a style block;
- a kind of line after `=`;
- a participant after `new` that has already taken part;
- a spelling the language has removed;
- whatever starts a statement, on a line indented under another statement.

A few rules that depend on the order of a scenario's steps are left to the diagnostics, such
as naming a participant that a step above destroyed.

## In the other editors

The list comes from one engine in DiaDraw's core, so the web app, the desktop app and the
Confluence macro's editor show the same items in the same order. VS Code gets them through the
language server and shows them in its own list, with its own keys. The design is in
[one completion engine for every editor](../decisions/one-completion-engine-for-every-editor.md).
