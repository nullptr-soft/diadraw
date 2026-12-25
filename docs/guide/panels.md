# Hiding the text and the properties

Every app shows three things side by side: the text on the left, the canvas in the middle and
the properties panel on the right. Hide either side to give the canvas the whole window, for
example to present a diagram or to draw on a small screen, and show it again when you need it.

| App     | Text pane                                                                 | Properties panel                                                                    |
| ------- | ------------------------------------------------------------------------- | ----------------------------------------------------------------------------------- |
| Web app | **View ▸ Source**, the left panel button at the top right, or ⌘B (Ctrl+B) | **View ▸ Properties**, the right panel button at the top right, or ⌥⌘B (Ctrl+Alt+B) |
| macOS   | **View ▸ Show Text Pane** (⌘B)                                            | **View ▸ Show Properties Panel** (⌥⌘B)                                              |
| Linux   | **Show Text Pane** in the menu (Ctrl+B)                                   | **Show Properties Panel** in the menu (Ctrl+Alt+B)                                  |
| Windows | **View ▸ Show Text Pane** (Ctrl+B)                                        | **View ▸ Show Properties Panel** (Ctrl+Shift+B)                                     |

The same command shows the side again, with the width you last gave it. A hidden side keeps
working: the text is still the source of truth, so a change on the canvas still lands in it,
and Undo still covers both. If the keyboard was in the side you hide, it moves to the canvas.

Which sides show is part of the window, not of the drawing: it writes nothing into your text,
and a new window, or a reload of the web app, shows both again.

## Presenting

- In the web app, choose **View ▸ Present** or press Ctrl+Enter (⌘Enter on Mac).
- On macOS, choose **View ▸ Presentation Mode** or press ⌥⌘P.
- On Windows, choose **View ▸ Presentation Mode** or press Ctrl+Shift+P.
- In GTK, choose **Presentation Mode** in the main menu or press Ctrl+Alt+P.

The drawing fills the screen with a small bar below it. Use **Previous** and **Next**, the
left and right arrows, or Page Up and Page Down to move through the views. Space advances
one view. After the last view you return to the first. Press Escape or choose **Exit** to
return to editing the view on screen. Presenting leaves the diagram text unchanged.

## Where the diagram sits

When the web app opens a diagram, or you choose another view, the view shows whole: a diagram
larger than the canvas is zoomed out to fit, a smaller one is drawn at 100%, and it stays centred
on the canvas as the window or the sides change size. **Fit view** in the zoom control at the
bottom right of the canvas (⇧⌘H, or Ctrl+Shift+H) fits it again.

## The source's status line

Under the text, the web app shows the cursor's line and column and how many errors and warnings
the text has; click the count to go to the first one. Right-click a declaration for **Reveal on
canvas**, which selects the element or line declared there on the canvas and scrolls to it (on a
view's declaration, it shows that view).

## The text and the canvas point at each other

In the web app, each side shows where you are in the other:

- Select a shape or a line on the canvas and its declaration in the text is marked with a bar
  beside it (one shape also moves the text cursor to its name).
- Put the text cursor in a declaration, or in a line's statement, and the canvas outlines that
  shape or line. The outline is not a selection: the canvas's keys still act on what is
  selected there.
- Hover over an element's name in the text, where it is declared or wherever it is used, and the
  canvas tints that shape faintly.
- A change made on the canvas (dragging a shape, renaming one, editing it in the properties)
  briefly lights up the lines of the text it wrote.

None of this writes anything into your text.
