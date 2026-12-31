# Hiding the text and the properties

The web app and the desktop app show the text on the left, the canvas in the middle and the
Properties panel on the right. Hide either side to give the canvas the whole window, for example
to present a diagram or to draw on a small screen.

On a Mac, press ⌘ where this page says Ctrl, and ⌥ where it says Alt.

## The text and the canvas

The switch in the middle of the top bar chooses what the window shows. **View ▸ Workspace** has
the same three choices.

| Workspace  | The window shows           |
| ---------- | -------------------------- |
| **Source** | The text alone             |
| **Split**  | The text beside the canvas |
| **Canvas** | The canvas alone           |

Ctrl+B hides the text and shows it again: from **Split** or **Source** it goes to **Canvas**, and
from **Canvas** to **Split**.

In **Split**, drag the border between the text and the canvas to change the text's width. The text
comes back with that width after you hide it.

A hidden text pane keeps working. The diagram is still drawn from the text, so a change on the
canvas lands in it, and Undo takes it back. If the caret was in the text when you hid it, the keys
go to the canvas.

## The Properties panel

The panel shows the properties of what is selected on the canvas. With nothing selected, it shows
the diagram's and the view's. Selecting something does not open the panel.

| To                     | Do this                                                                                                                   |
| ---------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| Show or hide the panel | Choose **View ▸ Properties**, press Ctrl+Alt+B, or use the Properties button at the right end of the bar above the canvas |
| Close it               | Click the × in its header                                                                                                 |
| Change its width       | Drag its border with the canvas                                                                                           |
| Keep it open           | Click the pin in its header, or choose **View ▸ Pin Properties**                                                          |

The pin decides what Escape on the canvas, or a click on empty canvas, does to the panel:

| Pin | The panel                                                     |
| --- | ------------------------------------------------------------- |
| Off | Closes                                                        |
| On  | Stays open, and shows the diagram's and the view's properties |

- A window at least 1,400 pixels wide opens with the panel shown and pinned. A narrower one opens
  with the panel closed.
- A pinned panel that you close is still pinned when you open it again.
- **View ▸ Pin Properties** is available while the panel is shown.

## What a window keeps

Each window has its own workspace, pane widths and pin. None of them is written into the diagram's
text. A window that is opened or reloaded starts in **Split** again, with the panes at their first
widths.

A window narrower than 980 pixels is laid out for a small screen:

- **Split** puts the canvas above the text.
- The Properties panel opens over the canvas and has no pin.
- The menus are behind the ☰ button at the top left.

## Presenting

Choose **View ▸ Present**, click the Present button at the top right, or press Ctrl+Enter. The
view fills the screen, made larger or smaller to fit it, with a small bar under it. The bar names
the view and its place among the views, such as `2 / 3`.

| To                               | Do this                                                     |
| -------------------------------- | ----------------------------------------------------------- |
| Go to the next view              | Press →, Page Down or Space, or click the bar's right arrow |
| Go to the previous view          | Press ← or Page Up, or click the bar's left arrow           |
| Zoom in or out                   | Press + or -, or click **+** or **−** in the bar            |
| Zoom at the pointer              | Hold Ctrl and scroll, or pinch on a trackpad                |
| Move a zoomed view               | Drag it, or scroll                                          |
| Fit the view to the screen again | Press 0, or click the zoom level in the bar                 |
| Stop presenting                  | Press Escape, or click **Exit** in the bar                  |

After the last view comes the first, and each view starts fitted to the screen. The editor's zoom
keys work too. Stopping returns you to editing the view that was on screen, and presenting changes
nothing in the text.

## Where the diagram sits

When the app opens a diagram, or you choose another view, the whole view shows:

- A diagram larger than the canvas is zoomed out to fit it.
- A smaller one is drawn at 100%.
- Either stays in the middle of the canvas as the window or the panes change size.

The zoom control is at the bottom left of the canvas, and the **View** menu has the same commands.

| Control         | What it does                                                  | Key               |
| --------------- | ------------------------------------------------------------- | ----------------- |
| **−** and **+** | Zoom out and in                                               | Ctrl+- and Ctrl+= |
| The percentage  | Goes back to 100%                                             | Ctrl+0            |
| **Fit view**    | Fits the view, and keeps it fitted as the canvas changes size | Ctrl+Shift+H      |

Zooming by hand turns **Fit view** off, and the view then keeps its zoom. Holding Ctrl while you
scroll, or a pinch on a trackpad, zooms at the pointer.

## The status line under the text

| Part             | Shows                                                              |
| ---------------- | ------------------------------------------------------------------ |
| Left, the count  | **No problems**, or the errors and warnings: `1 error, 2 warnings` |
| Right, the caret | Its line and column: `Ln 3, Col 19`                                |

Click the count to select the first error in the text, or the first warning when there are no
errors.

## From the text to the canvas

Right-click in the text and choose **Reveal on canvas**:

| Right-click on                            | Reveal on canvas                                    |
| ----------------------------------------- | --------------------------------------------------- |
| An element's declaration                  | Selects the element on the canvas and scrolls to it |
| A line's statement                        | Selects the line                                    |
| A view's declaration, such as `view ci {` | Shows that view                                     |

When the view on screen does not draw the element or the line, the app says so and selects nothing.

## The text and the canvas point at each other

Each side shows where you are in the other:

| When you                                                        | The other side                                                  |
| --------------------------------------------------------------- | --------------------------------------------------------------- |
| Select shapes or lines on the canvas                            | The text marks each declaration with a tint and a bar beside it |
| Select one shape on the canvas                                  | The caret also moves to the shape's name in the text            |
| Put the caret in an element's declaration or a line's statement | The canvas outlines that shape or line                          |
| Hover over an element's name anywhere in the text               | The canvas tints that shape faintly                             |
| Change something on the canvas                                  | The lines the change wrote light up in the text for a moment    |

The outline is not a selection: the canvas's keys still act on what is selected there. None of
this writes anything into your text.
