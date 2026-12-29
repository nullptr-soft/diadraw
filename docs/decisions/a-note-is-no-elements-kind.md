# A note is no element's kind

A note was both an element (`memo = note "…"`) and a view's decoration (`note "…" right of api`):
two ways to write one thing, which the palette, the inspector and the importers each had to pick
between. A note explains one picture, so it is the view's (principle 1, and principle 2: one way
to write it).

- **`x = note` is an error** that shows the line to write in a view, with the note's words and
  what it was `on` (`note "Closes at week 3" right of enrol`), or a notation's comment
  (`uml:comment`, `bpmn:annotation`) or a kind built on note for a remark that is part of the
  model. It is an error, not a warning, so that a note has one way to be written (principle 2).
  The language is before 1.0.0, so principle 9 does not ask for the old spelling to keep working.
- **What a note element could do that a view's note cannot yet:** be a line's end, be `in` a
  group, or be a container's child (the backlog's "Lines and arrows between decorations"). Such a
  note keeps it as an element of a comment kind, or of a kind of your own built on note.
- **`note` stays a base.** UML's comment and constraint, BPMN's, DMN's and CMMN's annotations are
  built on it, and so can a kind of your own be (`kind remark = note { }`). `kind note = …` is
  an error that shows that. A theme's `style note` colours the view's notes and the elements of
  kinds declared on note; a document's `style note` styles those elements, and warns when there
  are none, since a view's notes take their look from the theme. A library's comment kinds keep
  their library's look.
- **The palette and the completions** offer no `note` kind for an element. The completions offer
  `note` where a kind's base or a style rule may name it. A view's note is added from the
  palette's Annotate group, which the next change brings.
- **The importers** write notes as the view's (see
  [Imported notes are the view's notes](imported-notes-are-the-views-notes.md)), so no import
  writes the kind.
- **The option not taken** was to keep both spellings and have the palette add the decoration.
  Every document would then still show two ways, and the inspector two different panels for what
  looks the same.
