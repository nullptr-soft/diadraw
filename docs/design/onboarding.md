# Design: onboarding by doing

Status: **agreed** (29 December 2026), and built in phases. The tour (phase 1a) and the
first-visit offer (phase 1b) are in the web app and the desktop app. Phase 2 has begun: **Help ▸
Tutorials** lists the tutorials, and numbers 2 to 6 are built: One model, many views, Steer the
layout, Lines that say more, Make it yours and Tell a story. The Tutorials section of the website
and the tips (phase 3) are not built yet. This page answers open question 5 of
[the Help design](help.md), the first run.

## The design in short

A newcomer learns DiaDraw by making four small edits in a practice diagram, in about two minutes,
and only when they ask for it.

- **An offer, never a tour that starts by itself.** On a first visit, a bar along the bottom of
  the window offers the tour. One click starts it and one click dismisses it for good.
- **Four steps, each a real edit.** Write it, Draw it, Steer it, Look inside. A step ends when the
  diagram shows the result, whichever way the person got there.
- **A finish that leads to their own work.** Keep drawing, open an example, or import a diagram
  they already have. A link starts the next tutorial.
- **A way back.** **Help ▸ Tutorials ▸ Take the tour** starts it at any time.

The tour is the first of a set of tutorials on one engine, each teaching one feature. None of it
needs a change to the C++ core or to the language.

![Step two of the tour: the bar under both panes, a ring on the shop's handle and one on Payments](onboarding-step.png)

## Why

Before the tour, a first visit opened a finished diagram with two comment lines of advice, and
nothing else pointed the way. The ideas that set DiaDraw apart were all in the app, but a
newcomer had to find each one alone.

| What a newcomer needs to learn     | What the app showed                                              |
| ---------------------------------- | ---------------------------------------------------------------- |
| The text is the diagram            | Two comment lines at the top of the Welcome diagram              |
| A canvas edit writes text          | The written lines flash for a moment, with no words about why    |
| Boxes connect by dragging a handle | The handle appears only after a box is selected                  |
| A drag is kept as a layout hint    | The `pin` line appears in the text, with no words about why      |
| One model has many views           | The Welcome diagram has one view, so the picker had nothing else |

The website's six-step tutorial is good, but it lives on a page beside the app. The reader
switches between the two, and the app cannot tell whether a step worked.

What is known about tours points one way: tours that people start themselves, that are short, and
that happen in the real product get finished, and tours that start by themselves and run long do
not. Vendors of tour software report that a tour the person starts is finished about three times
as often as one that starts alone, and that completion falls with every added step. Nielsen
Norman Group found that people who read an upfront tutorial rated the same tasks harder than
people who skipped it. The numbers come from search results and measure passive tooltip tours, so
they give a direction and not a target.

Comparable tools teach the same lesson. Excalidraw puts hints on the real controls and removes
them at the first action. Figma places real files to change in a new workspace. VS Code
walkthroughs and the JetBrains IDE Features Trainer tick a step off when the person performs it.

## Principles

| Principle                         | What it means here                                             | Why                                                                      |
| --------------------------------- | -------------------------------------------------------------- | ------------------------------------------------------------------------ |
| The person starts it              | The app offers the tour once and never starts it by itself     | Tours people start are finished far more often                           |
| Short                             | Four steps, one idea each, about two minutes                   | Completion falls with every added step                                   |
| Learn by doing                    | Each step is a real edit of a real document in the real app    | People skip what they must read first, and forget it before they need it |
| Check the result, not the gesture | A step is done when the model shows the fact, typed or dragged | DiaDraw has two editors on purpose, and every step stays open to keys    |
| Never in the way                  | No dimmed screen, no dialog, no stolen focus                   | A person who wants to draw now must lose nothing by ignoring the tour    |
| Never touch their work            | The tour runs in its own practice diagram                      | A newcomer may arrive with a diagram that someone sent them              |
| The same in both apps             | Nothing points at the menu bar                                 | The desktop app has native menus and hides the page's menu bar           |
| Private and offline               | No account, no tracking, no network                            | Diagrams stay on the person's computer                                   |

## The bar

All of onboarding speaks through one bar along the bottom of the window, under both panes. The
app lays itself out above the bar, so the bar never covers the diagram or a box being dragged.
Below about 760 pixels the bar's parts stack.

| State          | When it shows                             | What it holds                                                          |
| -------------- | ----------------------------------------- | ---------------------------------------------------------------------- |
| Offer          | A first visit with nothing to restore     | One sentence, **Start the tour**, **Not now**, close                   |
| One-line offer | A first visit that arrived with a diagram | One line, **Take the tour**, close                                     |
| Step, waiting  | During a tutorial                         | Step number, title, the task, **Show me**, **Skip step**, close        |
| Step, done     | Once the diagram shows the step's result  | A tick, what happened, the text that was written, **Next**             |
| Step, missing  | When the diagram lost what the step needs | What is missing, **Put it back**, **Skip step**                        |
| Finish         | After the last step                       | A summary, three ways on, links to the tutorial, the keys and feedback |

Two marks support the bar. A ring shows the one thing a step is about: a word in the text, a box
or its handle on the canvas, the view picker. The lines a step wrote stay tinted in the text
until the person presses **Next**. The ring pulses gently on the canvas, and not at all when the
system asks for reduced motion.

![Step three, done: the bar quotes the line the drag wrote, and that line is tinted in the text](onboarding-done.png)

## The offer

A first visit opens the Welcome diagram as before, with the offer under it. The bar is the only
new thing on the screen, and nothing starts by itself.

![A first visit: the Welcome diagram, and under it the bar that offers the tour](onboarding-offer.png)

| What the newcomer has open          | What the bar says                                                                                                            |
| ----------------------------------- | ---------------------------------------------------------------------------------------------------------------------------- |
| The Welcome diagram                 | New to DiaDraw? Learn it by doing: four steps, about two minutes, in a small practice diagram.                               |
| A diagram that came by a share link | New to DiaDraw? This is your own copy, safe to change. The tour teaches the app in about two minutes, in a practice diagram. |
| A diagram of their own              | New to DiaDraw? The tour teaches it in about two minutes, in a practice diagram of its own.                                  |

Someone who arrives with a diagram came to see it. So the offer is one line there, and leaves
that diagram the room. A diagram of their own is a file the desktop app was opened with, or any
document they open while the offer waits: the last line holds beside every diagram.

| Situation                                                                  | What the app does                                                                                                        |
| -------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| A first visit                                                              | Shows the offer                                                                                                          |
| Any later visit                                                            | No offer. **Help ▸ Tutorials ▸ Take the tour** is always there                                                           |
| **Start the tour**, or **Take the tour** on the one line                   | Opens the practice diagram at step one, as the Help entry does                                                           |
| The open diagram has unsaved changes                                       | Asks before replacing it. The offer stays when the person keeps their diagram                                            |
| **Not now**, or the close button                                           | The bar goes, and the offer does not come back                                                                           |
| The person does something else                                             | The offer waits for the rest of the visit. It is gone on the next one                                                    |
| The person opens another document                                          | The offer goes on as the one line for a diagram of their own. What it said of the first diagram is not true of this one  |
| The open diagram came by a share link, with no changes and not saved since | Asks before replacing it, and says that the link opens it again: no undo reaches it afterwards                           |
| A second window of the desktop app                                         | No offer. Only the first window of a first start shows it                                                                |
| The browser cannot remember that it made the offer                         | No offer, since it would come back on every visit                                                                        |
| The end-to-end tests and the guide's pictures                              | No offer: the end-to-end build never makes it, and the runner and the picture script open the app as a returning visitor |

A visit is a first visit when the browser holds no working copy from an earlier one and no record
of the offer. The app writes the record as it shows the offer, so the offer shows once whether or
not it is answered. Someone who used DiaDraw before the offer existed has a working copy, and
never sees it.

## The tour's four steps

The steps follow the README's own summary of DiaDraw: write diagrams as text, draw them on a
canvas, steer the layout, one model with many views.

| Step           | The task                                                 | Done when                                        | What the bar says next                                        |
| -------------- | -------------------------------------------------------- | ------------------------------------------------ | ------------------------------------------------------------- |
| 1. Write it    | Change "Shop" in the text to the name of a shop you know | An element's label is not what it was            | The box changed as you typed. The text is the diagram         |
| 2. Draw it     | Click the shop, drag its round handle onto Payments      | The shop and Payments are joined, and were not   | DiaDraw wrote `shop -> payments` for you                      |
| 3. Steer it    | Drag Payments to where you want it                       | The view shown has a layout hint it did not have | It stays there, by one line in this view: `pin payments at …` |
| 4. Look inside | Open the view picker and choose **inside**               | The view `inside` shows                          | Same model, another picture: what the shop is made of         |

- **Show me** does the step for real, through the same calls a gesture makes, so the text changes
  exactly as it would by hand.
- **Skip step** moves on without doing it.
- **Next** appears when the step is done. The person sets the pace; nothing advances by itself.
- The close button hides the bar. Choosing the tutorial in **Help ▸ Tutorials** brings it back.

A step can be done the other way round: `shop -> payments` typed instead of dragged, a `pin` line
typed, a box renamed on the canvas. The bar then says what the person did and names the other
way. The payoff of step three quotes the line the person wrote, and its note says what a drag
with Alt (Option on a Mac) would have written.

When Show me did the step, the bar says what DiaDraw did. When the result was already there as
the step started, after a reload or made during an earlier step, the bar says what the diagram
has and not who made it.

### The practice diagram

The tour runs in a small document of its own, called First diagram: a customer, a shop with two
parts inside, and a payments system that nothing is connected to yet. It has two views, `overview`
and `inside`, so step four has somewhere to go. It is the online shop the website's tutorial
builds, so the tutorial reads as the next chapter.

### The finish

The finish says: "That is DiaDraw. Text and canvas edit one model, the layout takes hints, and
each view is one picture of it. Undo covers both sides."

| Choice           | What it does                                                             |
| ---------------- | ------------------------------------------------------------------------ |
| **Keep drawing** | Closes the bar and leaves the practice diagram open as a normal document |
| **Examples**     | Closes the bar and opens the examples                                    |
| **Import**       | Closes the bar and opens the import dialog                               |

Under them are three quiet links: the tutorial on the website, **Mouse and keyboard**, and "Was
this useful? Tell us", which opens the feedback form. Examples and Import replace the practice
diagram as they replace any diagram: they ask first when it has unsaved changes.

## Rules and edge cases

| Situation                                                   | What the app does                                                                                                                          |
| ----------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------ |
| The tour starts while the open diagram has unsaved changes  | Asks before replacing it, exactly as opening an example does                                                                               |
| The tour starts while the open diagram came by a share link | Asks before replacing it, when it has no changes to ask about and was not saved since: only the link opens it again                        |
| The step's result already exists                            | Shows the step as done, with **Next**                                                                                                      |
| The person does something else first                        | Nothing. The step waits, and every other edit works as usual                                                                               |
| The person is typing                                        | A typed step counts once the text has rested for a moment, not at the first letter                                                         |
| The text has an error                                       | The step waits, nothing counts as missing, and Show me asks to fix the text first. The app's own problem list says what is wrong           |
| The thing a step needs is gone, such as a deleted Payments  | The bar says so and offers **Put it back**. It adds what is missing as one change that undo can reverse, and keeps the rest of the diagram |
| Undo after a step is done                                   | The step stays done. The tour never moves backwards                                                                                        |
| The person closes the bar                                   | The practice diagram stays open as a normal document                                                                                       |
| The tutorial chosen in Help with its practice diagram open  | The bar comes back at the step they left. Otherwise the tutorial starts again                                                              |
| The person opens another document                           | The tour ends quietly                                                                                                                      |
| The page reloads, or the desktop app starts again           | The working copy restores the diagram and the bar returns at the same step, unless the practice diagram was saved as a file                |
| Presentation mode                                           | The bar and the rings hide, and come back afterwards                                                                                       |
| The Source or the Canvas layout                             | Starting the tour switches to Split, since its steps use the text and the canvas                                                           |

The bar announces a finished step politely to a screen reader and never takes the focus from
somewhere else. When a button that had the focus leaves the bar, the focus goes to the button
that replaced it. When the bar itself closes with the focus in it, the focus goes to the canvas.
Every step can be finished from the keyboard, because the check looks at the model and not at
the mouse.

Only the first window of the desktop app keeps a working copy. So only it remembers the step, and
only it brings a tutorial back after a restart.

A practice diagram saved as a file is the person's own diagram. The tour goes on in it until it
is closed, and a reload no longer brings the bar back.

## How it is built

The tour is TypeScript in the web app, and the desktop app has it because it runs the same web
app.

| Part               | Where (under `src/apps/web/src` unless a path says otherwise)                             | What it does                                                                                                                                                                                                     |
| ------------------ | ----------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| The engine         | `tutorials.ts`                                                                            | What a tutorial is, the checks, what Show me and Put it back do, the state of a run, and what the bar says. No DOM, no app                                                                                       |
| The tutorials      | `tour`, `views`, `layout`, `lines` and `look`, each `.ts` and `.draw`; `tutorial-list.ts` | Each tutorial's steps as data and its practice diagram, and the list of tutorials in the order Help shows them                                                                                                   |
| The driver         | `tutorial-driver.ts`                                                                      | Runs a tutorial in the app through a small host interface: when to read the document, the buttons, the place to keep                                                                                             |
| The bar            | `tutorial-bar.ts`, `<dd-tutorial>`                                                        | Draws the bar's states. It knows nothing about diagrams                                                                                                                                                          |
| The marks          | `source-marks.ts`, `canvas.ts`, `styles.css`                                              | A ring on a range of the text, on a canvas box or handle, on a line's label or its end, and on a control; a tint on the lines a step wrote                                                                       |
| The record         | `tutorial-record.ts`, local storage key `diadraw.onboarding`                              | Who is a newcomer, that the tour was offered, the step the person is on, whether its bar shows, when a tutorial is picked up, and the tutorials taken to their end                                               |
| The list in Help   | `tutorials` in `src/host/data/commands.txt`, `menu-bar.ts`, `desktop-menu.ts`             | **Help ▸ Tutorials**, a submenu with one item for each tutorial, in the web menu and in the desktop app's native menu                                                                                            |
| The automation ids | `tools/automation/ids.json`                                                               | `tutorial` for the bar, `tutorial.` with `show`, `skip`, `next`, `restore`, `close`, `examples`, `import`, `next-tutorial`, `start` or `later`, and `action.tutorial-` with a tutorial's id for its item in Help |
| The app's part     | `app.ts`                                                                                  | The host: it gives the driver the document, does what Show me asks, shows the bar and the rings, keeps the finished tutorials for the menu, and offers the tour as a first visit starts                          |

### How a step knows it is done

A step keeps the document from its start: the model, and where the text declares each element,
relationship and layout hint. After every change the app draws, the driver compares that with
the document as it is. The comparison is a pure function of the two.

| Check                | The comparison                                                                                                                                                                                                                                                                       |
| -------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `label-changed`      | An element has a label that is not what it was. A deleted label does not count                                                                                                                                                                                                       |
| `relationship-added` | Two elements, or what they hold, are joined by a relationship and were not                                                                                                                                                                                                           |
| `hint-added`         | The view shown has a layout hint, as the text writes it, that it did not have. A step may name the kinds of hint that count                                                                                                                                                          |
| `direction-changed`  | The view shown flows another way than it did, in a layout that reads a direction                                                                                                                                                                                                     |
| `view-shown`         | The view shown is the one the step names                                                                                                                                                                                                                                             |
| `view-added`         | The view shown is one the document did not have, of the element the step names                                                                                                                                                                                                       |
| `selection-changed`  | A view's `include` or `exclude` list differs, whatever the order of its names                                                                                                                                                                                                        |
| `left-out`           | A view named an element in `include` and no longer does, or now names it in `exclude`, and no longer draws it. The model still has the element                                                                                                                                       |
| `line-changed`       | A line between the same two ends says otherwise than it did: in its label, in its arrow, or in its own look, whichever the step names                                                                                                                                                |
| `end-moved`          | A line is gone and a new one has one of its ends, on the same side. The other end left something that is still there, or went onto something that was there before. A line turned round is not one                                                                                   |
| `kind-styled`        | The document's `style` blocks of a kind that some element has say otherwise than they did, and the view shown is drawn otherwise by it. A block for a tag, or one that names a single element, is not one, and a look taken away does not count                                      |
| `tag-given`          | An element that was there has a tag it lacked, and one that gives it a look: the view shown would be drawn otherwise without the tag, by a `style` block for it or by the theme. A tag that the view shown picks elements by does not count, and none does in a view with a notation |
| `theme-changed`      | A `theme` statement names another theme for the view shown than one did, the view's own or else the document's, and the view is drawn otherwise by it. A view left with no statement does not count                                                                                  |
| `scenario-changed`   | A scenario tells its steps otherwise than it did: it has a message more, two of its messages happen the other way round, or it has a frame more that holds a step, whichever the step names                                                                                          |

A hint's kind is the core's reading of it: a view's hints in the model and their places in the
text are in the same order, so the engine never reads the language. A model with another number
of hints than the text writes was not read from this text alone, and a step that names kinds then
waits.

Whether a view still draws an element is the core's to say, and the engine asks it: `include *`
typed in place of the names takes the name off the list and still draws the box. The engine
reads the two lists only to tell who took the element out, and which line to quote on the bar.
Each of the two documents answers for its own moment. The app lays a view out when the engine
first asks, once: with its own session while it still has that document, and with a session
opened on that document's text once it has moved on.

A step names a view by its id, or as a view of an element (`view … of shop`), under whatever name
the person gave it. So a view typed as `parts of shop`, or written by **Diagram ▸ Open inside**,
serves the steps that follow as well as the one the task spells out.

A view under a name the earlier document lacks is set against the view of that element the
earlier document had and this one lacks, when there is exactly one of each: the same view
renamed, or the tutorial's own where the person named theirs. With more of either, which became
which cannot be told, and none is paired. So a second view typed beside the first is new, and
adding it changes no view. Show me and the ring follow the same pairing: Show me changes a view
the step began with and never one added since, and the ring marks that view's lines.

A line is known by its two ends, since a line without a name has no id that outlasts an edit: the
core numbers the lines between two elements in the order of the text. Of several lines between
the same ends, those alike in label and arrow are set against each other first, and the rest in
their order. So a line moved onto ends another line has does not read as that line's label
changed, while that other line is there. Moved onto the ends of a line that was deleted, it
reads as that line with another label: the two texts are the same either way. A line given a
name is still the line between its ends.

An end that moved left something the diagram still has, or went onto something the diagram had
before. An element given another id, which rewrites every line that names it, does neither, so
it is no end moved. An end moved off an element that was deleted in the same edit still counts.

A line's own look is what the core says the `style` block of its name gives it. A block for every
line, or for a kind, is no look of its own. The label and the look do not count for each other:
naming a line, which the app does before it first styles one, changes neither.

A kind's look is what the document's own `style` blocks of that kind say together, a later
block's keys over an earlier one's, as the canvas draws them. A block that an import brought is
written in another file and is not the step's.

Whether a block, a tag or a theme shows on the canvas is the core's to say, as it is for what a
view draws. The core keeps a key it does not know, such as `colr teal`, without a word, since a
draw.io style passes through that way, and it draws by keys that no list in the app has. A list
of keys in the engine would be a second model of the language, and a wrong one. So a snapshot
can say whether its view would be drawn otherwise after some operations, done to a copy of the
document, and each of the three checks asks it:

- A kind is styled when the view shown would be drawn otherwise with the blocks the kind had
  before in place of those it has.
- A tag gives a look when the view would be drawn otherwise without the tag. That covers a block
  for the tag, whatever else the block names, and the looks a theme has for tags: the nine
  predefined styles, and `external` in the default theme. A view can pick elements by a tag
  too, in what it draws (`exclude tag "old"`) and in where (`pin tag "edge" first`), and then it
  is drawn otherwise without the tag whether or not the tag has a look. A notation can do as
  much for any tag at all: `uml:interfacelists` lists an interface in the boxes of the
  components that use it, and draws it as a ball of its own once it has a tag. A drawing does
  not say whether a box was restyled, moved, hidden or drawn as another thing. So a tag that a
  statement of the view shown names does not count, and no tag does in a view with a notation,
  even where the tag has a look as well. The practice diagram's view has neither. Where a
  person writes one and then gives the tag, the step waits, and **Skip** goes on.
- A theme is picked when the view would be drawn otherwise with the theme a statement named
  before, or with the default one where none did. A name that no theme has is drawn as the
  default theme, with a warning in the text. Typed into the panel's **Theme**, such a name
  declares a theme with nothing in it, which is drawn as the theme it extends. Both leave the
  step waiting.

A drawing does not say that the person is done typing. The text pane closes a brace as it is
typed, so each letter of a colour leaves a block that reads: `style database { fill t }` is a
block with a warning, and the core draws the databases by it. The snapshot therefore says where
the text has warnings too, and a block does not count while the text has one inside its braces.

The bar quotes the head of a `style` block, such as `style database`, and the statement `theme
sunset`. The core's source map says where each `style` block and each `theme` statement is, the
blocks in the order of the model's rules. While the text has an error, the app's model is the
last one read and the map is of the text as it is, so the block at a rule's place may be
another. The engine therefore takes a block's place only where the text there says the rule's
selector.

A scenario's messages have no ids, so they are set against each other as lines are: first those
that are the same word for word, then those between the same two lifelines, then those that say
the same between others. Each of these is a message there was, given another label or another
end. What is left is new. Two messages are in another order when both are there word for word:
one said otherwise may be another message written in its place. The bar then quotes the first
message that comes after one it came before. That holds whether the person dragged it down or
dragged the other one up.

The text pane closes a brace as it is typed, so `opt "cancelled" { }` is a frame before anything
is in it. A frame counts once it holds a step. One with another label, another operator or other
steps than it had is still the frame it was, as long as there are no more frames than before.

The core's source map says where each step of a scenario is, in the order of the model's steps,
those in a frame too, and where the head of a frame is, such as `opt "cancelled"`, which the bar
quotes. While the text has an error, the model may have another number of steps than the map, and
the engine then gives none of them a place.

One path is left without a way through by hand: a view renamed and another added in the same
step are two new names for one that is gone, so the step counts neither. Show me then says it
cannot do the step, and **Skip step** moves on. Carrying the pairing from each reading of the
document to the next would close it.

This is why a step accepts typing and dragging alike, and why no step can be fooled by a click
that changed nothing. A change made on the canvas counts at once. A change typed in the text
counts when the text has rested for a little under a second, or at once when a button of the bar
is pressed. Show me works the demo out from the
document as it is and calls what a gesture calls, for example `session.connect('shop',
'payments')`.

Put it back goes through the core in the same way. From the practice diagram as it opened, with
what the tutorial's steps add to it, it works out one batch of operations:

- Add each missing element, with what held it and what it held.
- Add the lines between what is then there.
- Add each line a step needs and the diagram lacks, when both its elements are there: one
  deleted, or one turned round.
- Add each missing view, with the element it is a view of.
- Add a missing scenario, with the steps of those who are there, and its view with it.
- Add each message a step needs, and those of an element that comes back, after the message that
  came before it. The core writes the block of that scenario anew for this, so a comment in the
  block is lost. Undo brings it back.

A view comes back for the diagram as it is now. What it named and the person has since deleted is
left out of it, so their deletion stays. The view shown draws what came back. The core writes the
text, so everything else the person made of the diagram stays.

If the core refuses the batch, the practice diagram opens afresh instead, and the status line
says so. Undo brings the person's diagram back.

### Steps that build on each other

In One model, many views the first step makes a view and the second changes it. The practice
diagram opens without that view, so three things cannot be read from the diagram as it opened.
The tutorial declares what its steps add, as text that follows its practice diagram (`adds`).

| Who needs it                                   | What it takes from there                                                |
| ---------------------------------------------- | ----------------------------------------------------------------------- |
| Show me, for the step that adds the view       | The view to add. A view of that element the person has is shown instead |
| Put it back, for a person who skipped the step | The view the later step needs                                           |
| A later step entered with its result there     | What the result is set against, so the step shows as done               |

A step also counts as done when its result was made before the step and only shows during it: a
view typed before a reload and chosen after it. The bar then says what the text has, and not
that the person just made it.

Show me finds nothing to do when the diagram has what the step needs but not as the gesture needs
it, such as a view of another thing under the name it would use. The status line then says so and
names **Skip step**. Show me changes only what the step is about: where it rewrites a view's
`include` line, an `exclude` line of the person's own stays.

A drag with the Alt key places a box by its neighbours, and the core chooses the line by where the
box lands: an `order`, an `align` or a `pin`. So Show me works out where to drop the box, asks
the core what that drop would write, and drops only when the step counts that line. It never
changes the text and leaves the step waiting. The drop itself is the canvas's own, so an older
hint the drop contradicts goes in the same change
([a gesture leaves no hint unmet](../decisions/a-gesture-leaves-no-hint-unmet.md)).

Styling a line without a name is two changes in the app, and Show me makes the same two: the
line gets a name, then the `style` block of that name is written. Undo takes them back one at a
time, as it does after the properties panel.

Add in the Steps panel writes one step at a time, and a frame with a step in it takes two. Show me
writes both in a copy of the document and hands the text the result, so one undo takes back the
whole frame.

A text with an error has only part of a model. The step then waits: nothing is done and nothing
is missing. Show me does nothing in such a text, and the status line asks to fix it first.

A step entered while the text has an error starts from the last text that could be read. What
that text has counts as done before the step. What was done while the text had the error counts
for the step once the text can be read again.

### Tests

- Each check is tested without a browser, on small documents, with the real core.
- One test plays every tutorial from start to finish: each step's Show me must make that step's
  own check pass, and its words must have no gap left unfilled. A tutorial the app has outgrown
  then fails the build before it can confuse a newcomer.
- One test deletes each thing each step needs, one at a time, and puts it back: an element, a
  line, a view, a scenario, a message. Another deletes an element a needed view showed, then the
  view, and puts the view back without it.
- The driver is tested with a host made of a real session: typing that rests, drawing, Show me,
  Put it back, closing and coming back, and picking a tutorial up after a reload.
- The bar and the record have their own tests, and so have the list in Help and what the native
  menu calls a finished tutorial.
- A tutorial whose steps add to its practice diagram is played by hand and by Show me in the
  driver's tests: a view under a name of the person's own, a step skipped and put back, Show me
  with nothing it can do, and a reload between making a view and choosing it.
- The tutorial about lines is played in the driver's tests by hand, by Show me and the other way
  round, with a line deleted and put back, with its result there before the step, and across a
  reload. A line is styled there through the function the app calls for the properties panel and
  for Show me (`writeRelationship` in `style-fields.ts`), which has tests of its own.
- The rings are tested with the canvas: round a line's label, along a line without one, round
  the circle at an end only while the line is selected and not while that end is dragged,
  round a box or its handle, and round a lifeline or a step of a sequence diagram.
- The offer is tested in the engine, the driver, the bar and the record: who counts as a
  newcomer, what it says for each arrival and once another document opens, which question comes
  before a diagram is left, yes and no, and that it is made once and only where that can be
  remembered.
- The app's own part has no unit test: how a visit starts, when a diagram counts as held by its
  share link alone, and which of its own functions Show me calls. It was played in a headless browser against the built app: a first visit
  at the Welcome diagram, by a share link and through Open URL, with and without changes, after
  a save, after a reload, and as someone who has been here before.

There is no end-to-end scenario for the tour yet. The scenario language has no step for pressing
a control by its automation id, and adding one is a change to the C++ interpreter with its own
review. It is planned as a separate change.

## Tutorials

The tour is the first of a set of tutorials. Each teaches one feature of DiaDraw in a few steps,
in a practice diagram of its own, on the engine the tour runs on.

| Part               | Rule                                                                                 |
| ------------------ | ------------------------------------------------------------------------------------ |
| A subject          | One feature, named in the title                                                      |
| A practice diagram | Its own small document, made so the feature has something to act on                  |
| Steps              | Three to five, each with a task, a check on the result and a payoff sentence         |
| Length             | Two to three minutes                                                                 |
| Controls           | The tour's bar and its buttons                                                       |
| An end             | One sentence on what was learned, the guide page that goes deeper, the next tutorial |

People find them in **Help ▸ Tutorials** in both apps and at the finish of the tutorial before. A
Tutorials section of the website, with one page per tutorial and a **Start in DiaDraw** button,
is planned. The list in Help needs no connection, because the tutorials ship inside the app.

| In Help ▸ Tutorials | The web app             | The desktop app's native menu            |
| ------------------- | ----------------------- | ---------------------------------------- |
| A tutorial          | Its title               | Its title                                |
| What it teaches     | The item's tooltip      | Not shown: native menus have no tooltips |
| Taken to its end    | A tick before the title | A tick after the title, in its words     |

The native menu writes the tick in the item's words because a native item with a tick is a
switch: the system flips the tick when the item is chosen. A tutorial counts as taken to its end
when the person reaches its finish, also by skipping steps.

The finish of a tutorial leads on to the one that follows it in the list. The tour's finish
keeps its three ways to a diagram of one's own, and the next tutorial is a link under them. Any
other finish has **Next tutorial** as its first choice, and a link to the guide page that goes
deeper. Starting the next tutorial asks before it discards the practice diagram's changes, as
opening any other document does.

The website's Tutorial page is no longer in the Help menu of the two apps. VS Code has no
tutorials of its own, so its Documentation list keeps the link.

Each tutorial is one data file and one practice diagram. The list in the app, the desktop app's
Help menu and the page on the website are all made from that pair, so they cannot drift apart. A
step's check and its Show me are picked from a fixed vocabulary, so a new tutorial is a new file
and no new code; a tutorial that needs a new kind of check adds it, with its test.

| No. | Tutorial                 | What it teaches                                                                  |
| --- | ------------------------ | -------------------------------------------------------------------------------- |
| 1   | Take the tour            | Text and canvas edit one model                                                   |
| 2   | One model, many views    | Adding a view, choosing what it shows, removing a box from one view only         |
| 3   | Steer the layout         | Turning the flow, placing a box by its neighbours, choosing the order in a layer |
| 4   | Lines that say more      | Labelling a line, changing its arrow and its look, moving its end                |
| 5   | Make it yours            | Colouring a kind, styling by a tag, picking a theme                              |
| 6   | Tell a story             | A sequence diagram of the same model, its steps and frames                       |
| 7   | Notes on a view          | A note, a legend, an arrow from a note                                           |
| 8   | Bring a diagram with you | Importing from Mermaid, PlantUML or draw.io                                      |

Tutorials 1 to 6 cover what the website's Tutorial page covers in its six steps, and are built.

### One model, many views

The practice diagram is a shop made of three parts, a customer and a payments system, with one
view that draws the shop as a box.

| Step                          | The task on the bar                                                                      | Done when                                                          |
| ----------------------------- | ---------------------------------------------------------------------------------------- | ------------------------------------------------------------------ |
| 1. Add a view                 | Type `view inside of shop { include ** }` at the end of the text, then choose **inside** | The view shown is a view of the shop that the diagram did not have |
| 2. Choose what it shows       | Change that view's `include **` to `include *`                                           | A view of the shop picks otherwise than it did                     |
| 3. Remove a box from one view | Choose **overview**, right-click **Payments**, **Remove from this view**                 | `overview` no longer draws Payments, and the model still has it    |

- The customer's line goes to the shop and not to a part of it. A line into a part enters the
  shop's outline through its title when the view is laid out top down, which is how a view typed
  on one line is laid out.
- The first step is done when the new view shows, not when it is typed: the step is about seeing
  a second picture. Typing does not change the view shown, so the task names the view picker.
- The third step rings the view picker until `overview` shows, and Payments only there. Payments
  is drawn in the view of the shop too while that view draws the neighbours, and removing it
  there would not be the step.

### Steer the layout

The practice diagram is a shop drawn flat: a customer, a web app, an API, two databases and a
payments system in one view, which has no `layout` line and so flows down.

| Step                             | The task on the bar                                         | Done when                                                                                         |
| -------------------------------- | ----------------------------------------------------------- | ------------------------------------------------------------------------------------------------- |
| 1. Turn the flow                 | Add `layout direction right` to the view, under `include *` | The view shown flows another way than it did                                                      |
| 2. Place a box by its neighbours | Hold Alt and drag **Payments** to just under **API**        | The view shown has a new `align` or `order`, or a new `pin` beside a box or at an end of the flow |
| 3. Choose the order              | Hold Alt and drag **Cache** past **Orders**, in their layer | The view shown has a new `order`                                                                  |

- The diagram is flat because a box dragged off its container leaves it: in a nested diagram a
  drag that misses would change the model, which is not what this tutorial is about.
- The view opens without a `layout` line, and the first step adds one. A practice diagram that
  wrote `layout direction down` out would need one word changed, but the core writes no default:
  a view that Put it back adds, or one turned back to `down` in the properties panel, has no
  such line, and the task would then name a line that is not there.
- The first step rings the `include` line the new one goes under, a `layout` line once the view
  has one, and **Direction** in the properties panel, where the ring shows while the panel is
  open.
- Show me turns only a view whose layout reads a direction, and to a direction the core writes.
- The second step counts every hint that places a box among the others (`align`, `order`,
  `pin … below` and its like, `pin … first` and `last`), because where the box lands decides
  the line. Dropped under API in a view that flows right, it writes `align api payments`. A plain
  drag writes `pin … at`, which the tour teaches, and does not count here.
- The words of the third step say that a layer is a column while the view flows right, and its
  drag is "past Orders": both hold when the person chose another direction in the first step.
- An `order` written for the second step is there when the third begins, so the third shows as
  done, in the words for a result that was there already.

### Lines that say more

The practice diagram is a shop that is moving from an old API to a new one: a customer, a web
app, the two APIs, a database and a mailer, in one view that flows right. Every line has a label.

| Step                         | The task on the bar                                                            | Done when                                                |
| ---------------------------- | ------------------------------------------------------------------------------ | -------------------------------------------------------- |
| 1. Say what it does          | Double-click the label `uses` of the line from **API** to **Orders**, type one | A line between the same ends has another label           |
| 2. Change its arrow          | In the text, change the `->` of `api -> mailer` to `->>`                       | A line between the same ends has another arrow           |
| 3. Give it a look of its own | Click **writes**, choose **Style** in the bar by it, pick **Dotted**           | A line between the same ends has another look of its own |
| 4. Move its end              | Click **calls**, drag the circle at its arrowhead onto **API**                 | A line is gone and a new one has one of its ends         |

- Every line has a label, and the tasks point at labels. The canvas takes a click for a line only
  on its stroke, which is a little over a pixel wide, or on its label. A task that said "click the
  line" would fail for most people at the first try.
- For the same reason the first step changes a label that says little, `uses`, and does not add
  one to a bare line.
- The second step is done in the text. The canvas has no gesture for `->>`: **Arrow** in the
  properties panel switches between one way and both, which the note under the result names.
- The third step asks for **Style** in the bar by the selection, which opens the properties panel
  with **Line pattern** in focus. The fields of the **Connection style** section have no
  automation ids, so no ring marks them.
- Any change of the line's own look counts in the third step, and either end on any element in the
  fourth. The steps' words quote what was written, so they hold for these too.
- The ring is drawn round a line's label. While the line is selected and a step is about one of
  its ends, the ring is a circle round that end's handle, and it goes while that end is dragged.
- No line of the practice diagram has a name. Put it back adds a line under the id the practice
  diagram has for it, a named line keeps its name when an end is moved, and the core takes no
  second line of a name. A test holds every tutorial to this.
- The fourth step needs the line from the Web app to the Old API, and its result takes that line
  away. A step that is done is not asked for what it needs, so the bar shows the result.

### Make it yours

The practice diagram is a shop with two databases and two systems outside it, the Bank and the
Mail, in one view that flows right. Its text begins with a `style` block for the tag `external`,
which the Bank has and the Mail has not.

| Step              | The task on the bar                                                               | Done when                                                  |
| ----------------- | --------------------------------------------------------------------------------- | ---------------------------------------------------------- |
| 1. Colour a kind  | Under the first block, add `style database { fill teal }`                         | A kind that some element has got another look from a block |
| 2. Style by a tag | In the text, add `tag "external"` after `"Mail"`                                  | An element has a tag it lacked, one that gives it a look   |
| 3. Pick a theme   | Click an empty part of the canvas, open **Properties**, pick a theme in **Theme** | The view shown is drawn with another theme                 |

- The three steps go from narrow to wide: a kind, the elements you choose, the whole diagram.
  The third step's result says that the first two still hold under any theme.
- The practice diagram shows a block before the person writes one. The first task points at it,
  and the second explains the Bank's look by it, so the tag is given to a box whose new look the
  person can predict.
- The block sets `fontColor white` beside its grey fill. Without it the label would take the
  theme's text colour, which is dark in most light themes and hard to read on that grey.
- The first two steps are done in the text. The properties panel can do both, in **Styles**
  with nothing selected and in **Advanced** for a selected box, but each is several clicks into
  a section that starts closed, and no ring leads there yet.
- A swatch of the properties panel writes a tag that the theme styles, with no block in the
  text. The second step counts it, and the note under its result names the swatches.
- Each step is done by any kind, tag or theme that shows as much, and the words quote what was
  written. A block for a kind that no element has, a block with a key the core does not draw
  by, a tag that nothing styles, a theme that does not exist and a theme with nothing in it
  change nothing on the canvas, and the step goes on waiting. So it does for a tag that the
  view picks elements by, and for any tag in a view with a notation, whether or not the tag has
  a look.
- The words for a kind's block hold for any kind. A block for `system` leaves the Bank grey,
  because the look of its tag wins over the look of its kind, so the result says that a tag's
  look and the element's own win over a kind's.
- **Theme** is in the **General** section of the panel, below the **View** section. In a short
  window it is out of sight until the panel is scrolled, so the task names the section. The ring
  on the field shows once the panel does.
- Show me writes what a gesture writes: the block after the other blocks, the tag after the
  element's other tags, and the document's `theme`, or the view's own where the view has one.

### Tell a story

The practice diagram is a shop's checkout: a customer, a web app, an API, and the systems for
payments and mail. It has one scenario, Check out, and two views. It opens on the first, the
boxes and lines. The second draws the scenario as a sequence diagram with numbered messages.

| Step                     | The task on the bar                                                                             | Done when                                        |
| ------------------------ | ----------------------------------------------------------------------------------------------- | ------------------------------------------------ |
| 1. Open the story        | Open the view picker and choose **checkout**                                                    | The scenario's view is shown                     |
| 2. Add a message         | Below the last arrow, drag from the dashed line under **Web app** to the one under **Customer** | The scenario has a message more                  |
| 3. Put it in order       | Drag the message **confirm order** down, to below **charge card**                               | Two of its messages happen the other way round   |
| 4. Frame what may happen | Under the last step in the text, type `opt "cancelled" { customer -> web "cancel order" }`      | The scenario has a frame more, with a step in it |

- The scenario is there from the start and the person repairs it. Making one from nothing takes a
  dialog, which no ring leads into yet, so the finish names **New sequence diagram…** instead.
- The scenario has two faults that a reader can see: nobody tells the customer that it worked, and
  the order is confirmed before the card is charged. The numbers on the messages make the second
  one plain.
- The rings of the second step go round the two dashed lines, not the boxes above them. A press on
  a box drags it sideways, and only a press on its line starts a message. While a message is
  being dragged the rings are gone.
- The message a drag writes says `"message"`. The note under the result says where to change that
  and how to write a reply, and holds for a message that was typed.
- The frame is typed, since the braces are what the step teaches. **Add** in the Steps panel
  makes one too: the step then waits until the frame has a step in it. A frame opened in the text
  may get its step on the diagram, and the other way round, so the result does not say who wrote
  the frame, except after Show me.
- The second and the third step are done on the scenario's view. While another view is shown, the
  ring is on the view picker, as in Steer the layout.
- A practice diagram without a `view` statement for a scenario still has a view of it, so a view
  deleted from this one is not missing. When the scenario and its view are both gone, Put
  it back brings both. A scenario deleted in the text without its view leaves an error, and the
  step waits until that is mended.

Beyond these six tutorials, the engine still needs a ring that leads into a closed panel or a
dialog (the ring on a field of the properties panel shows only while the panel is open), and a
link that starts a tutorial for the website's button. A line is hard to select away from its
label, which is a matter for the canvas and not for the tutorials.

## Phases

| Phase         | What ships                                                                                 | Who notices                          |
| ------------- | ------------------------------------------------------------------------------------------ | ------------------------------------ |
| 1a. The tour  | The engine, the tour, the bar, the marks, its entry in Help, tests, the guide page         | Only people who choose it from Help  |
| 1b. The offer | The first-visit offer, the one-line offer for people who arrive with a diagram, the answer | Every newcomer                       |
| 2. Tutorials  | The list in Help and tutorials 2 to 6 (built); the website's section (not yet)             | People who want to learn one feature |
| 3. Tips       | One-time tips in the same bar at the moment of need, and a switch to turn them off         | People past the tour                 |

Phase 1b follows once the tour reads well on macOS, Linux and Windows: the offer reaches every
newcomer, and the tour is the first thing it shows them.

The app sends no usage data, and this design keeps it that way. Whether the tour works is learnt
by watching a few newcomers take it before phase 1b, and from the feedback link on the finish.

## Decisions

The owner decided these on 29 December 2026.

| Decision                                           | Decided                                                  | The alternative, and why not                                                       |
| -------------------------------------------------- | -------------------------------------------------------- | ---------------------------------------------------------------------------------- |
| Does onboarding appear in the desktop app too?     | Yes, on macOS, Linux and Windows                         | Web only would break platform parity for no saving: it is the same web app         |
| Where does the guidance live?                      | The bar along the bottom                                 | A floating card covers the diagram; a pane on the right collides with Properties   |
| What does a first visit open?                      | The Welcome diagram; the practice diagram opens on start | Opening the practice diagram at once is plainer for people who only want to look   |
| How many steps?                                    | Four                                                     | A fifth for Add shape loses more people than it teaches                            |
| What does someone who arrives by a share link see? | The one-line offer                                       | The full offer pushes their diagram aside; no offer leaves them alone with it      |
| What is the tour called?                           | Take the tour                                            | Help already has Tutorial, which opens the website's longer one                    |
| What does step three teach first?                  | A plain drag, with Alt as a note                         | Alt first teaches the hint that survives growth, but nobody tries Alt on their own |
| Where does this design live?                       | Here                                                     | Outside the repository it would sit apart from the Help design                     |

### For the tutorials

The owner decided three of these on 30 December 2026, each as recommended. The fourth is open.

| Choice                                       | Decided                                                                                     |
| -------------------------------------------- | ------------------------------------------------------------------------------------------- |
| How does Help list the tutorials?            | One entry, Tutorials, with the tour first. It replaces Take the tour and the Tutorial link  |
| Which tutorials come first?                  | Numbers 2 to 6, in that order                                                               |
| What does Start in DiaDraw open?             | The web app; **Help ▸ Tutorials** serves the desktop app                                    |
| What happens to the website's Tutorial page? | Open. The recommendation is that it becomes the Tutorials section, told as tutorials 1 to 6 |
