# Editing a sequence diagram's steps

A view of a scenario (`view login of login`) draws a sequence diagram from the scenario's steps,
or, with a box layout, its messages as numbered lines between boxes:

```diadraw example
model {
  user = person "User"
  web = container "Web"
  api = container "API"

  login = scenario "Log in" {
    user -> web "Log in"
    alt "valid" {
      web -> api "Check"
      web --> user "Welcome"
    } else "invalid" {
      web --> user "Error"
    }
  }
}

view login of login {
}
```

While such a view is on the canvas, the **Steps** panel lists those steps. It is in the
properties panel, below the properties. You edit the steps there, on the diagram, or in the text.

## Starting a sequence diagram

Open the view picker above the canvas, or **Diagram ▸ Views**, and choose
**New sequence diagram…**. Give the scenario a name and choose **Create**.

- The scenario is written at the end of the model block:
  `checkout = scenario { web -> db "message" }`.
- Its first message runs between two elements of the view you were on, so its lifelines show at
  once.
- The canvas moves to the view that draws the scenario, which takes the scenario's name.
- A view with fewer than two boxes gives a scenario with no steps: add them from the Steps
  panel. Ports and a table's rows do not count as boxes.
- In a diagram with no elements yet, the dialog offers to add a person and a system with a first
  message.

## The scenario's title

The **Scenario title** field above the steps holds the scenario's title: the quoted text after the word
`scenario`. Type in it, then press Return (Enter) or leave the field. Escape puts the title back.

- The title is a name for people. **View of**, in the **View** section of the properties, lists
  the scenario under it. The diagram does not draw it.
- `login = scenario "Log in"` has the title `Log in`. The view and everything else in the text
  still call it `login`.
- Empty the field to go back to a scenario without a title, `login = scenario { … }`. Its own name,
  `login`, then stands in for one.
- A scenario from an [imported file](../dsl/models-in-several-files.md) keeps the title it has
  there.

## The Steps panel

Each row is one step, written as the text writes it: `user -> web "Log in"`, `activate web`,
`note "retry" over web`.

The steps of a frame (`alt "card ok"`), of each of its further sections (`else "declined"`) and
of a coregion (`coregion over web`) are indented below its row. Rows leave out the braces: the
indentation shows what is inside what.

| To            | Do this                                                                                |
| ------------- | -------------------------------------------------------------------------------------- |
| Add a step    | Choose its kind in **Add…**. It goes below the selected row, or at the end without one |
| Change a step | Type in its row, then press Return (Enter) or leave the row. Escape puts the row back  |
| Move a step   | Select its row and press **↑** or **↓**. It moves one line, with the steps inside it   |
| Remove a step | Select its row and press **Remove**. The steps inside it go too                        |

Two rules keep the outline in shape:

- A frame stays a frame and a section a section: change its operator or label, not what it is.
- A step moves into a frame when it passes the frame's first or last line, and out of it the same
  way, so a few presses take it anywhere.

### What Add offers

**Add…** has one entry for each kind of step:

| Kind        | Entries                                                                                                                             |
| ----------- | ----------------------------------------------------------------------------------------------------------------------------------- |
| Messages    | Message, Async message, Reply, Named message, Create, Lost message, Found message, Gate in, Gate out                                |
| Lifelines   | Destroy, Activate, Deactivate, Coregion                                                                                             |
| Marks       | Note, Divider, Delay, Ref, Continuation, State invariant                                                                            |
| Constraints | Time constraint, Duration constraint, General ordering                                                                              |
| Frames      | `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group`, `seq`, `strict`, `neg`, `assert`, `ignore`, `consider`, and else section |

- The new step names the scenario's own participants. Change it to what you need.
- **Create** is there while some element takes no part in the scenario yet.
- The constraints are there once the scenario has named messages for them to name.
- An **else section** goes inside a frame: select the frame's row or a step in it.
- Added after a step in the middle of a section, an else section starts there. The steps below
  it in that section move into the new one.

### Numbering the messages

Click an empty part of the canvas and tick **Number the messages** under **View** in the
properties panel. It writes `autonumber` in the view, not in the scenario, so another view of the
same scenario keeps its messages as they are.

There too, **Shows** and **Except** pick
[whose lifelines the view draws](what-a-view-shows.md#choosing-what-it-shows).

## On the canvas

A sequence diagram's steps are edited on the diagram too:

| To                                        | Do this                                                                           |
| ----------------------------------------- | --------------------------------------------------------------------------------- |
| Select a step                             | Click it                                                                          |
| Move a step                               | Drag it up or down. A line shows where it will go                                 |
| Add a message                             | Drag from one lifeline to another. It is added at the place you pressed           |
| Give a message another sender or receiver | Select the message, then drag the handle on one of its ends onto another lifeline |
| Remove a step                             | Select it and press Delete (Backspace). The steps inside it go too                |
| Clear the selection                       | Press Escape                                                                      |
| Give a participant another place          | Drag its head sideways                                                            |

- A step selected on the diagram is selected in the Steps panel, and a row selected in the panel
  is outlined on the diagram.
- A message added by a drag reads `user -> web "message"`. Change its text in the Steps panel.
- A drag of a head writes the view's `order` with every lifeline in its new order (see the
  [DSL reference](../dsl/scenarios.md)).

### Where to click and drag

A message, a note, a divider, a delay or a ref is clicked and dragged on its own drawing. The
other steps have these handles:

| You click or drag                      | What it is, and what a drag moves                                                                |
| -------------------------------------- | ------------------------------------------------------------------------------------------------ |
| A frame's top edge or its operator tag | The frame. It moves with every step inside it, and never into itself                             |
| An `else` line                         | A section. The line moves among its frame's steps, so the section takes in more or fewer of them |
| A frame's bottom edge                  | The end of the frame. It moves up past the frame's last steps or down past the steps below it    |
| An end of an activation bar            | Its `activate` or `deactivate` step                                                              |
| A bracket of a coregion                | Its first or last line                                                                           |

A frame's bottom edge does not go into another frame.

## Removing a scenario

Go to a view of the scenario, open the view picker or **Diagram ▸ Views**, and choose
**Remove scenario “…”**. A question names the views that go with it: every view of the scenario,
because none of them has anything to show without it. The elements and the lines between them
stay, and so do comments above the scenario or a view. One **Undo** brings the scenario and its
views back.

A scenario with an error in its text can't be removed this way, because it may hold lines that the
diagram doesn't show. Nor can one with a view that has no `}`. Fix the error first, or remove it in
the text. One from an imported file is removed in that file.

**Remove “…”** in the same menu removes only the view. A scenario without a view gets
[one of its own](../dsl/scenarios.md#a-scenario-no-view-draws), which the text does not write, so
the diagram still shows it.

## What an edit changes in the text

Each edit is one change to the text, so one **Undo** takes it back. It changes only the lines of
the steps it is about:

- A changed step keeps its indentation and a comment at the end of its line.
- A moved step takes the comments above it along.
- The other steps stay as they are written.
- A row cannot hold a comment. Write comments in the text.

A scenario's block may not put each step on a line of its own, for example with a frame written
on one line. Then the block is written afresh, without the comments inside it, and the app says
that it reformatted the text. Undo brings the comments back.

## When an edit is not made

| What is wrong                                                                     | What happens                                                      |
| --------------------------------------------------------------------------------- | ----------------------------------------------------------------- |
| The text would not read back, for example a step names an element the model lacks | The row keeps what you typed, and the reason shows below the rows |
| The scenario's text has an error                                                  | The panel asks you to fix it in the text first                    |

The steps' syntax is in the [DSL reference](../dsl/scenarios.md).
