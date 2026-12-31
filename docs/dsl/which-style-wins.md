# Which style wins

Several things give an item its look: the theme, its kind, and every `style` block that reaches it.
Each sets only its own keys. Where two set the same key, the one later in the order below wins,
and within one step the later block wins.

## An element

| Step | What applies                                                                                                                   |
| ---- | ------------------------------------------------------------------------------------------------------------------------------ |
| 1    | The theme                                                                                                                      |
| 2    | [A declared kind's](your-own-kinds.md) look                                                                                    |
| 3    | `*` blocks                                                                                                                     |
| 4    | Kind blocks, a base kind's under the kind's                                                                                    |
| 5    | The theme's tag rules but `external`'s, in the theme's own order. Its [predefined styles](predefined-styles.md) are among them |
| 6    | Tag blocks                                                                                                                     |
| 7    | Kind-and-tag blocks                                                                                                            |
| 8    | Blocks that name the element                                                                                                   |
| 9    | Blocks that name the element with a tag                                                                                        |

```
style * { fontColor "#334155" }          // step 3
style container { fill "#438dd5" }       // step 4
style tag "legacy" { fill "#999999" }    // step 6: a legacy container is grey
style shop.db { fill "#fee2e2" }         // step 8: shop.db is pink, legacy or not

model {
  shop = system "Shop" {
    db = container "Orders" tag "legacy"
    api = container "API" tag "legacy"
  }
}
```

A view's `notation` changes a library kind's look in that view at step 2, the step of a kind's own
look: over the theme, under every style block.

A `c4:instance` drawn as another element is styled as that element, then by its own blocks from
step 4 on. A kind declared on the instance comes first, so over the `*` blocks.

## A relationship

| Step | What applies                                                                                                       |
| ---- | ------------------------------------------------------------------------------------------------------------------ |
| 1    | The theme                                                                                                          |
| 2    | `relationship` blocks                                                                                              |
| 3    | Its [relationship kind's](relationship-kinds.md) drawing, in the view's notation when it has one                   |
| 4    | The look of the interface it ends at (see [Provided and required interfaces](provided-and-required-interfaces.md)) |
| 5    | A declared kind's own keys                                                                                         |
| 6    | Kind blocks                                                                                                        |
| 7    | The theme's tag rules                                                                                              |
| 8    | Tag blocks                                                                                                         |
| 9    | Kind-and-tag blocks                                                                                                |
| 10   | Blocks that name the line                                                                                          |

Step 3 is over step 2, so a block for every line leaves an inheritance's triangle alone.

## Where a theme's rules come

A theme is the lowest layer of a drawing's look. It is under a kind's look, whether a declared
kind's or a library kind's colours, and under the document's own `style` blocks. Only its tag
rules, but `external`'s, go higher.

- Within the theme, the rules apply in the document's order: `*`, kind, tag, kind and tag, and the
  nearer kind first.
- A theme's rules go after those of the theme it extends, so of two as specific its own win.
- A theme's `fill`, `stroke` and `fontColor` are the element's colours, which any `style` block or
  kind's look overrides, but for its tag rules.
- A label drawn outside its shape, on the canvas, is in `labelText` unless the document sets
  `fontColor`. That is a stick figure's label, an actor's, or one under an icon.

### A theme's tag rules

A theme's tag rules, but `external`'s, take the tag step of the document's order: step 5 for an
element and step 7 for a line.

| They are | What                                                                                    |
| -------- | --------------------------------------------------------------------------------------- |
| Over     | A kind's look, a library kind's own colours too, and the document's `*` and kind blocks |
| Under    | The document's tag blocks and the blocks that name the item                             |

So `style container { fill … }` does not hide a blue container, and a document's own
`style tag "blue"` restyles it.

- The theme's kind-and-tag rules, such as `style process tag "blue"`, come at that step too.
- Among themselves they keep the theme's own order, so within the theme the more specific still
  wins.
- All of them come before the document's tag blocks.
- The theme's other rules, `external`'s among them, stay in the theme's layer, under every block
  of the document.

## Under the `drawio` theme

In a document with the `drawio` theme, the steps from tag blocks on are an item's own draw.io
style:

| Item                             | How it is drawn                                                                                           |
| -------------------------------- | --------------------------------------------------------------------------------------------------------- |
| With a tag or kind-and-tag block | The draw.io way, white fill and black stroke, for what those blocks and the blocks that name it leave out |
| Without one                      | With the theme's look, whatever a block that names it changes                                             |

This is the document's theme: `theme drawio` in a view changes the view's colours and fonts alone.
