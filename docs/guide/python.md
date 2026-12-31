# DiaDraw from Python

The `diadraw` Python package runs the same C++ core as the apps and the command line. A script, a
notebook or a build step can check, format, render and import diagrams without calling the
`diadraw` binary. It works on macOS, Linux and Windows, with Python 3.10 or later.

```python
import diadraw

source = open("shop.draw", encoding="utf-8").read()

for problem in diadraw.check(source, file="shop.draw"):
    print(f"shop.draw:{problem}")  # shop.draw:3:24: error: Unexpected "42"; …

svg = diadraw.render(source, file="shop.draw")  # the first view, as SVG text
png = diadraw.render(source, "checkout", format="png", scale=2)  # bytes
open("shop.drawio", "w").write(diadraw.render(source, format="drawio"))  # every view

mermaid = diadraw.import_diagram(open("flow.mmd").read(), "mermaid")
open("flow.draw", "w").write(mermaid["source"])
```

## What each call does

Each call matches a command of the command line:

| Call             | Command          | What it gives                                                                |
| ---------------- | ---------------- | ---------------------------------------------------------------------------- |
| `check`          | `diadraw check`  | Every problem: syntax and model errors, and libraries that did not resolve   |
| `format`         | `diadraw format` | The text in canonical form                                                   |
| `render`         | `diadraw render` | A diagram, in one of the formats below                                       |
| `import_diagram` | `diadraw import` | DiaDraw text from another tool's diagram, and what could not be carried over |

Pass the file's path as `file=`, so that libraries resolve from the lockfile next to it, as they
do on the command line.

### Rendering

`render` draws the view you name, or the first one. `format=` picks what comes back:

| `format=`          | Returns | What it holds                                                |
| ------------------ | ------- | ------------------------------------------------------------ |
| `svg`, the default | `str`   | One view                                                     |
| `png`              | `bytes` | One view; `scale=` sets the pixel density, from above 0 to 8 |
| `pdf`              | `bytes` | One view                                                     |
| `drawio`           | `str`   | Every view, each as a draw.io page                           |
| `bpmn`             | `str`   | BPMN 2.0                                                     |

### Importing

`import_diagram` reads Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN and CMMN. Name the
format, or pass `file_name=` and let it guess from the name and the data. The result is a
dictionary:

| Key      | What it holds                                                                   |
| -------- | ------------------------------------------------------------------------------- |
| `source` | The diagram as DiaDraw text                                                     |
| `model`  | The same diagram as a model                                                     |
| `report` | `dropped`, each thing that could not be carried over with its line, and `notes` |

## Errors and warnings

| What happened                             | What Python gets                                                           |
| ----------------------------------------- | -------------------------------------------------------------------------- |
| `check` found problems                    | The list of them; nothing is raised                                        |
| `render` or `format` got text with errors | `diadraw.DiaDrawError`, a `ValueError`, with the problems in `diagnostics` |
| DiaDraw left something out                | A `diadraw.DiaDrawWarning`, through Python's `warnings` module             |

Each problem has a `line`, a `column`, a `severity` and a `message`, and prints as
`3:24: error: Unexpected "42"; …`.

DiaDraw leaves out a library that did not resolve and a layout hint the layout could not
honour. The command line prints the same warnings. To stop on them, call
`warnings.simplefilter("error", diadraw.DiaDrawWarning)` first.

## Editing a diagram

Two more calls are for tools that edit diagrams. `diadraw.Document` holds a model with undo and
redo. `diadraw.update_source` applies one edit to the text and keeps your comments and layout,
the way the canvas writes its edits back:

```python
edit = {"type": "addElement", "element": {"id": "pay", "kind": "system", "name": "Payments"}}
result = diadraw.update_source(source, edit)
open("shop.draw", "w", encoding="utf-8").write(result["source"])
```

## Installing

The package is not on PyPI. Install it from the repository:

| From               | How                                                                                                 |
| ------------------ | --------------------------------------------------------------------------------------------------- |
| A checkout         | `pip install .` in its root. It needs CMake, a C++20 compiler and access to github.com              |
| A ready-made wheel | Download the one for your platform from a run of the repository's `Python` workflow, and install it |

Every function, and how to work on the bindings, is in
[bindings/python/README.md](../../bindings/python/README.md).
