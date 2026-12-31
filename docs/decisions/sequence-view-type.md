# Sequence view type

- **Steps live in a scenario, in the model.** `login = scenario "Log in" { … }` holds messages,
  activation, notes, frames with `else` sections, dividers, delays and refs; `view … of login`
  draws them. The steps used to live in the view's `sequence { … }` block, which made a view
  both say what happened and how to draw it, and an interaction could not be drawn twice without
  copying it. Now the scenario says what happens and the view only how it is drawn: which
  participants it draws (all that the steps name, or what `include` lists), the order of the
  lifelines (`order`), `exclude`, and `autonumber` (see
  [`include` picks a scenario view's lifelines, `order` orders them](include-picks-a-scenario-views-lifelines-order-orders-them.md)). A view of a scenario without `layout` gets `layout sequence`. A scenario no view
  draws gets a view of its own, so a document that tells one is never blank. Messages are not
  model relationships, so a reply (`-->`) inside a scenario needs no relationship back.
- **Its name is an element name.** A scenario shares the elements' namespace, so `view … of login`
  needs no keyword to say which kind of thing `login` is; naming it where an element is expected
  (`include login`, `a -> login`) is an error that says how to draw it. Notes and refs put their
  text first (`note "text" over a b`, `ref "text" over a b`), as view notes do.
- **Deterministic layout** (`sequenceLayout`): columns spaced so message labels fit, every step
  a fixed amount below the last, activation bars nested by depth
  (one starts at the message its `activate` follows and ends at the one its `deactivate` follows,
  and those messages end on its edge), frames sized to the
  participants they involve. The geometry carries a `sequence` part that the renderer draws
  (lifelines, frames with their tag and guards, activations, messages styled by kind, notes,
  double-line dividers, delays and ref boxes).
