# One completion engine for every editor

(Note, December 2026: the native apps are retired for the desktop app ([the desktop app
decision](the-desktop-app-is-the-web-app-in-tauri.md)). The engine and its controller,
`complete::Completer`, now serve the language server and the web app, which the desktop app runs,
through the WebAssembly module.)

Only VS Code completed DiaDraw text, through the language server; the web app's, the macOS app's,
the Linux app's and the Windows app's text panes had no completion. The server's completion read the
text before the cursor on its line with some thirty regular expressions and returned labels for the
editor to filter and sort.

- **One engine in the core, `dd::complete`** (`src/complete/`). The language server sends its items;
  the web app will through the WebAssembly module, and the native apps through one popup controller
  in `src/host` that each app only draws. Every editor shows the same items in the same order.
- **It reads the syntax tree, not the line.** The engine parses the text up to the word being
  completed, so the parser runs out of input exactly at the cursor, and the statement it was
  reading, with what it misses, is the last one in the tree. The block holding it and its last part
  give the slot (a kind after `=`, an end after an arrow, a style key in a style block). A line the
  parser cannot read swallows the lines after it until one it can; the engine then reads the
  cursor's line again on its own, so completion works in text that does not parse. Where the parser
  reads a statement only once its next word is there (`direction`, a note's `left`), the engine
  reads the words before the cursor.
- **The statements' first words come from the parser's own lists**
  (`src/dsl/include/diadraw/dsl/keywords.hpp`): the top level's, a view's and a scenario's. A word
  added there is parsed and offered (`Complete.TheParserReadsEveryStepKeywordAsItsStep` checks that
  every step word starts its step).
- **What is offered is accepted without a word** (principle 4), where the engine can tell from the
  tree: no look on a declaration (`shape` and `style` go in a style block, principle 1), no `on` on
  a line, no removed `port name side` (a port is a child of kind `port`), no relationship kind after
  `=` and no port or kind built on it at the model's top level, a line's keys in a relationship
  kind's body, an element's groups after `in` (no port, nor the element, what contains it or what it
  contains, nor a group named already; no `in` on a port), a note on neither itself nor what it
  contains, a clause written once not again, `autonumber` in a scenario's view only, and after
  `include` only the kinds some element is of or is built on, and `side` only in a style rule that
  may style a port (a tag, `*`, a kind of port or a port).
- **Names as the cursor's scope reads them** (principle 7): `web` inside `shop`, `shop.web` outside
  it or in a view of something else (the shortest name that resolves back, `name_in_scope`), as the
  canvas's edits write a reference. The formatter still writes a view's references by their full
  ids, so `format` may lengthen a completed one. After `shop.`, shop's children. The scope's own
  elements come first.
- **Library names in the colon spelling** (principles 2 and 9): `uml:class`, `uml:inherits`,
  `er:chen`. The engine takes the names the library set gives, so it writes whatever spelling the
  libraries use. The member's name alone finds it (`clas` finds `uml:class`), and the old dotted
  spelling is read as the colon, so accepting an item fixes it. An editor that filters by itself
  gets the label in the spelling typed to match (`filterText` `uml.class` in VS Code).
- **The core filters and ranks.** An item matches by a prefix, then by a prefix of one of its parts
  (after `.`, `:`, `_` or at a capital: `Ar` finds `endArrow`), then by its letters in order from
  the start of a part. Then the document's own names come first, the language's words and built-ins
  next, the libraries' after them and snippets last; within one, the order the language, the
  document or the library lists them in. The language server sends that order as `sortText`; VS Code
  keeps it for an empty word and, once one is typed, ranks by its own matching and breaks ties by
  it.
- **Each item says what it replaces**: the whole word around the cursor (`uml:cl|ass`), or a
  string's text after `import "` and `tag "`. The language server sends it as a `textEdit`.
- **In a string**, the engine offers the installable libraries after `import` and the document's
  tags after `tag`, with the theme's predefined styles (`blue`) where a tag is given, and nothing
  in a label or a comment. The tags are those of the other items. An editor writes both quotes at
  the first, and the model then holds the tag between them on the element or the line the string
  is a clause of: that use is not counted, and what the item has already is not offered again.
  A string with no closing quote is no clause yet, so there every use counts.
- **Right after a string's closing quote it offers nothing**, at Ctrl+Space and in the language
  server too. The language reads a clause written against the quote (`"Shop"description`), but the
  printer puts a space there and nobody writes one. A list at the end of `shop = system "Shop"`
  had its first item selected and took the Enter that ends the line. The rule is the engine's, not
  the controller's list of characters that open the list, so every editor has it. If a list at the
  quote is ever wanted, its items can write the space themselves.

A completion parses the text before the cursor once and visits each element once
(`Cost.CompletionTakesTimeInTheDocumentsLength`, and
`Cost.LanguageServerCompletionTakesTimeInTheDocumentsLength` through the language server). The
parser reads a statement whose block is not closed twice (once trying it, once reading it with its
errors), and the text before the cursor leaves every block around it open; so the engine blanks,
before it parses, the statements it does not read: all but the last two in each block around the
cursor, and what the blocks of the second-to-last hold (the last one's blocks keep their last two,
the same way). The whole document's tree, which the caller has, says where they are, and blanking
keeps lines and offsets (`Complete.LeavingFinishedStatementsOutOfTheParseChangesNothing`). The
libraries' palette is read once, when the libraries are resolved. In a release build, on a
5,000-line document with 2,500 elements, a completion takes under 1.5 ms in the engine and under 5
ms through the language server, which turns 2,500 items into JSON and writes it. To a client that
takes it (LSP 3.17's `itemDefaults.editRange`, as VS Code does), the server sends the range the
items replace once. An app's text view is a key or two ahead of the document's parse while the
person types (the apps parse after a pause): the engine reads that older parse for the statements
before the first change and the names, and parses only the statement being written
(`Cost.CompletionAKeyAheadOfTheParseParsesNoMore`). A line break since the parse may be a new
declaration: the text is then parsed once, and the keys typed on that line read that parse
(`Document::complete`).

A completed `use "…"` writes the alias the apps' Add gives the library (`use "flowchart@^1" as fc`,
from `new_library_use`, as the other writers of a `use` do, principle 8's exceptions) when no `as`
follows the string and the document writes no names under the library's own name (a kind, a kind's
base, a style selector): the item replaces the string's text and its closing quote, so one edit
writes both, in every editor. Learning from what is picked, statement templates, kinds of libraries
the document does not use yet (which would add the `use` line too) and the Confluence macro's plain
text editor are left for later.
