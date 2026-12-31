# A tour of the app

The web app and the desktop app have the same window. This page names its parts and says where to
find the things people look for first.

![The app's window with twelve numbered parts: menus, the Source, Split and Canvas switch, three buttons, text, status line, undo, Add shape, views, canvas, zoom, grid and Properties](images/window.png)

## The parts of the window

| Part                                        | What it does                                                                                         |
| ------------------------------------------- | ---------------------------------------------------------------------------------------------------- |
| 1 · The menus                               | Every command. In the desktop app they are in your system's menu bar or at the top of the window     |
| 2 · **Source**, **Split**, **Canvas**       | Show the text, both, or the canvas alone. See [Hiding the text and the properties](panels.md)        |
| 3 · **Present**, **Share link**, **Export** | Show the diagram full screen, copy a link that holds it, or save it as a picture or a file           |
| 4 · The text                                | The diagram as text. This is what DiaDraw saves                                                      |
| 5 · The status line                         | How many problems the text has, and where the caret is. Click a problem count to go to the first one |
| 6 · Undo and redo                           | One history for the text and the canvas                                                              |
| 7 · **Add shape**                           | Every shape as it looks, with a search. See [Adding a shape](#adding-a-shape)                        |
| 8 · The view                                | Which view the canvas draws. The list also adds, renames and removes [views](what-a-view-shows.md)   |
| 9 · The canvas                              | The view, drawn. What you change here is written into the text                                       |
| 10 · Zoom                                   | Out, back to 100%, in, and **Fit view**                                                              |
| 11 · The grid                               | Shows or hides [the grid](grid.md)                                                                   |
| 12 · **Properties**                         | The name, kind and look of what is selected. The button above it opens and closes the panel          |

The dark bar beside the selected box has what you do most with a box: **Rename**, **Connect**,
**Duplicate** and, under the three dots, more.

## One diagram, two sides

A document has one `model`, which says what exists, and one or more `view`s. The canvas draws one
view at a time.

- Change the text, and the canvas follows as you type.
- Change the canvas, and only the lines it needs to change are rewritten in the text.
- Select a box on the canvas, and the text marks the line that declares it.

A mistake in the text is underlined, and a line above the canvas says what is wrong. The rest of
the diagram keeps drawing.

## Adding a shape

Click **Add shape**, or press Shift+A. It lists the common shapes first, then the libraries:
flowchart, UML, ER, BPMN, C4, the clouds and more.

![Add shape with the Flowchart library chosen: its kinds by group, each with a small picture](images/add-shape.png)

## Where to find things

| To                                 | Use                                                                                                                        |
| ---------------------------------- | -------------------------------------------------------------------------------------------------------------------------- |
| Open and save diagrams             | The **File** menu: files on your computer, in this browser, or in [Google Drive or OneDrive](cloud-storage.md)             |
| Start from an example              | **File ▸ Examples…**, which lists [the examples](examples.md) by notation                                                  |
| Bring in another tool's diagram    | **File ▸ Import…**: Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN and CMMN. See [Import and export](import-export.md) |
| Save a picture                     | **Export**: [SVG, PNG, PDF and more](exporting.md)                                                                         |
| Show the diagram to someone        | **Share link**: the link itself carries the document, so there is no server in between                                     |
| Change a box or a line             | Select it, then use [the Properties panel](element-properties.md)                                                          |
| Change the text on a box or a line | Double-click it                                                                                                            |
| Connect two boxes                  | Select one, then drag the round handle at its side to the other. See [Relationships](relationships.md)                     |
| Tidy the text                      | **Edit ▸ Format source**. See [Formatting the text](formatting.md) for its settings                                        |
| See the gestures and keys          | **Help ▸ Mouse and keyboard**, or F1                                                                                       |

## Taking the tour in the app

**Help ▸ Tutorials ▸ Take the tour** teaches the same window by doing: four steps, about two
minutes. See [The app's tutorials](tutorials.md).
