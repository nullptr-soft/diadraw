# Grouping shapes

A group is a frame with a title round shapes that belong together, such as "Backend" round a
service and its database. You make one from what is selected on the canvas, and it becomes a
`group` block in the text.

## Which frame to use

Three kinds of frame look alike and mean different things:

| Frame                                           | What it is                                               | Where it shows    | How to make one                                                                |
| ----------------------------------------------- | -------------------------------------------------------- | ----------------- | ------------------------------------------------------------------------------ |
| A group                                         | Elements put together under a title, in the model        | In every view     | Select them and choose **Group selection**                                     |
| A [box](annotating-a-view.md) from **Annotate** | A dashed line round elements, a remark about one picture | In that view only | **Add shape ▸ Annotate ▸ Box**                                                 |
| A container, such as a system                   | An element of its own, which owns the ones in it         | In every view     | Add it, and [drag the others into it](moving.md#moving-a-box-into-a-container) |

A group is not an element. No line can end on it, and the ids of the elements in it stay as they
are.

## Making a group

Select one or more shapes and press ⌘G (Ctrl+G on Windows and Linux). **Edit ▸ Group selection**,
the bar beside several selected shapes and the menu of a right-click do the same. The new group is
called "Group", and its title is open for typing: type a name and press Enter.

The keys are for what the canvas has selected. If you were typing in the text pane or in a field,
click the canvas first.

```
model {
  web = container "Web"
  // Takes the orders.
  api = container "API"
  mail = container "Mail"
  db = database "Orders"
  api -> db "stores"
}
```

With `api` and `db` grouped as "Backend", this becomes

```
model {
  web = container "Web"
  group "Backend" {
    // Takes the orders.
    api = container "API"
    db = database "Orders"
  }
  mail = container "Mail"
  api -> db "stores"
}
```

The block is written where the first of the elements was, and the others move up to it. Each takes
its comments along: those right above it, and any beside it when nothing else is on its line.

The rest of the text stays as it is. Undo takes back the title you typed, and then the group.

### What can go in one

| You select                              | What happens                                         |
| --------------------------------------- | ---------------------------------------------------- |
| Shapes in one container, or all in none | They are grouped there                               |
| One shape                               | It gets a group of its own                           |
| A shape and something inside it         | The shape is grouped, with what is in it             |
| A group, with shapes beside it or alone | The new group goes round it                          |
| All or some of the shapes in a group    | The new group is made inside that one                |
| Shapes in different containers          | Refused: a group holds elements of one container     |
| Shapes in different groups              | Refused: ungroup them first                          |
| A port, or a row of a table             | Refused: it stays on its element. Select the element |
| A shape that another file declares      | Refused: change that file                            |

When a group is refused, a message says why and nothing changes.

## Moving a shape in or out

Drag a shape onto the group's frame, between the shapes in it or on its title, and let go: it joins
the group. Drag it off the frame, onto empty canvas, and it leaves. While you drag, the frame it
would go into is outlined, and the label says `into group Backend` or `out of group Backend`.

A container's label says `into Shop`, without the word "group". A shape in the group can become a
container too: with the pointer on `api`, the label says `into api`.

| You drag                                           | What happens                                                        |
| -------------------------------------------------- | ------------------------------------------------------------------- |
| A shape onto the frame                             | It joins the group, last in its block                               |
| A shape in a container onto a frame outside it     | It leaves the container too, and its id changes                     |
| A shape from one group onto the frame of another   | It changes groups                                                   |
| A shape from an inner group onto the outer frame   | It stays in the outer group                                         |
| A shape off its frame                              | It leaves the group, and is written right after the group's block   |
| A shape along its own frame                        | It only moves                                                       |
| The only shape drawn in a frame, onto empty canvas | It keeps its group: the frame goes with it. Use **Ungroup** instead |
| Several selected shapes, or a group by its frame   | They move together, and stay in their groups                        |

With `mail` dragged onto the frame of "Backend", the text above becomes

```
model {
  web = container "Web"
  group "Backend" {
    // Takes the orders.
    api = container "API"
    db = database "Orders"
    mail = container "Mail"
  }
  api -> db "stores"
}
```

The shape takes its comments along, as it does into a container.

When the last shape of a group goes into another group or a container, the empty group is removed.
Comments and lines written in the block stay where it was, and so does a block that holds a line
with an error. Undo brings back both.

What happens to the shape's place depends on the view:

| View                                        | The shape's place                                                                                            |
| ------------------------------------------- | ------------------------------------------------------------------------------------------------------------ |
| The one you drag in, arranged by its layout | The layout places it, in the group or outside. Its `pin`, and its name in an `align` or `order`, are removed |
| The one you drag in, with `layout fixed`    | It is pinned where you let go                                                                                |
| Any other                                   | Its lines stay. When it changes its container too, [they go](moving.md#where-the-box-is-placed)              |

To make the frame larger instead, hold Command (Ctrl on Windows and Linux) while you drag: off the
frame, the shape keeps its group, and the frame grows with it. A container still takes it in.

## Changing the title

| Where                | How                                                                                            |
| -------------------- | ---------------------------------------------------------------------------------------------- |
| On the canvas        | Double-click the title, or select the group and press F2                                       |
| The Properties panel | Select the group and type in **Title**                                                         |
| The menus            | **Edit ▸ Edit label** or **Edit ▸ Rename**, or right-click the frame and choose **Edit title** |

Enter applies it and Escape leaves it as it was. A group needs a title, so an empty one is not
taken. Two groups may have the same title.

To select a group, click its title or its frame.

## Ungrouping

Select one or more groups and press ⇧⌘G (Ctrl+Shift+G), or choose **Edit ▸ Ungroup**. The frame
goes and what was in it stays, in the same place in the text and selected on the canvas. When the
group was inside another, its shapes are in that one now.

**Delete** is different: it removes the group and everything in it from the file.

## What it does to the layout

In a view that the layout arranges, the shapes in a group are placed next to each other, so
grouping can move them. In a `layout fixed` view every shape pinned at a place stays there, and the
frame is drawn round them.

Now and then the frame leaves no room for something the view asks for: a shape outside the group
that a `pin` or an `align` keeps beside one inside it, for example. That line of the view is then
removed by the same change, and Undo brings it back together with the old grouping. The same goes
for Ungroup.

## In VS Code

Right-click a selection in the preview for **Group Selection** and **Ungroup**, and double-click a
group's title to change it. The two commands have no keys there, because VS Code uses Ctrl+G to go
to a line.
