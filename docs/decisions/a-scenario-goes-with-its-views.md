# A scenario goes with its views

- **Removing a scenario removes every view of it,** in one edit, and the question before it names
  them. A view `of` a scenario that is gone would be an error in the text.
- **Removing its last view keeps the scenario.** It then gets
  [a view of its own](../dsl/scenarios.md#a-scenario-no-view-draws), so it stays in the lists. The
  question before the removal says so, because the diagram looks the same afterwards.
- **A view that the text does not write can't be removed.** Its command is off, as the commands that
  [move it](a-view-moves-past-another-in-the-text.md) are.
- **An empty title is the scenario's own name,** and is not written, as for every
  [default](a-default-is-not-written.md).
- **Both edits are refused rather than printed again** when they can't be made in place. A scenario
  with an error is not removed: when its `}` is missing, its block takes in the statements after it,
  which no diagram shows and nobody would see go. The same goes for a view of it without its `}`. A
  view with another error goes along.
- **Removing keeps the comments above,** as for a view. A comment there may be about more than the
  one scenario.
