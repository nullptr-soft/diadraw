# The command line

`diadraw` checks, formats, draws and converts diagrams in a terminal, a script or CI. To get it, see
[Installing DiaDraw](install.md#the-command-line).

```bash
diadraw check shop.draw                  # is the text right?
diadraw render shop.draw -o shop.svg     # draw it
```

## The commands

| Command                           | What it does                                               |
| --------------------------------- | ---------------------------------------------------------- |
| [`check`](#checking)              | Reports the errors in a file                               |
| [`render`](#rendering)            | Draws a view as SVG, PNG or PDF, or writes draw.io or BPMN |
| [`format`](#formatting)           | Rewrites the text in its standard form                     |
| [`import`](#importing)            | Turns another tool's file into a `.draw` file              |
| [`strip`](import-properties.md)   | Takes out what an import kept for the other tool           |
| [`lib`](../libraries/commands.md) | Makes and installs shape libraries                         |
| [`mcp`](agents.md)                | Runs the server that AI agents use                         |
| `lsp`                             | Runs the language server that editors use                  |

`diadraw --help` lists every option. No command uses the network.

## Checking

```bash
diadraw check shop.draw
```

A file with no errors prints `shop.draw: ok`. An error names its line and column, and often the fix:

```text
shop.draw:2:3: error: Unknown element "a"; declare it in the model first, as a = container "a"
```

`--lint` also warns about shapes that are not of their view's notation, such as a UML class in a C4
view. Warnings do not make the command fail. See [Checking a view's notation](notation-check.md).

`check` reads one file at a time. To check several, use [a loop](#in-a-script-or-ci).

## Rendering

The end of the output file's name chooses the format:

```bash
diadraw render shop.draw --view context -o context.png --scale 2
```

| Output                 | What it holds |
| ---------------------- | ------------- |
| `.svg`, `.png`, `.pdf` | One view      |
| `.drawio`, `.bpmn`     | Every view    |

| Option        | What it does                                                       |
| ------------- | ------------------------------------------------------------------ |
| `--view NAME` | Draws that view. Without it, the first one                         |
| `--scale N`   | Makes a PNG denser: `2` gives twice the pixels each way. At most 8 |

Without `-o`, `render` prints the SVG. A file with errors is not drawn: `render` reports them as
`check` does.

## Formatting

`format` prints the text in its standard form. `--write` changes the file instead:

```bash
diadraw format shop.draw --write
```

See [Formatting the text](formatting.md) for what it changes.

## Importing

```bash
diadraw import diagram.mmd -o diagram.draw
```

The file's name or its text says what it is. If neither does, add `--from`:

| Option                     | What it does                                                                              |
| -------------------------- | ----------------------------------------------------------------------------------------- |
| `--from FORMAT`            | Reads the file as `mermaid`, `plantuml`, `structurizr`, `drawio`, `bpmn`, `dmn` or `cmmn` |
| `--geometry drop`          | Leaves out the positions, so that DiaDraw lays the diagram out                            |
| `--drawio-properties drop` | Leaves out [what draw.io alone needs](import-properties.md)                               |

What could not be carried over is reported with its line, and the rest is imported.
[Import and export](import-export.md) says what each format brings.

## In a script or CI

| Exit code | Meaning                                                                      |
| --------- | ---------------------------------------------------------------------------- |
| 0         | It worked. An import that left something out also ends with 0                |
| 1         | The diagram has errors, or a file cannot be read or written                  |
| 2         | The command was not understood, or `import` could not tell the file's format |

This checks every diagram in a folder and fails when one has an error:

```bash
status=0
for file in docs/diagrams/*.draw; do
  diadraw check "$file" || status=1
done
exit $status
```

A diagram that uses only the built-in libraries needs nothing else. For other libraries, commit
[`diadraw-lock.json`](../libraries/resolution.md) and the library files that it names, and run
`diadraw lib install` first.
[What lib install checks](../libraries/commands.md#what-lib-install-checks) says when that fails.
