# A view's legend is made from what it draws

C4 asks for a key on every diagram, explaining its shapes, colours, borders and line styles, and
BPMN, UML and ER diagrams read better with one too. A key drawn by hand (a box of notes) goes stale
with the first new kind or style rule.

- **`legend [name] [anchor] [{ look }]` is a decoration,** beside `note`, `text` and `box`: it
  belongs to one view, is placed after the layout and never moves an element. Its anchor is a note's
  (`below db`, `left of web`, `at 10, 20`), and without one it stands in the notes' column right of
  the diagram. It has no dashed line to the element it is placed by: it is about the whole view, not
  that element.
- **It has no text.** It lists what the view draws, with a sample of each drawn by the renderer
  itself, so a sample is exactly what the diagram shows: each element kind the view draws as a box,
  each element tag a style rule gives a look of its own (with its kind:
  `Software System (external)`), each line kind, and each line tag with a look, beside a plain line
  when there is one to tell them apart from. A tag no rule draws differently, and an element drawn
  only as the boundary round its children, are not listed: they would explain nothing that is drawn.
- **A kind is named by its library label** (`User task`), a built-in C4 kind by the type C4 writes
  for it (`Software System`, the words its type line draws), else by its name. Built-in kinds carry
  no label, so this is C4's notation in the core (principle 8's exception for it). A `c4.instance`
  is drawn as what it is an instance of, so it is listed as that kind, unless its own kind's
  blocks or a kind declared on it give it a look or shape of its own: `Container instance`, or
  `Container replica` for a declared `replica`, sampled with that look. Its tag rows say whose tag
  it is: `Container instance (hot)`, `Container (hot) instance`, or both. A line kind has no label
  in its library, so it is named by its name (`Inherits`). A sample draws no type line of its own:
  the label beside it says what it is.
- **Its look takes only the keys it draws:** a box's for the frame and its heading, and `fontColor`,
  `fontSize` and `italic` for its labels. `bold`, `align` and `verticalAlign`, which a note takes,
  warn on a legend (principle 4). The frame is filled with the theme's background, so it stays
  readable over a line that passes behind it.
- **The samples are not the diagram's items.** They are drawn without the class and id by which
  hosts pick elements and lines, so the canvas, the native shells' hit-testing and the display list
  do not take them for the model's.
- **`legend` is a contextual keyword.** An element can still be named `legend`; in a list of names
  it is always a name, since a legend starts its own line. A word that starts an anchor (`left`,
  `at`), its size (`size`) or a look string is never its name, so an unfinished anchor is an error,
  not a legend named `left`.
- **Placed by an element, it goes with that element,** as a note does: one rule for every decoration
  placed by an element.

Principles: a key is presentation, so it lives in a view (1); it reuses the note's anchor and the
decorations' look block rather than a form of its own (2, 3); one statement replaces a key drawn by
hand that goes stale with each new kind or style rule (5, 7); what it cannot read says so (4); and
its C4 names and instances are its only by-name rules, under principle 8's exception for C4's
notation (8).

Revisit if people want to choose what it lists (`legend { kinds only }`) or to give it a title of
its own: both would be additions to the block or the line, which the current form leaves room for.
