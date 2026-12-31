# DiaDraw in VS Code

The extension draws a `.draw` file on a canvas beside its text. You can edit either side, as in the
web app. It has no download yet: [build it from the source](install.md#from-the-source).

## Starting

These commands are in the Command Palette, under **DiaDraw:**.

| To                                | Run                                   |
| --------------------------------- | ------------------------------------- |
| Start a new diagram               | **DiaDraw: New Diagram**              |
| Start from an example             | **DiaDraw: Open Example…**            |
| Draw a `.draw` file you have open | **DiaDraw: Open Preview to the Side** |
| Use the canvas alone              | **DiaDraw: Open Canvas**              |
| Bring in another tool's file      | **DiaDraw: Import Diagram…**          |

The **DiaDraw** icon in the Activity Bar opens a sidebar with the diagram's views and the shapes you
can add.

**DiaDraw: Get Started** is a walkthrough in three steps.

## In the text

| You get                                | How                                                        |
| -------------------------------------- | ---------------------------------------------------------- |
| Syntax colouring                       | In `.draw` files, and in ` ```diadraw ` blocks in Markdown |
| Errors as you type                     | In the text and in the Problems panel                      |
| Suggestions                            | As you type, or with your editor's key for them            |
| What a name is                         | Hover over it                                              |
| A jump to where an element is declared | **Go to Definition**                                       |
| The parts of the file                  | The Outline                                                |
| A fix for a misspelled name            | The light bulb, or **Quick Fix…**                          |
| Tidy text                              | **Format Document**                                        |

## On the canvas

The canvas works as it does in the web app, so [the guide](README.md) holds here too:
[moving](moving.md), [connecting](relationships.md), [adding notes](annotating-a-view.md) and the
rest. Each change on the canvas is one step for VS Code's Undo.

These have another place in VS Code:

| To                                      | In VS Code                                           |
| --------------------------------------- | ---------------------------------------------------- |
| Add a shape                             | The sidebar, **Add Shape** on the canvas, or Shift+A |
| Change a shape or a line                | **Properties** on the canvas's toolbar               |
| Choose, add or rename a view            | Click the view's name above the canvas               |
| Present the diagram                     | **DiaDraw: Present Diagram**                         |
| Export it                               | **DiaDraw: Export Diagram…**                         |
| Share it as a link                      | **DiaDraw: Share Link…**                             |
| Go from the text to the canvas and back | **Reveal on Canvas**, **Reveal in Source**           |

While the text has an error, the canvas shows the error and cannot be edited.

## What is different from the app

- PDF pages are pictures. For drawings that stay sharp, export SVG.
- Google Drive and OneDrive have no sign-in here. Open a folder that they sync to your computer.
- [The app's tutorials](tutorials.md) run only in the web and desktop apps.

## Settings

Search the settings for `diadraw`. All three are off at first.

| Setting                      | What it does                                                                  |
| ---------------------------- | ----------------------------------------------------------------------------- |
| **Check Notation**           | Warns about shapes that are not of [their view's notation](notation-check.md) |
| **Format: Wrap Properties**  | Puts the properties of long statements on their own lines                     |
| **Format: Group Statements** | Sorts a model into elements, connections and scenarios when it formats        |

Indentation follows the editor's own tab size.
