# Hiding the text and the properties

The web app and the desktop app show three things side by side: the text on the left, the canvas in the middle and
the properties panel on the right. Hide either side to give the canvas the whole window, for
example to present a diagram or to draw on a small screen, and show it again when you need it.

- **Text pane:** **View ▸ Source**, the left panel button at the top right, or ⌘B (Ctrl+B).
- **Properties panel:** **View ▸ Properties**, the right panel button at the top right, or ⌥⌘B
  (Ctrl+Alt+B).

The same command shows the side again, with the width you last gave it. A hidden side keeps
working: the text is still the source of truth, so a change on the canvas still lands in it,
and Undo still covers both. If the keyboard was in the side you hide, it moves to the canvas.

Each window keeps its own panel choices. Changing them leaves the diagram text untouched.

## Pinning Properties

On macOS and the web, a new window opens with Properties pinned if it is at least 1,400
points wide on Mac or 1,400 pixels wide in the browser. In a narrower window, use the
Properties button above the canvas to open the panel.

Use **View ▸ Pin Properties** or the pin in the panel header to keep Properties open when
you clear the selection. With the pin off, click empty canvas or press Escape on the canvas
to dismiss the panel. You can close a pinned panel and reopen it with the pin still on.

## Presenting

Choose **View ▸ Present** or press Ctrl+Enter (⌘Enter on Mac), in the web app and the desktop
app.

The drawing fills the screen with a small bar below it. Use **Previous** and **Next**, the
left and right arrows, or Page Up and Page Down to move through the views. Space advances
one view. After the last view you return to the first. Press Escape or choose **Exit** to
return to editing the view on screen. Presenting leaves the diagram text unchanged.

In the web and desktop apps, zoom in to look closer at part of a view with **+** in the bar or the + key, and out with **−**
or the - key; the editor's zoom shortcuts work too. Ctrl+scroll (⌘+scroll on Mac) or a trackpad
pinch zooms at the pointer. A zoomed view pans when you drag it or scroll. Choose the zoom level
in the bar or press 0 to fit the whole view on screen again. The next view always starts fitted.

## Where the diagram sits

When the web app opens a diagram, or you choose another view, the view shows whole: a diagram
larger than the canvas is zoomed out to fit, a smaller one is drawn at 100%, and it stays centred
on the canvas as the window or the sides change size. **Fit view** in the zoom control at the
bottom right of the canvas (⇧⌘H, or Ctrl+Shift+H) fits it again.

## The source's status line

On macOS and the web, the status line shows the cursor's line and column and counts errors
and warnings. Click the count to select the first error, or the first warning if there are no
errors.

In the web app, right-click a declaration for **Reveal on canvas**, which selects the element or line declared there on the canvas and scrolls to it (on a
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
