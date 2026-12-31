# An import stays while the text needs it

- **Removing a library or a file that the text uses is refused,** with the line that uses it. A
  [removed kind](a-removed-kind-gives-way-to-the-one-it-is-built-on.md) has a base that what has it
  can take. What an import brings has nothing to take its place: the shapes would turn into boxes
  and the elements would be errors.
- **A warning counts for this as an error does.** A kind or a theme that nothing declares is only a
  warning, but it is drawn another way.
- **What another import brings as well is not lost,** so a library that an imported file imports too
  can go.
- **A file that cannot be read, or that has an error, is not imported from the app.** Typing the line
  in the text still works, and shows the error there.
- **Importing a file, or no longer, is an edit of its own** (`addImport`, `removeImport`), not a step
  of a batch. Only reading the text again says what a file brings, so no later step could be checked
  against the model.
- **A new alias is an edit of its own** (`renameLibrary`), as for a kind and a theme: the alias
  changes wherever the text names something of the library, and nothing else does. In the app a new
  library gets an alias that is free.
- **Versions show only for a library that does not come with DiaDraw,** since a built-in one has the
  version of the app ([Import brings in libraries and files](import-brings-in-libraries-and-files.md)).
