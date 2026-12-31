# The text

The `dsl` module reads and writes DiaDraw's language. The language itself is described
[for users](../../docs/dsl/README.md), its grammar is in
[diadraw.grammar](../../docs/diadraw.grammar), and [the principles](../../docs/dsl-principles.md)
say how it may grow. This page is about the machinery.

## Reading: two stages

dd::dsl::parse works in two stages. The first knows only grammar, the second only meaning.

### Stage 1: a tree that keeps everything

dd::dsl::parse_syntax ([syntax.cpp](../dsl/src/syntax.cpp)) is a hand-written lexer and a
recursive-descent parser: roughly one function for each rule of the grammar. By hand, because the
parser runs on every pause in typing, on text that is mostly unfinished, and its behaviour on
_wrong_ text matters as much as on right text.

**It never fails.** Something missing becomes an `Error` node of no width where it should have been,
and reading goes on. The tree has the place of every token and comment, so the source can be put
together again from it.

**Words are keywords only where they can be.** You may call an element `layout`. So the lexer gives
plain words, and the parser decides by position. Where one word is not enough to tell, it tries a
rule and goes back if it does not fit (`attempt`, `would_parse`).

**Lines matter.** A statement ends with its line, unless the next line is indented deeper. Before
parsing starts, `mark_lines` goes through the tokens, once forwards and once backwards, and notes
for each where a statement that starts there has to stop. The parser then sets up this stop as a
fence, and no rule reads past it. A mistake in one line therefore cannot swallow the next.

**Nesting is limited** to dd::dsl::kMaxNesting blocks, so a hostile file cannot use up the stack.

### Stage 2: from tree to model

`Lowering` ([lower.cpp](../dsl/src/lower.cpp) and the `lower_*.cpp` files) walks the tree and builds
the model by applying operations. The order of its steps is there for a reason: libraries first,
since they say which kinds exist; then imported files, themes and kinds; then elements; then the
names of lines, since a line may refer to one declared later; then lines, attachments, scenarios,
facts and views.

It also fills the **source map** (dd::dsl::SourceMap): where in the text each element, line, view
and hint is. The patcher, "go to definition" and the canvas all use it.

A name is looked up from the inside out: first among the siblings, then one level up, and so on. If
nothing is found, the message suggests the closest names.

## Writing: patches

An edit on the canvas must not disturb the file. Comments, blank lines and odd spacing are the
author's. So dd::dsl::update_source writes one operation as the smallest text edit that says it:

1. Apply the operation to the model. This is the model the new text **must** mean.
2. Plan the edit from the source map. Each operation has a function that knows how to write it: add
   a line after the last sibling, replace a label, take out a statement with its line.
3. Make the edit and parse the new text.
4. **Check.** Print the model that came out and the model from step 1. If the two prints are the
   same, the edit was right.
5. If it was not, write the whole file anew from the model (dd::dsl::print). If the text has errors,
   refuse instead, since the model does not know what the broken lines meant.

Step 4 is what makes the rest safe. The planner may be clever, and may even be wrong in a rare case,
but a wrong patch never reaches the author's file.

A batch is written step by step, each against the text the last one left. That would mean a parse
per step, so steps that do not disturb each other, like moving twenty boxes, are planned together
against one parse.

In a file that already has errors, `ErrorLines` compares the errors before and after: an edit may
not add one or hide one.

## Printing and formatting

Two different things:

- dd::dsl::print writes a model as text in one canonical form. Importers use it, and the check
  above.
- dd::dsl::format_source takes existing text and changes only the blanks between tokens. Every
  comment and statement stays. It works on the lexer's tokens, so it can format text that does not
  parse. Wrapping long statements is an option. So is grouping, the one thing that moves whole
  statements, and only in blocks where that is safe. Since indentation has meaning, text where that
  could go wrong, such as text that was wrapped or that has mistakes in it, is parsed again and
  compared with what it was. A line break that changed the meaning is taken back, and if that does
  not help, every line keeps the indentation it had.

## Highlighting

dd::dsl::highlight colours tokens with a small state machine and not with the parser. An editor asks
for colours on each keystroke, and a simple scan gives stable colours while a line is half written.

## Completion

`complete` answers "what could come here?" for all editors
([complete.cpp](../complete/src/complete.cpp)):

1. Cut the text off where the word being typed starts, and parse that. The parser runs out of input
   exactly at the cursor, so the statement it was reading is the last one in the tree, along with
   what it lacks.
2. The block that statement is in and the last part of it that was written say which **slot** the
   cursor is in: a kind, the end of a line, a style key.
3. Collect what fits the slot: keywords, names in scope, kinds of the libraries in use.
4. Rank by how the typed letters match: the start of the word, then the start with other capitals,
   then the start of a part (`size` in `fontSize`), then the letters in order with gaps.

Finished statements above the cursor are blanked out before step 1, so the cost hardly grows with
the document. dd::complete::Completer adds the behaviour of the list, such as when it opens and what
the arrow keys do, so that it is the same in every app.
