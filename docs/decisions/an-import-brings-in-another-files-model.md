# An import brings in another file's model

`use` has since become `import` too: see
[Import brings in libraries and files](import-brings-in-libraries-and-files.md).

A model can now be split over files: `import "people.draw"` reads another `.draw` file and adds
its model to this one, so a shared model can be drawn by many files and kept in one place. Until
now `use` loaded libraries only.

```
import "people.draw"
import "../shared/styles.draw"

model {
  shop = system "Shop"
  customer -> shop "buys from"   // customer is declared in people.draw
}

view checkout of shop { include * }
```

- **Its own word** (principle 2): `use` names a library, which supplies kinds, shapes and themes
  and is resolved by name and version from the lockfile, the cache or the built-ins; `import`
  names a file by its path and supplies a model. Two purposes, two words. `import` was free as a
  keyword: the uml library's `imports` dependency is a relationship kind's id, always written
  `uml:imports`. The apps' "Import" command, which converts a draw.io, PlantUML or Mermaid file
  into DiaDraw text, is another thing with the same English word; an `import` line reads only
  `.draw` files and never converts one.
- **A path relative to the file** (principle 5): the string is a path with `/` between its parts
  on every system, relative to the folder of the file that writes it, so a folder of files moves
  or is checked out anywhere and keeps working. An absolute path or a URL is an error, as is an
  import in a text that has no file yet (a new, unsaved document), which says to save it first.
  The core never touches a disk: the host reads each file (`ParseOptions::imports`), as it reads
  libraries, so the CLI, the language server, the native apps and the WebAssembly hosts read them
  the same way.
- **One name space** (principles 3 and 7): an imported file's ids are used as they are written
  there, `customer`, not `people.customer`: a dot already means "a child of" and cannot also mean
  "from the file". An id declared in two files is an error at the second declaration, which names
  the first file; so is a kind or a theme declared twice. Structurizr's `!include` works the same
  way.
- **Everything but its drawings**: an import brings the file's `use` lines, kinds, themes, style
  blocks and model (elements, lines, groups and scenarios), and its own imports, but not its views
  or the theme it picks: a file draws its own views, so `model.draw` plus one file per set of views
  is the shape this is for, and a view or a theme picked in a shared file would turn up in every
  file that imports it. Imported style blocks come before the file's own, so the file's own win.
  A library alias the two files give different libraries is an error at the `import`; the same
  library under the same alias is one `use`, and in two ranges it warns, naming the one read.
- **Groups are boundaries, not names**: two `group "Backend"` blocks in one file are two groups,
  so a group of the same label in two files is two as well, drawn as two boxes labelled Backend.
  Putting an element into an imported group from the canvas is refused like any other change to
  the file that declares it.
- **Each file checks its own style blocks**: the importing file's blocks are checked against
  everything the imports bring, and an imported file's blocks are checked when that file is
  opened, not again in every file that imports it. Shared looks are best written for tags and
  kinds, which a file of styles can name without declaring an element.
- **Each file once**: a file imported twice through other files (a diamond) is read once; one
  imported twice by the same file warns. A file that imports itself, directly or through others,
  is an error that names the chain. A file that cannot be read is an error at its path, and an
  error in an imported file is shown at the `import` with that file's name, line and column, so
  nothing there is lost (principle 4). Its warnings are shown when that file is opened.
- **Placed, not changed, from the canvas** (principle 5): views, hints, routes and new lines live
  in the file being edited, so an imported element can be included in a view, pinned, sized,
  routed and connected from the canvas, and those edits are written in this file. An edit that
  would change the imported declaration itself (renaming or deleting an element, its fields in
  the inspector, adding a child inside it, a style block it brought) is refused with a message
  that names the file to open, so a canvas edit never rewrites another file behind the person's
  back, and the printer never writes an imported item into this file.
- **On every platform**: the hosts read imports from disk where they have one (the CLI, the
  language server and VS Code, the macOS, GTK and WinUI apps and the desktop web app); the browser
  web app reads them by name from the place the diagram was opened from (this browser's storage,
  Google Drive or OneDrive), fetched before the diagram is drawn and read again when it is.
- **Read once per session**: an app keeps the imported files it has lowered between edits, and
  reads them again when one changes on disk or the libraries do, or when an import is taken out
  and put back, so typing in the importing file does not read and lower every import again. A
  file whose own imports could not all be read is not kept. The language server reads them at
  each edit, since it is not told when a file that is not open changes. A
  tool given a text with no file (formatting a string through the C ABI, the Python bindings or
  the WebAssembly module's `parse`) reports its imports as errors and writes the `import` lines
  back unchanged.
- **Not done here**: editing an imported item where it is declared (opening its file at the
  declaration from the canvas would be the next step), and completion of paths in `import "…"`.
