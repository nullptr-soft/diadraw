# Kinds carry their notation

The samples used `shape` and inline styles to say what an element is: `process "Paid" shape
rounded` for a state, `process "Pay" shape ellipse` for a use case, a filled circle for an initial
node, `task "Check" shape bpmn.user_task` for a BPMN user task. The review decided that looks move
out of the model, so the kind has to say these things first.

- **Built-in kinds for UML's notation:** `state`, `usecase`, `actor`, `interface`, `initial`,
  `final`, `fork` and `join` each draw their shape. Their colours come from the theme: the
  initial node and the bars are solid in its text colour, so they follow a dark theme where a
  hard-coded fill did not. An interface's label sits under its lollipop by default, as an
  actor's does. The `bar` shape is solid in the element's stroke colour, so `process shape bar`,
  which was drawn in a fixed dark grey, now takes the theme's or its style's stroke.
- **A library shape that names its kind is a kind.** The BPMN library's 145 shapes each say which
  kind they draw, so `bpmn.user_task "Check"` needs no new manifest section, and the BPMN export
  reads the type from the kind as it read it from the shape. Such an element takes the theme's
  colours and the stereotype of the kind the shape names, as `task "Check" shape bpmn.user_task`
  does. Shapes that name no kind stay shapes only, so icon libraries do not flood the kind
  completions; the ones that do are offered with the kinds. A kind of the library comes before a
  shape of its name: the reference is the kind, and the shape's `kind` and `facts` are not read
  for it. The facts were once looked up under both, which gave a kind the facts of a shape of its
  name; `lib build` warns at such facts now.
- **A document declares kinds:** `kind phase = process { shape ellipse fill "#fef3c7" }`. The
  model keeps elements under the kind as written; a resolved view draws them as the kind the
  chain comes down to (`kind`), with the declared kinds in `declared_kinds`. Drawing code that
  asks what an element is (a class's compartments, a C4 stereotype, the BPMN type) needs no
  change, and the exporters call the same `apply_declared_kind`.
- **A declared kind's look sits between the theme and the style blocks.** Its keys draw over the
  theme, including a theme's entry for the kind, and the document's style blocks draw over them.
  Style blocks picked the kind as written, so `style process` did not reach a kind based on
  `process`. That changed with "A kind's name is not an id": a kind now picks the kinds built
  on it.
- Nothing warns on `shape` yet: the review orders the warnings after style rules can say what
  `shape` and inline styles say today.
