# One of parallel lines is named, not numbered

A `route` or a `connector` found one of several lines between the same ends by a number,
`route a -> b #2`: the second line from `a` to `b`. Deleting the first line by editing the text
left the route valid but on another line, a plausible and wrong diagram. That is the generated id
that shifts when another line changes, which principle 5 rules out.

- **Ends name a line only when no other line joins them.** Every line from `a` to `b` counts,
  named or not, and a two-way line counts from both ends, so naming another line never changes
  what a route means. Ends that two lines or more join are an error that asks for the line's
  name; so is a number after the ends, whatever the number (principle 4, nothing fails silently;
  principle 9 before 1.0.0: the old spelling is an error that says what to write).
- **Lines that nothing refers to stay unnamed.** The common case keeps its short form
  (principle 7).
- **Tools name the line where they need a reference.** `print`, and so every importer, names
  each unnamed line a route or a connector refers to that shares its ends with another: from up to
  four words of its label, accents folded, or else from its ends (`a_b`), as the importers make
  names (`to_identifier`): `_` after a keyword, and `2`, `3`, … after a name already taken by a
  line, an element, a kind or a style block, or a word a reader would take for a statement's or a
  value (`true2`). Canvas edits do the same in place: bending such a line, or
  reconnecting, adding or turning two-way a line that gives a routed line a parallel one, writes
  `name = ` in front of the routed line and its name in its routes. A route of a two-way line
  written from its far end, whose ends from its source still single it out, is written from its
  source instead. Clearing the name of such a line in the inspector is refused. Naming a line the
  edit did not touch goes against "a canvas edit that rewrites lines it did not change"
  (principle 5), but the other way leaves a route that reads as an error, or as another line; the
  name is the smaller change, and it is written once. A selection and the last layout follow the
  lines whose ids move (`SourceUpdate::renamed_lines`). A line that another line is dropped on
  takes its name in the same way
  ([a line can be named where an element is](a-line-can-be-named-where-an-element-is.md)).
- **Errors say what to write.** A `#n` names the line it meant: its name when it has one, else the
  name print would give it (`second = a -> b`, then `route second`).
- **How it works.** The parser still reads `#n` so that the error can say what to write, and
  records what such a reference meant, which lets the patcher write `a -> b #2` for a moment
  between the steps of one edit and name the line after them. A text that cannot be patched that
  way is printed whole, which names the line the same way, so the two always agree.
- Revisit if lines get another stable handle than a name; a number counted over the text is not
  one.
