# Import and export

DiaDraw reads the files of seven other tools and formats, and writes five formats.

| Format                             | Import                                          | Export                 |
| ---------------------------------- | ----------------------------------------------- | ---------------------- |
| [Mermaid](#mermaid)                | `.mmd`, `.mermaid`                              |                        |
| [PlantUML](#plantuml)              | `.puml`, `.plantuml`                            |                        |
| [Structurizr](#structurizr)        | `.dsl`, `.json`                                 |                        |
| [draw.io](#drawio)                 | `.drawio`, `.xml`, `.drawio.svg`, `.drawio.png` | `.drawio`              |
| [BPMN](#bpmn-dmn-and-cmmn)         | `.bpmn`, `.xml`                                 | `.bpmn`                |
| [DMN and CMMN](#bpmn-dmn-and-cmmn) | `.dmn`, `.cmmn`, `.xml`                         |                        |
| Pictures                           |                                                 | `.svg`, `.png`, `.pdf` |

## How to import

| Where                           | How                                                        |
| ------------------------------- | ---------------------------------------------------------- |
| The web app and the desktop app | **File ▸ Import…**, pick the format, then **Choose file…** |
| VS Code                         | **DiaDraw: Import Diagram…**                               |
| The command line                | `diadraw import diagram.mmd -o diagram.draw`               |

The result is a new document. The file you imported is not changed.

What has no place in DiaDraw is left out, and you get a list of it, with its line in the file. The
app shows the list above the canvas, VS Code in the Problems panel, and the command line prints it.

## How to export

| Where                           | How                                              |
| ------------------------------- | ------------------------------------------------ |
| The web app and the desktop app | **File ▸ Export…**, or **Export** in the top bar |
| VS Code                         | **DiaDraw: Export Diagram…**                     |
| The command line                | `diadraw render diagram.draw -o diagram.svg`     |

[Exporting a diagram](exporting.md) describes the dialog, the file names, and what a PDF holds.

## Mermaid

| Imported                                            | Not imported                                 |
| --------------------------------------------------- | -------------------------------------------- |
| Flowcharts, sequence, class, state and ER diagrams  | Gantt charts, pie charts and quadrant charts |
| C4, mindmaps, requirement and architecture diagrams | User journeys, timelines and Git graphs      |
|                                                     | Kanban boards, block diagrams and a few more |

Styles, icons and links are left out. DiaDraw lays the diagram out itself.

## PlantUML

| Imported                                                   | Not imported                |
| ---------------------------------------------------------- | --------------------------- |
| Class, object, component, deployment and use case diagrams | Gantt charts                |
| State, activity and sequence diagrams                      | Timing and network diagrams |
| C4-PlantUML, mindmaps and WBS                              | JSON, YAML and a few more   |

`!include` of C4-PlantUML works with no connection to the internet: DiaDraw has a copy.

## Structurizr

Both the DSL and a workspace's JSON are read, with every kind of view but image views. A dynamic
view becomes a [scenario](../dsl/scenarios.md), drawn as numbered lines between the boxes.

The JSON holds positions, so its boxes stay where they were. From the DSL, DiaDraw lays the views
out.

[Gotchas for Structurizr users](../dsl/gotchas-for-structurizr-users.md) lists the words that mean
something else here.

## draw.io

The boxes keep their positions, their sizes and the way their lines run. Each page becomes a view.

| You want                                  | Do this                                                           |
| ----------------------------------------- | ----------------------------------------------------------------- |
| To send the diagram back to draw.io later | Leave **Keep draw.io properties** ticked                          |
| Clean text                                | Untick it, or [remove the properties](import-properties.md) later |
| DiaDraw to lay the diagram out            | Import it on the command line with `--geometry drop`              |

A picture that draw.io saved with the diagram inside is read when its name ends in `.drawio.svg` or
`.drawio.png`. Rename it if it does not.

An export writes each view as a page.
[Diagrams imported from draw.io](../dsl/drawio-diagrams.md) says what the text looks like.

## BPMN, DMN and CMMN

The shapes keep their positions, and each diagram in the file becomes a view. They become the kinds
of the [bpmn](../libraries/bpmn.md#import-and-export), [dmn](../libraries/dmn.md) and
[cmmn](../libraries/cmmn.md) libraries.

BPMN can go back: the export writes BPMN 2.0 with its diagrams.
