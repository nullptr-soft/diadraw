# Removing import properties

An import keeps some of the other tool's own data as properties, which show up in the text:

```
api = process "API" prop "drawio.id" "2" prop "drawio.style" "rounded=1;whiteSpace=wrap;html=1;"
```

If you will go on editing the diagram in DiaDraw and never send it back, you can take them out.

| Where                           | How                                                                                                                              |
| ------------------------------- | -------------------------------------------------------------------------------------------------------------------------------- |
| The web app and the desktop app | Choose **Diagram ▸ Remove import properties**                                                                                    |
| On the command line             | `diadraw strip shop.draw --write`, or `-o out.draw` for a copy, which leaves the file alone; without either it prints the result |
| An AI agent                     | The `strip` [tool](agents.md#what-the-agent-can-do), with `write: true` for files                                                |

In the apps a single **Undo** (Ctrl+Z, or ⌘Z on a Mac) brings them back.

## What goes and what stays

| Goes                | Written by the import of | What it is for                                                                                                |
| ------------------- | ------------------------ | ------------------------------------------------------------------------------------------------------------- |
| Every `drawio.*`    | draw.io                  | The draw.io export reads most of it: each cell's id, style, HTML label and anchor. The layer is only a record |
| `structurizr.style` | Structurizr              | A record of the element's styles. The import has turned those it knows into a look; the others are only here  |

Everything else stays as you wrote it, with its comments: names, notes, looks, positions, and the
properties that are your own data. So do these properties of other imports:

| Stays                             | Written by the import of | Why                                              |
| --------------------------------- | ------------------------ | ------------------------------------------------ |
| `sprite`, `type`, `order`, `tags` | C4-PlantUML              | Nothing tells them from yours                    |
| `bpmn.*`                          | BPMN                     | The [BPMN export](exporting.md) writes them back |
| `dmn.id`, `cmmn.id`               | DMN, CMMN                | They are the file's own ids                      |

Only the open file changes. Other files that it imports keep theirs.

## What it changes

The diagram draws the same, but for the type line of a shape from draw.io's C4 palette, which still
reads `drawio.style`.

An export to draw.io afterwards gives every cell a new id, and makes its style from its look. What
only draw.io's own data said is gone:

- A stencil comes back as a rounded box.
- A label loses the colours and fonts of its parts.
- An anchor or a made-up start event becomes an ordinary cell.

On the command line there is no undo, so keep the `.drawio` file or a copy.

Mend a file from [an older import](../dsl/drawio-diagrams.md#a-file-from-an-older-import), which
reports an error, before you strip it. Without `drawio.id` that error becomes one for each look, and
none of them says to write `theme drawio`.

To leave draw.io's properties out from the start, see
[Importing without draw.io properties](../dsl/drawio-diagrams.md#importing-without-drawio-properties).
