# Folding blocks in the text

A long diagram is easier to find your way around with some of its blocks folded away. Folding
hides the lines of a block in the text pane, and changes nothing else.

## Folding and unfolding

Every block that spans several lines has a small arrow in the margin, between the line numbers
and the text: `⌄` while the block is open, `›` while it is folded.

| To                 | Do this                                                                   |
| ------------------ | ------------------------------------------------------------------------- |
| Fold a block       | Click its `⌄`, or press Ctrl+Shift+[ with the caret on its first line     |
| Unfold it          | Click its `›` or the `…` after its `{`, or press Ctrl+Shift+] on its line |
| Fold every block   | Press Ctrl+Alt+[                                                          |
| Unfold every block | Press Ctrl+Alt+]                                                          |

On a Mac, the keys for one block are ⌘⌥[ and ⌘⌥].

A folded block keeps its first line, with `…` after the `{`, and its `}` moves up under it:

```
⌄ model {
›   shop = system "Shop" {…
    }
    customer -> shop "buys"
  }
```

## What can be folded

- the `model` block and each `view`;
- an element with children, such as a system with its containers or a group;
- a scenario and each frame in it, such as `alt` and its `else`;
- a `style` or `theme` block.

A block written on one line has no arrow.

## What folding leaves alone

Folding only changes what the text pane shows. The file, the canvas and undo are not affected,
and copying or saving keeps every line.

| When you                                 | The folded block                  |
| ---------------------------------------- | --------------------------------- |
| Edit the text around it                  | Stays folded                      |
| Undo or redo an edit                     | Stays folded                      |
| Select one of its elements on the canvas | Opens, to show the element's line |

## In the other editors

The desktop app and the Confluence macro's editor fold as the web app does. In VS Code,
DiaDraw's language server gives the same blocks to the editor's own folding.
