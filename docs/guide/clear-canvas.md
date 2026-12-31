# Clearing the canvas

**Clear canvas** starts the diagram you have open again from nothing. Everything goes: elements,
relationships, views, styles and themes.

| Where                           | How                                                                                  |
| ------------------------------- | ------------------------------------------------------------------------------------ |
| The web app and the desktop app | Choose **Diagram ▸ Clear canvas…**                                                   |
| VS Code                         | Run **DiaDraw: Clear Canvas…** from the Command Palette, or right-click empty canvas |

## What is left

The text becomes an empty model, and the canvas shows its one, empty view:

```
model {
}
```

The file stays open under the same name, so the next save writes the empty diagram over it.

## When the app asks first

| The diagram                                     | What happens                 |
| ----------------------------------------------- | ---------------------------- |
| Has changes that are not saved                  | The app asks before clearing |
| Was never saved to a file or to a storage place | The app asks before clearing |
| Is saved, and nothing has changed since         | It is cleared at once        |
| Is already empty                                | Nothing happens              |

A diagram in the web app that was never saved counts as unsaved, so the web app asks about it
every time.

## Bringing the diagram back

Clearing is one change, like any other edit. A single **Undo** (Ctrl+Z, or ⌘Z on a Mac) brings
the whole diagram back, in the text and on the canvas. The canvas then shows the diagram's first
view.

## When you want something else

| To                                 | Use                                                     |
| ---------------------------------- | ------------------------------------------------------- |
| Keep the diagram and start another | **File ▸ New** in the desktop app, which opens a window |
| Reset the zoom, not the diagram    | **View ▸ Actual size** (Ctrl+0, or ⌘0)                  |
| See the whole diagram              | **View ▸ Fit view** (Ctrl+Shift+H, or ⇧⌘H)              |

In the web app **File ▸ New** takes the place of the open diagram, after asking about changes that
are not saved.
