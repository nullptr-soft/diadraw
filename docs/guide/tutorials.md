# The app's tutorials

**Help ▸ Tutorials** lists the tutorials. Each one teaches one thing in a few small edits, in
about two minutes, in a practice diagram of its own. A bar along the bottom of the window gives
one task at a time and says when it is done.

| Tutorial                  | What it teaches                                                                    |
| ------------------------- | ---------------------------------------------------------------------------------- |
| **Take the tour**         | Text and canvas edit one model. Start here                                         |
| **One model, many views** | Adding a view, choosing what it shows, removing a box from one view only           |
| **Steer the layout**      | Turning the flow, placing a box by its neighbours, choosing the order in a layer   |
| **Lines that say more**   | Labelling a line, changing its arrow and its look, moving its end                  |
| **Make it yours**         | Colouring a kind, styling by a tag, picking a theme                                |
| **Tell a story**          | Opening a sequence diagram, adding a message, putting steps in order, framing them |

The tutorials are part of the app, so they need no connection to the internet. VS Code does not have
them. A tick in the menu marks the ones you have taken to the end.

## Doing a step

A tutorial opens its practice diagram in place of the diagram you have open, and asks first if that
one has unsaved changes.

A ring marks what a step is about, such as a word in the text, a box on the canvas or a field of the
properties panel.

A step is done when the diagram shows its result, so typing it and drawing it both count. The bar
then says what happened and quotes the text that was written. Each tutorial below lists what else
its steps accept.

## The tour

**Help ▸ Tutorials ▸ Take the tour** teaches DiaDraw in four small edits. Its practice diagram is
a customer, a shop and a payments system.

| Step        | What you do                            | What it shows                                   |
| ----------- | -------------------------------------- | ----------------------------------------------- |
| Write it    | Change a name in the text              | The text is the diagram                         |
| Draw it     | Drag a line from one box to another    | The canvas writes the text for you              |
| Steer it    | Drag a box to where you want it        | The layout takes your hint, as a line in a view |
| Look inside | Choose another view in the view picker | One model can have many views                   |

The last step of the tour ends with three ways on: **Keep drawing** in the practice diagram, open
one of [the examples](examples.md), or import a diagram from another tool. A link under them
starts the next tutorial.

### The offer on a first visit

The first time you open DiaDraw, the same bar offers the tour. Nothing starts by itself.

| You arrive                                                 | The bar shows                                                     |
| ---------------------------------------------------------- | ----------------------------------------------------------------- |
| At the Welcome diagram                                     | A sentence, **Start the tour**, **Not now** and a close button    |
| By a share link, or by opening a file with the desktop app | One line under your diagram, **Take the tour** and a close button |

**Not now** and the close button both close the offer, and it does not come back. It comes once
in any case: on your next visit it is gone, and **Help ▸ Tutorials ▸ Take the tour** is there at
any time.

If you arrived by a share link, **Take the tour** asks before the practice diagram takes the
place of that diagram. The link opens it again.

## One model, many views

This tutorial is about [what a view shows](what-a-view-shows.md). Its practice diagram is a shop
made of three parts, with one view that draws the shop as a single box.

| Step                       | What you do                                                   | What it shows                                  |
| -------------------------- | ------------------------------------------------------------- | ---------------------------------------------- |
| Add a view                 | Type a view of the shop and choose it in the view picker      | A second picture of the same model             |
| Choose what it shows       | Change the view's `include **` to `include *`                 | `include` says what a view draws               |
| Remove a box from one view | Right-click **Payments** and choose **Remove from this view** | A box can leave one view and stay in the model |

### What else counts in One model, many views

| Step                       | Also done by                                                                  |
| -------------------------- | ----------------------------------------------------------------------------- |
| Add a view                 | **Diagram ▸ Open inside**                                                     |
| Choose what it shows       | The **View** section of the properties panel, which writes the `include` line |
| Remove a box from one view | Deleting `payments` from that line                                            |

## Steer the layout

This tutorial is about [layouts](layouts.md) and about
[placing a box by its neighbours](moving.md#placing-by-the-neighbours). Its practice diagram is a
shop drawn flat: six boxes in one view, which DiaDraw lays out.

| Step                          | What you do                                                             | What it shows                                                  |
| ----------------------------- | ----------------------------------------------------------------------- | -------------------------------------------------------------- |
| Turn the flow                 | Add the line `layout direction right` to the view                       | The view says which way it flows, and DiaDraw places every box |
| Place a box by its neighbours | Hold Option (Alt on Windows and Linux), drag **Payments** under **API** | A line that names boxes holds as the diagram grows or turns    |
| Choose the order              | Hold the same key and drag **Cache** past **Orders**                    | `order` says how the boxes of one layer follow each other      |

### What else counts in Steer the layout

| Step                          | Also done by                                                                                         | Not by                                                            |
| ----------------------------- | ---------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------- |
| Turn the flow                 | **Direction**, in the **View** section of the properties panel. Any direction but `down`             | A layout without a direction                                      |
| Place a box by its neighbours | Typing `align api payments`, or any `align`, `order`, or `pin` beside a box or at an end of the flow | A drag without the key: it writes `pin … at`, which names a point |
| Choose the order              | Typing `order cache db`. It is done at once if the second step wrote an `order`                      |                                                                   |

**Show me** makes each drag as the task describes it. Where that drop would write another line
than the step is about, as in a `layout fixed` view, it writes nothing and the status line says
so.

## Lines that say more

This tutorial is about [relationships](relationships.md): the lines between the boxes. Its
practice diagram is a shop that is moving from an old API to a new one, with a label on every
line.

| Step                      | What you do                                                                 | What it shows                                               |
| ------------------------- | --------------------------------------------------------------------------- | ----------------------------------------------------------- |
| Say what it does          | Double-click the label `uses` and type a better one                         | The label is part of the line in the text                   |
| Change its arrow          | Change the `->` of `api -> mailer` to `->>` in the text                     | The arrow says how a line is meant                          |
| Give it a look of its own | Select the line **writes**, choose **Style**, pick **Dotted**               | A named line and a `style` block of that name hold its look |
| Move its end              | Select the line **calls** and drag the circle at its arrowhead onto **API** | Only the end changes in the text                            |

### What else counts in Lines that say more

| Step                      | Also done by                                                                                                      | Not by                                |
| ------------------------- | ----------------------------------------------------------------------------------------------------------------- | ------------------------------------- |
| Say what it does          | Typing in the text, **Edit label** in the bar by a selected line, or **Label** in the properties panel            | Deleting the label                    |
| Change its arrow          | Any other arrow, such as `<->`, or **Arrow** in the properties panel                                              | **Reverse**, which makes another line |
| Give it a look of its own | Any [change to a line's look](line-styles.md): a colour, a width, an end, or a `style` block for a line you named |                                       |
| Move its end              | [Either end](reconnecting-lines.md), on any element, or typing another name into the line                         |                                       |

The tasks ask you to click a line's label because a label is easier to hit than the line itself.

Styling a line that has no name is two changes: DiaDraw first names the line, then writes the
`style` block. Undo takes them back one at a time.

## Make it yours

This tutorial is about [styles and themes](styles-and-themes.md): how a diagram looks. Its
practice diagram is a shop with two databases and two systems outside it, the Bank and the Mail.
Its text begins with a `style` block for the tag `external`, which only the Bank has.

| Step           | What you do                                                               | What it shows                                                  |
| -------------- | ------------------------------------------------------------------------- | -------------------------------------------------------------- |
| Colour a kind  | Add the line `style database { fill teal }` under the first block         | One block styles every element of a kind                       |
| Style by a tag | Add `tag "external"` after `"Mail"` in the text                           | A tag gives the elements you choose the look that goes with it |
| Pick a theme   | With nothing selected, pick a theme in **Theme**, in the properties panel | A theme sets everything you did not style yourself             |

### What else counts in Make it yours

| Step           | Also done by                                                                                                                                                                                                                               |
| -------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Colour a kind  | A block for any kind that the diagram has, with any key. **Add style block**, under **Styles** in the properties panel, writes one while nothing is selected                                                                               |
| Style by a tag | Any tag that a `style` block names, on any element, or one of the nine [predefined styles](styles-and-themes.md#predefined-styles), such as `tag "blue"`. **Tags** and the swatches, under **Advanced** in the properties panel, write one |
| Pick a theme   | Any theme that changes the drawing, typed as `theme sunset` on the first line, or **This view's theme** for the view you are looking at                                                                                                    |

A change that you can't see on the canvas does not count. If a step goes on waiting, it may be one
of these:

| Step           | Does not count                                                                           |
| -------------- | ---------------------------------------------------------------------------------------- |
| Colour a kind  | A block for a tag or for a single element                                                |
| Colour a kind  | A block with a warning in it, such as a colour half typed or a key DiaDraw does not know |
| Style by a tag | A tag that nothing styles                                                                |
| Style by a tag | A tag that the view picks elements by, as in `exclude tag "old"`                         |
| Style by a tag | Any tag, while the view has a `notation`                                                 |
| Pick a theme   | A name that no theme has. Typed into **Theme**, it makes a new, empty theme              |
| Pick a theme   | Going back to the default theme by deleting the line                                     |

**Theme** is under **General** in the properties panel. In a short window you may have to scroll
the panel to see it.

## Tell a story

This tutorial is about [sequence diagrams](scenario-steps.md): what happens between the boxes, and
in what order. Its practice diagram is a shop's checkout with one scenario and two views, the
boxes and lines, and the scenario as a sequence diagram. The scenario lacks a message and has
two in the wrong order.

| Step                  | What you do                                                                   | What it shows                                             |
| --------------------- | ----------------------------------------------------------------------------- | --------------------------------------------------------- |
| Open the story        | Choose **checkout** in the view picker                                        | A view can draw a scenario of the model, step by step     |
| Add a message         | Drag from the dashed line under **Web app** to the one under **Customer**     | A message is one more step in the text                    |
| Put it in order       | Drag the message **confirm order** to below **charge card**                   | The steps happen in the order they are written            |
| Frame what may happen | Type `opt "cancelled" { customer -> web "cancel order" }` under the last step | An `opt` frame holds the steps that happen only sometimes |

### What else counts in Tell a story

| Step                  | Also done by                                                                                                    | Not by                                      |
| --------------------- | --------------------------------------------------------------------------------------------------------------- | ------------------------------------------- |
| Add a message         | Any new message between those who take part: drawn, typed, or added in the **Steps** panel                      | A new label or a new end for an old message |
| Put it in order       | Any two messages that change places: dragged, moved in the text, or with **↑** and **↓** in the **Steps** panel |                                             |
| Frame what may happen | Any frame with a step in it, such as `loop` or `alt`. **Add…** in the **Steps** panel adds an empty one         | An empty frame                              |

A frame may span several lines, with a step on each. That is the better form in a scenario with
comments. While a frame stands on one line, an edit on the diagram or in the panel writes the steps
anew, without the comments among them.

Drag from the dashed line and not from the box at its top: a box drags sideways, which changes the
order of those who take part.

A step that needs a message or a scenario you deleted offers **Put it back**. For a message,
DiaDraw writes the scenario's steps anew, without the comments among them.

If you delete the scenario in the text and leave the view that draws it, the text has an error, and
the step waits until you undo or delete that view too.

## The tutorial bar

Every tutorial speaks through the same bar, and its buttons do the same in each.

### The bar's buttons

| Button           | What it does                                                                                                           |
| ---------------- | ---------------------------------------------------------------------------------------------------------------------- |
| **Show me**      | Does the step for you, exactly as your own edit would. It first asks you to fix a problem in the text, if there is one |
| **Skip step**    | Moves on without doing the step                                                                                        |
| **Next**         | Moves on once the step is done. Nothing moves on by itself                                                             |
| **Put it back**  | Appears when the diagram lacks something the step needs. It adds what is missing and keeps the rest of your diagram    |
| The close button | Closes the bar. The practice diagram stays open as a normal diagram                                                    |

Every tutorial but the tour ends with **Next tutorial**, when another follows in the list, a link to
the guide page that goes deeper, and **Keep drawing**.

**Put it back** also adds what a step you skipped would have made, when a later step needs it.

A tutorial asks before it replaces a diagram that has unsaved changes, or one that came by a
share link. The rest of the app works as usual while a tutorial runs, and undo covers what its
buttons change.

### Leaving and coming back

If you close the bar, choosing the same tutorial in **Help ▸ Tutorials** brings it back at the
step you left, as long as the practice diagram is still open. The web app, and the first window
of the desktop app, also bring the bar back at the same step after a reload or a restart.

Once you save the practice diagram as a file, it is a diagram of your own. The tutorial goes on
until you close it, and a reload or a restart no longer brings it back.
