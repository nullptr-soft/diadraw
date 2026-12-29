# The language is line-oriented

The reference said that whitespace is insignificant and that statements need no separators. The
parser did not work that way: a line break ended a list of names (`include api` and `layout
layered` on the next line), an end's facts and the steps that end in a name, while a clause on the
next line went on with the declaration above. Whether a line went on with the statement above was
decided by looking ahead at its words: `source multiplicity "1"` was a clause and `source = queue`
a declaration, `owner standard` a fact unless it looked like a statement. And on one line, a list
ended wherever a word read as a view statement, so moving `layout layered` up onto the line of
`include api` needed contextual keyword reading to come out right. The behaviour was defensible,
but no short rule described it (principle 5: a line should not depend on what is around it).

- **A statement ends with its line.** Blank lines and lines of only comments neither start nor
  end one.
- **A line indented deeper than the line its statement starts on continues it**; any other line
  starts a statement of its own. This is the layout `print`, `format` and the canvas already
  wrote: compartment lines and a line's `source` and `target` one step in under the head. The
  words on a line no longer decide which statement it belongs to: on a continuation line,
  `source`, `target`, `on`, `in` and an end's facts are always clauses; on a line of its own they
  are names.
- **A `{` opens a block whose lines are statements of their own**, whatever their indentation, up
  to its `}`. A statement after a `{` on the same line ends with that line, and takes no line
  indented under it. A line that starts with `{` goes on with the statement above at any
  indentation: the canvas keeps a body's `{` on a line of its own, at the declaration's
  indentation, when a comment ends the declaration's line, and hand-written text in that style
  (`model` and `{` on the next line) reads as it did.
- **A line holds one statement.** A second statement on a line, in a model, a view, a scenario or
  at the top level, is an error that says to start it on a line of its own. The entries of a
  look (`style` and `kind` blocks, the entries of a `theme` block, a decoration's `{ … }`) are
  the exception: each is a `key value` pair, so several still share a line
  (`{ fill "#ffffff" dashed true }`), as the samples and the printer write them. A theme's
  `style` rules are statements, one to a line.
- **Inside a statement, lists, an end's facts and the steps that end in a name end with their
  physical line**, as before; a continuation line goes on with the next clause. Since a line
  holds one statement, every word after `include` or `exclude` is a name:
  `include api layout web` lists three elements, where it used to stop at `layout`, and an error
  on a name that is a view keyword says to start it on a line of its own. The rule that a view
  keyword ends a list on its line is gone, with the lookahead it needed. The lists with words of
  their own still end at them (`horizontally`, `vertically`, `around … style`, `in` before the
  next clause).
- **No `;`.** A separator for two statements on one line would be a second construct for what a
  line break says (principle 2).
- **Tabs and spaces count one column each**, as the lexer reads them, though an editor draws a
  tab wider. An error about indentation says when the lines it compares mix them.
- **Mistakes say which rule they break.** A clause written under its statement without being
  indented is a statement of its own, and its error says that a clause goes on a line indented
  under its statement; a line indented under a statement that does not go on with it says to
  write it at the statement's indentation; `d person` on a line of its own says a declaration
  starts with its name.

What changed with it:

- The parser reads one statement at a time behind a fence, the first token past the statement by
  the rules above, so every production stops at its statement's end without checking lines
  itself. The lookaheads that decided whether a line started a statement (`source = …`,
  `on -> …`, a fact at a line's start, `style relationship` before a top-level keyword, a view
  keyword in a list) are gone.
- `format` takes which lines continue a statement from the parser, and checks that the text it
  writes parses to the same tree; where it would not (text with mistakes), it keeps every line's
  indentation as written. It never moves a line from one statement to another. A comment on a
  line of its own goes with the statement of the line below it, or with the block's statements
  before a `}`. Text without mistakes is not parsed again when nothing is wrapped.
- Canvas edits write one statement to a line: adding a statement to a one-line body that already
  holds one makes the body multi-line, and a statement added to a body whose `}` ends its last
  line goes on a line of its own, with the `}` moved to the next line. Removing several hints no
  longer handles hints that share a line.
- Completions follow the lines: on a line indented under a declaration they offer its clauses
  and facts, and on a line of its own they offer what starts a statement.

Files that wrote a clause under its declaration without indenting it, two statements on one line
(in a model, a view, a scenario or at the top level), or two style rules (or an entry and a rule)
on one line of a theme, now get an error that shows what to change (principle 9 before 1.0.0).
The samples, the docs and the printer never did.

A canvas edit that deletes a declaration's head while keeping lines indented under it would
leave those lines continuing the statement above; the canvas deletes a declaration with its
continuation lines, so it does not.

Revisit if a statement needs a continuation the indentation cannot show, such as a list longer
than a line: the rule would then need a marker for it, not words that read differently by
context.
