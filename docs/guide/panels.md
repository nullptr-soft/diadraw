# Hiding the text and the properties

Every app shows three things side by side: the text on the left, the canvas in the middle and
the properties panel on the right. Hide either side to give the canvas the whole window, for
example to present a diagram or to draw on a small screen, and show it again when you need it.

| App     | Text pane                                                      | Properties panel                                                           |
| ------- | -------------------------------------------------------------- | -------------------------------------------------------------------------- |
| Web app | the **Text pane** box on the ribbon's View tab, or ⌘B (Ctrl+B) | the **Properties panel** box on the ribbon's View tab, or ⌥⌘B (Ctrl+Alt+B) |
| macOS   | **View ▸ Show Text Pane** (⌘B)                                 | **View ▸ Show Properties Panel** (⌥⌘B)                                     |
| Linux   | **Show Text Pane** in the menu (Ctrl+B)                        | **Show Properties Panel** in the menu (Ctrl+Alt+B)                         |
| Windows | **View ▸ Show Text Pane** (Ctrl+B)                             | **View ▸ Show Properties Panel** (Ctrl+Shift+B)                            |

The same command shows the side again, with the width you last gave it. A hidden side keeps
working: the text is still the source of truth, so a change on the canvas still lands in it,
and Undo still covers both. If the keyboard was in the side you hide, it moves to the canvas.

Which sides show is part of the window, not of the drawing: it writes nothing into your text,
and a new window, or a reload of the web app, shows both again.
