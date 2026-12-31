# Exporting a diagram

**File ▸ Export** saves a diagram as SVG, PNG, PDF, draw.io or BPMN. The dialog shows the current
view and asks for three things:

| It asks for   | What to know                                                                                 |
| ------------- | -------------------------------------------------------------------------------------------- |
| **File name** | It starts as the diagram's name. Type the name without an extension; the format adds its own |
| **Format**    | SVG and PNG hold one view. PDF, draw.io and BPMN hold a page for each view you include       |
| **Include**   | The current view, or all views                                                               |

All views as SVG or PNG make one file for each view. Its name is the file name, a dash and the
view: `shop-Containers.svg`, `shop-Components.svg`.

## Where the files go

| App         | One file                                    | Several files                                            |
| ----------- | ------------------------------------------- | -------------------------------------------------------- |
| Web app     | The browser downloads it                    | The browser downloads each one                           |
| Desktop app | A save dialog opens with the name filled in | You pick a folder; the app asks before it replaces files |

## PDF

Each page is the size of its view, and stays sharp at any zoom. The text is in the font the diagram
uses on the canvas, and you can select it, search it and copy it.

A few things are put in as pictures, at 288 dots to the inch, because the PDF cannot hold them as
drawings or text:

- names in Chinese, Japanese, Korean, Arabic or Hebrew, and emoji
- text in a font of your own (`fontFamily`), other than Helvetica and Arial
- library shapes and imported images with gradients, shadows or photographs

They look as they do on the canvas, but their text cannot be selected.

## draw.io

A UML component that lists its interfaces becomes a draw.io class box, with a row for each name. A
class box cannot hold other elements, so a component with elements inside it is exported without
its lists. The app says so after the export.

A view whose notation draws the model's elements in other places, such as `er:chen` or
`uml:interfacelists`, is exported as its library draws it without the notation. The app says so too.
