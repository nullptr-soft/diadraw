# The canvas edits a sequence by its printed lines

A sequence view's canvas moves, adds, reconnects and removes a scenario's steps by dragging on
the diagram, in every app. It makes the same edits the Steps panel makes
([The Steps panel edits a scenario line by line](the-steps-panel-edits-a-scenario-line-by-line.md)),
so a drag writes only the lines it is about, and one Undo takes it back.

- **A drawn part stands for a printed line.** The layout records, for each part it draws (a
  message, a frame's top edge and tag, an `else` separator, a frame's bottom edge, an activation
  bar's ends, a coregion's brackets, a note, a divider and so on), the line of the printed scenario
  it comes from: a step, a frame's head, a section, or a closing brace. It records the y of each
  gap between lines too. A drag picks a line and drops it in a gap, so the canvas needs no idea of
  frames or sections of its own.
- **Braces move, so frames grow and shrink.** Dragging a frame's bottom edge or an `else` line
  moves that brace or section line past the steps at its own depth, which takes steps into the
  frame or lets them out. The same rule, `can_move_step_line`, runs in the core and the web
  canvas, so the gaps a drag offers are the ones the edit accepts: a line never lands inside a
  nested frame, and a frame never goes inside itself.
- **A drawn message is the only new step a drag writes.** From one lifeline to another it adds
  `from -> to "message"` at the gap pressed; every other step kind is added from the panel, where
  its text can be typed. Dropping a message's end on another lifeline rewrites that message with
  the printer, keeping its arrow, label and name.
- **A lifeline's head drag writes `order`**, as the view's hint, with every lifeline in its new
  place: the steps say what is sent, the view says where the participants stand (principle 1).
  The previous `order` hint is replaced, not added to.
- **Steps an excluded lifeline would show still have lines**, so gaps and lines count the whole
  scenario, and a move never skips or drops a step the view does not draw.
