# Models in several files

A model can be split over files. `import` reads another `.draw` file and adds what it declares to
this one, so one model can be drawn by many files and kept in one place:

```
// people.draw
model {
  customer = person "Customer"
  bank = system "Bank" tag "external"
}
```

```
// checkout.draw
import "people.draw"

model {
  shop = system "Shop"
  customer -> shop "buys from"
  shop -> bank "takes payments"
}

view checkout { include * }
```

## What an import line names

`import` also imports a library (`import "uml"`, see
[Importing a library](../libraries/importing.md)). A string that ends in `.draw` names a file, and
any other string a library, so a file's path always ends in `.draw`.

The string is the file's path from the folder of the file that writes it, with `/` between folders
on every system: `"people.draw"`, `"shared/people.draw"`, `"../model/people.draw"`.

| Written                          | Result                                                          |
| -------------------------------- | --------------------------------------------------------------- |
| `as` after a file                | An error: a file's names are used as they are written there     |
| An absolute path, a URL or a `\` | An error, so a folder of files opens wherever it is checked out |

`import` here reads a `.draw` file. Bringing a file of another format into DiaDraw (draw.io,
PlantUML, Mermaid, …) is converting it, with the importers (see
[Round-trip rules](round-trip-rules.md)), which an `import` line does
not run.

## What an import brings

| Of the imported file                             | Brought                           |
| ------------------------------------------------ | --------------------------------- |
| Its library imports                              | Yes                               |
| Its kinds, themes and style blocks               | Yes                               |
| Its model: elements, lines, groups and scenarios | Yes                               |
| What the file itself imports                     | Yes                               |
| Its views                                        | No: each file draws its own views |
| The `theme` it picks                             | No                                |

## One name space

Imported ids are used as they are written there (`customer`, not `people.customer`): the files
share one name space.

| Declared in two files                                   | Result                                             |
| ------------------------------------------------------- | -------------------------------------------------- |
| An element, a named line, a scenario, a kind or a theme | An error that names the other file                 |
| Unnamed lines between the same two elements             | They are numbered, as in one file                  |
| A `group "Backend"`                                     | Two boxes labelled Backend, as two in one file are |

Groups are not names. An element is put into a group in the file that declares the group.

A name an import brings may not be a kind of this file or of another import, nor the other way
round: the error says which file declares which.

## Libraries in several files

| Two files import                        | Result                                |
| --------------------------------------- | ------------------------------------- |
| The same library under the same alias   | Allowed                               |
| Two different libraries under one alias | An error at the `import`              |
| Two ranges of one library               | A warning that says which one is read |

## Style blocks

Style blocks an import brings come before the file's own, so the file's own win where both set a
key.

Each file checks its own style blocks, against what it declares and imports. To share looks in a
file of their own, write blocks for tags and kinds (`style tag "external" { … }`). A block there
for an element that only its importers declare warns when that file is opened, not in the files
that import it.

## Files read once, cycles and errors

| Case                                                               | Result                                          |
| ------------------------------------------------------------------ | ----------------------------------------------- |
| A file imported by several of the files a document imports         | It is read once                                 |
| A file that imports a file that imports it back, however far round | An error that names the chain                   |
| A file imported twice by the same file                             | A warning                                       |
| A file that cannot be read                                         | An error at its path                            |
| An error in an imported file                                       | An error with that file's name, line and column |
| A warning in an imported file                                      | It shows when that file is opened               |
| An import in a new document                                        | An error until the document is saved            |

An imported file's error reads `people.draw:3:5: …`. A new document has no folder yet, which is
why its imports are errors.

## On the canvas

On the canvas, an imported element can be included in a view, pinned, sized, turned, routed and
connected: those statements are written in this file.

Changing what the import declares is refused with a message that names the file to open, and the
printer never writes an imported item into this file. These changes are refused:

- renaming or deleting an imported element
- editing it in the Properties panel
- adding a child to it
- putting an element into an imported group
- editing a style block the import brought

The file itself is imported, or no longer imported, in
[the diagram's properties](../libraries/importing.md#imports-in-the-diagrams-properties).

## Where imported files are read from

The web app reads the imported files from where the diagram was opened:

| Where the diagram was opened           | Where its imports are read from                                             |
| -------------------------------------- | --------------------------------------------------------------------------- |
| A file in the desktop app              | The folder of the file                                                      |
| This browser, Google Drive or OneDrive | The other diagrams there: `import "people.draw"` finds the diagram `people` |
| A file opened in a browser on its own  | Nowhere: it has no folder the page may read, so its imports cannot be read  |

The apps read the imported files again when one changes on disk. The language server reads them at
every edit.

Some tools are given a text with no file to read imports from: formatting a string through the C
ABI, the Python bindings or the WebAssembly module's `parse`. Such a tool reports the text's
imports as errors and writes the `import` lines back as they are.
