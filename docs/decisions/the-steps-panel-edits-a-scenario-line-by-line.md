# The Steps panel edits a scenario line by line

Every app shows the steps of the scenario its view draws as rows, one line of the language each,
and adds, changes, moves and removes them. The panel has no forms of its own: a row is the step's
text, an edit changes the lines of the printed scenario and the parser reads them back, so every
step form, and every form added later, can be edited, and a typed step is refused with the
language's own message.

- **Why rows of text and not a form per step** (principle 2): a form per step would be a
  second grammar to keep in step with the language, and would lag each new step form.
- **Only the lines the edit is about change** (principle 5): the edit is made to the text's own
  lines of the scenario, matched one to one with the printed lines, so comments, blank lines and
  how the other steps are spelt stay. A comment above a step moves with it. When the block does
  not put each step on a line of its own (for example a frame written on one line, `else` on a
  line of its own, or a block comment), the lines cannot be matched, and the declaration is
  printed afresh, without the comments inside it: the update says so and the apps show the note
  they show for any reformat. Matching those layouts too is left for later.
- **A scenario whose text has an error is not edited** from the panel: a step the language
  refuses is not in the model and has no row, so an edit would drop its line. The panel says to
  fix the text first.
- **A row keeps what it is**: a frame's row starts with its operator, a section's with `else`, a
  coregion's with `coregion over`. A word is read as an operator only as the parser reads it, so
  a step of an element named `loop` (`loop -> web "x"`) is a step.
- **The Add menu offers only steps that read back**: Create names an element that takes no part
  yet, a named message a fresh name, and time and duration constraints and general orderings
  appear once the scenario has the named messages they need.
