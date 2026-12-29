# Editing a sequence diagram's steps

A view of a scenario (`view login of login`) draws a sequence diagram from the scenario's steps,
or, with a box layout, its messages as numbered lines between boxes.
Every app shows those steps in a **Steps** panel beside the canvas while such a view is on it,
below the properties.

To start one, choose **New Sequence Diagram…** in the view menu (beside the view picker) and give
the scenario a name. It is written at the
end of the model block, with a first message between two elements of the view you were on, so
its lifelines show at once: `checkout = scenario { web -> db "message" }`. The canvas moves to the
view that draws it, which takes the scenario's name. With fewer than two boxes on the view that a lifeline can stand for (a port or a table's row cannot),
the scenario starts with no steps and its canvas is empty: add them from the Steps panel.

Each row is one step, written as the text writes it: `user -> web "Log in"`, `activate web`,
`note "retry" over web`. A frame's row (`alt "card ok"`), each of its further sections
(`else "declined"`) and a coregion's row (`coregion over web`) have their steps indented below
them. Rows leave out the braces: the indentation shows what is inside what.

- **Add** puts a new step below the selected row, or at the end when no row is selected. Its menu
  has one entry for each kind of step: messages (call, asynchronous, reply, named, create, lost,
  found, through a gate), destroy, activate and deactivate, notes, dividers, delays, refs,
  continuations, state invariants, time and duration constraints, general orderings, coregions,
  every frame operator (`alt`, `opt`, `loop`, `par`, `critical`, `break`, `group`, `seq`,
  `strict`, `neg`, `assert`, `ignore`, `consider`) and `else` sections. The new step names the
  scenario's own participants; change it to what you need. Create appears while some element
  takes no part in the scenario yet, and time and duration constraints and general orderings once
  the scenario has named messages for them to name.
- An **else** section goes inside a frame: select the frame's row or a step in it. Added after a
  step in the middle of a section, it starts the new section there, and the steps below it in
  that section move into the new one.
- **Typing in a row** changes that step. Press Return (Enter) or leave the row to apply it. A frame
  stays a frame and a section a section: change its operator or label, not what it is.
- **↑** and **↓** move the selected row one line up or down, with the steps inside it. A step moves
  into a frame when it passes the frame's first or last line, and out of it the same way, so a
  few presses take it anywhere.
- **Remove** takes the selected row out, with the steps inside it.

To number the messages, click an empty part of the canvas and tick **Number the messages** under
**View** in the properties panel. It writes `autonumber` in the view, not in the scenario, so another
view of the same scenario keeps its messages as they are. There too, **Shows** and **Except** pick
[whose lifelines the view draws](what-a-view-shows.md#choosing-what-it-shows).

## On the canvas

A sequence diagram's steps are edited on the diagram too, in every app:

- **Click** a message, a frame's top edge or its operator tag, an `else` line, a frame's bottom
  edge, an end of an activation bar, a note, a divider, a delay, a ref or another step to select
  it. Its row is selected in the Steps panel, and a row selected in the panel is outlined on the
  diagram.
- **Drag a step up or down** to move it: a line shows where it will go. A frame dragged by its top
  edge or tag moves with every step inside it, and never into itself. An `else` line moves among
  its frame's steps, so the section takes in more or fewer of them, and a frame's bottom edge
  moves up past its last steps or down past the steps below it, but not into another frame. An
  activation bar's ends are its `activate` and `deactivate` steps, and a coregion's brackets its
  first and last line, so they move the same way.
- **Drag from one lifeline to another** to add a message there, at the place you pressed:
  `user -> web "message"`. Change its text in the Steps panel.
- A selected message shows a handle on each end. **Drag an end onto another lifeline** to send
  the message from, or to, that participant.
- **Delete** (Backspace) removes the selected step, with the steps inside it. Escape clears the
  selection.
- **Drag a participant's head sideways** to give it another place: this writes the view's `order`
  with every lifeline in its new order (see the [DSL reference](../dsl/README.md)).

Each edit is one change to the text, so one **Undo** takes it back. It changes only the lines
of the steps it is about: a changed step keeps its indentation and a comment at the end of its
line, a moved step takes the comments above it along, and the other steps stay as they are
written. A row cannot hold a comment; write comments in the text. When the scenario's block does
not put each step on a line of its own, for example a frame written on one line, the block is
written afresh instead, without the comments inside it, and the app says that it reformatted the
text. Undo brings them back.

When the text would not read back, for example a step that names an element the model does not
have, the edit is not made: the row keeps what you typed and the reason shows below the rows.
While the scenario's text has an error, the panel asks you to fix it in the text first.

The steps' syntax is in the [DSL reference](../dsl/README.md) under scenarios.
