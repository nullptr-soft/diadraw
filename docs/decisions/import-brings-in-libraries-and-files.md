# Import brings in libraries and files

`import` is now the one statement that brings something into a document: a library or another
file. `use` is gone. Andriy chose this (December 2026), after a newcomer's evaluation of the DSL
found `use "uml@^1" as uml` harder to guess than `import "uml"`.

```
import "uml"
import "flowchart" as fc
import "team-shapes@^0.1" as team
import "people.draw"
```

- **One construct, one meaning** (principles 2 and 3): both lines bring in what something else
  declares, so they are one statement, and `import` means "bring in" wherever it is written. This
  reverses "Its own word" in [An import brings in another file's model](an-import-brings-in-another-files-model.md),
  which kept `use` for libraries because a library is resolved by name and version and a file by
  its path. That difference stays, in the string rather than the keyword.
- **The string says which** (principle 5): a string that ends in `.draw`, in any case, names a
  file; any other names a library. The line alone decides, with no lookup on disk. A file takes no
  `as` (its names are used as they are written there), and an `as` on one is an error.
- **The old spelling is an error that shows the new line** (principles 4 and 9, before 1.0.0):
  `use "uml@^1" as u` reports `Libraries are imported now: write import "uml" as u` on the word
  `use`, and the library is still read so the rest of the file reports nothing more. `use` stays a
  word the parser reads, for that error, and completion no longer offers it. The samples, the
  reference and the tutorial changed in the same pull request; the translations and the plugin's
  cheat sheet follow in their own.
- **No range for a built-in library** (proposed with this change, principle 7): a range can still
  be written for any library, but a built-in one comes with the app, so the apps' Add, completion,
  MCP, the importers and the error above write it without one (`import "uml"`). A library on disk
  keeps its major version (`import "team-shapes@^2"`). Files that import each other should be
  converted together, or two ranges of one library warn.

Revisit if a library ever needs a name ending in `.draw`, or a file a name without it.
