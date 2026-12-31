# Annotating a view

A view can carry things that belong to it and not to the model:

| Annotation | What it is                                           |
| ---------- | ---------------------------------------------------- |
| Note       | A remark beside an element, or at a place of its own |
| Text       | A line of text, such as a title                      |
| Box        | A dashed box around a few elements                   |
| Legend     | A list of what the view draws                        |
| Arrow      | A line from one of these to an element or to another |

They are drawn only in the view they are written in, and the model's elements and relationships
know nothing of them. [Notes and decorations](../dsl/decorations-and-connectors.md) and
[Arrows to and from decorations](../dsl/decoration-arrows.md) have the lines they write.

A box is a remark about one picture. To put shapes together in the model, with a frame in every
view, [group them](grouping.md).

## Adding one

In the web app and the desktop app, **Add shape** lists the first four under **Annotate**, after
**Common shapes**. Searching for "note", "box" and so on finds them too. A click adds one to the
view on the canvas and selects it, as one change that Undo takes back.

| Click, with this selected    | What it writes, and where the annotation goes                                         |
| ---------------------------- | ------------------------------------------------------------------------------------- |
| **Note**, one element        | `note "Note" right of lint`, beside the element and joined to it by a dashed line     |
| **Note**, nothing or several | `note "Note" at 587, 136`, its top-left corner in the middle of what the canvas shows |
| **Box**, one element or more | `box "Box" around lint unit e2e`, around them                                         |
| **Box**, nothing             | `box "Box" at 587, 136 size 240, 160`, at the same corner and 240 by 160 units        |
| **Text**                     | `text "Text"`, above the drawing                                                      |
| **Legend**                   | `legend`, to the right of the drawing                                                 |

A view the text does not write yet, such as the `default` view of a model with no `view` block, is
written out at the same time, with the new line in it.

## Editing one

Select a note, a text, a box, a legend or an arrow on the canvas and open the
[Properties panel](panels.md#the-properties-panel). It shows the annotation's own fields, under
**In this view only**:

| Field                                           | On                       | What it writes                                            |
| ----------------------------------------------- | ------------------------ | --------------------------------------------------------- |
| **Text**                                        | A note, a text and a box | The text after its word                                   |
| **Name**                                        | All five                 | `note memo "Retries twice"`: what an arrow to it calls it |
| **Place**                                       | A note, a text, a legend | `below`, `above`, `left of`, `right of`, `at`, or nothing |
| **Attached to** (**Beside** a text or a legend) | One placed on a side     | The element it is placed by                               |
| **Goes around**                                 | A box                    | `around lint unit`                                        |
| **Appearance**                                  | All five                 | [Its look](#the-look-of-one)                              |

Each change is one change of its line in the text, which Undo takes back.

A box's label left empty goes away (`box around lint unit e2e`), as a box needs none. A note or a
text keeps its text when the field is left empty.

**Name** outlines a name that it does not take, and says why:

- another annotation of the view has it;
- an element has it;
- it is a word that says where a box or a legend goes, such as `around` or `below`, or how large a
  legend is (`size`).

A new name goes into the arrows that end at the annotation too. An annotation cannot lose its
name while there are any.

### Where it goes

| **Place**                       | Where the annotation is                                                                |
| ------------------------------- | -------------------------------------------------------------------------------------- |
| Where it fits                   | A text above the drawing, a note or a legend to the right of it                        |
| Below, Above, Left of, Right of | On that side of the element in the field below, going with it; a note has a line to it |
| At a place of its own           | Where it is drawn now, until you [drag it](#moving-resizing-and-removing-one)          |

A side starts with the element that is nearest to the annotation, and the field under it picks any
other the view draws. An annotation keeps [its size](#resizing-one) wherever it goes.

**Goes around** lists the elements of a box. Type a name, or pick one, to add an element, and use
the × of one to take it out.

When the last goes, the box stays where it is, as one written `at 587, 136 size 240, 160`. Adding
an element puts it around that element again.

### The look of one

| Field                                           | On                         |
| ----------------------------------------------- | -------------------------- |
| **Line** colour, **Line width**, **Line style** | All five                   |
| **Opacity**                                     | All five                   |
| **Fill**, **Text colour**, **Size**, **Style**  | All but an arrow           |
| **Rounded**                                     | A text, a box and a legend |
| **Align**, **Vertical**                         | A note and a text          |
| **Start**, **End**: the head at each end        | An arrow                   |

Each kind has the fields that change how it is drawn. **Style** is bold, italic and underline: a
box's label is always bold, and a legend's text takes only italic.

A box and an arrow are dashed, and a box's corners rounded, unless you say otherwise: **Solid**
writes `dashed false`. A text has no frame until it has a **Fill** or a **Line** colour, and the
width, the style and the corners are the frame's.

A field that is not set shows **Default**, with the value drawn. The button beside a set one
(**↶**) puts it back, and **Clear style** puts back all of them. What you set is written in the
line's `{ … }` block in the text, in that view only:

```
note "Retries twice" right of lint { fill "#ffe0e0" bold true }
box "Checks" around lint unit { dashed false strokeWidth 2 }
```

A note repeated in several views is a line in each of them, and editing one leaves the others as
they are.

## Moving, resizing and removing one

| To                                   | Do this                                  | The text                                               |
| ------------------------------------ | ---------------------------------------- | ------------------------------------------------------ |
| Move a note, a text or a legend      | Drag it                                  | Its line gets `at` and the place: `legend at 500, 72`  |
| Move a box written `at` a place      | Drag it                                  | Its `at` changes                                       |
| Attach a note, a text or a legend    | Drag it onto an element                  | Its line gets the side: `legend right of e2e`          |
| Move a box written `around` elements | Move the elements, and it goes with them | Stays as it is                                         |
| Resize one                           | Drag one of its corners                  | Its line gets a size: `legend at 500, 72 size 240, 90` |
| Remove one                           | Select it and press Delete               | Loses its line, and the arrows that end at it          |

A note that you drag into empty space is no longer attached to its element: `right of lint` becomes
`at` and the place, and the dashed line goes. What you drag lines up with [the grid](grid.md) and
[the alignment guides](alignment-guides.md), as a box does.

### Attaching one to an element

Drag a note, a text or a legend until the pointer is over an element. The element is outlined, one
of its sides is marked, and a label says where the note will go: **right of Lint**. Let go, and the
note is placed on that side and goes with the element from then on.

| The pointer is                                         | Letting go                                         |
| ------------------------------------------------------ | -------------------------------------------------- |
| Over an element                                        | Attaches it to the side that the pointer is toward |
| On the border of an element with others drawn inside   | Attaches it to that side of the outer element      |
| Over a port                                            | Attaches it to the port, outside its element       |
| Further inside such an element, or over empty space    | Puts it down there                                 |
| Anywhere, with **⌘** held (**Ctrl** on Linux, Windows) | Puts it down there, on top of an element too       |

To move a note to another side of its element, drop it on that element again, toward the other
side. Something else drawn at that side makes the note go further out.

### Resizing one

A selected note, text or legend, or a box at a place of its own, has a handle on each corner. Drag
one, as [a box's](resize-and-rotate.md#resizing) is dragged: **Shift** keeps the proportions. While
the grid shows, the corner lands on it, or beside an element the size is whole steps of it.

| The annotation                         | What letting go writes                                                             |
| -------------------------------------- | ---------------------------------------------------------------------------------- |
| Is at a place of its own               | `note "Retries twice" at 40, 60 size 200, 80`. The opposite corner stays           |
| Is on a side of an element             | `note "Retries twice" right of lint size 200, 80`. It is placed on that side again |
| Is where it fits                       | `text "Checks" size 300, 40`. It is placed there again                             |
| Is a box written `around` its elements | Nothing: it has no handles, as it is as large as its elements need                 |

The text of a note wraps at the note's width. To make a note, a text or a legend as large as its
content again, double-click a corner or choose **Size to fit** in the **Diagram** menu (⌥⌘= on the
Mac, Ctrl+Alt+= elsewhere). That takes the size out of its line.

## Drawing an arrow

A selected note, text, box or legend has a round handle on its right. Drag the handle onto an
element, or onto another annotation, to draw an arrow there. The app gives the annotation a name,
if it has none, and writes the arrow in the view:

```
note note1 "Retries twice" right of lint
note1 -> e2e
```

Dragging an element's own handle onto an annotation draws the arrow the other way (`e2e -> note1`).

| To                   | Do this                                                        |
| -------------------- | -------------------------------------------------------------- |
| Select an arrow      | Click near its line                                            |
| Move one of its ends | Drag the handle on that end onto another element or annotation |
| Change its look      | Set its [Appearance](#the-look-of-one) in the Properties panel |
| Remove it            | Press Delete                                                   |

## A remark in every view

A remark that belongs to the model, shown in every view that includes it, is an element and not a
note: a notation's comment such as `uml:comment` or `bpmn:annotation`.
