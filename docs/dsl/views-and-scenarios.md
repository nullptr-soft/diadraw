# Views and scenarios

## Views and selectors

`include` and `exclude` pick what a view shows, with the selectors style blocks use:

```
view services {
  include container component      // every container and component
  exclude tag "legacy"             // …but none tagged legacy
}
view people {
  include person tag "customer" shop.web
}
```

- `*` is every element in the view's scope: the scope's children in a `view … of x` (not its
  ports, which are on its edge), every element otherwise, except what is inside a closed element
  (a library kind marked `closed`, as `fc:predefined` is): its children are its definition, which
  a `view … of` it shows, so a view of everything draws it closed. A view that names one of them
  shows it, and only the steps it names. A kind (`container`, `c4:browserapp`), a tag (`tag "legacy"`) or both
  (`container tag "legacy"`) pick from the same elements. A kind picks the kinds built on it
  too: `include bpmn:task` picks the user tasks and the service tasks, and `include process`
  the elements of `kind phase = process`. A `c4:instance` is picked as written, by `c4:instance`,
  a kind declared on it and its own tags, though it is drawn as the element its `of` names.
  A name right before `tag "…"` is its kind, so a tag on its own after a name goes on a line of
  its own: `include mail`, then `include tag "legacy"`. A view can have several `include` and
  `exclude` lines, which add up.
- A name is an element when one resolves from the view's scope (`shop.web`, or `web` inside
  `view … of shop`); otherwise it is a kind, when it is built in, a used library's or some
  element's. No element is named after a kind, so the two never meet. Anything else is an
  `Unknown element` error.
- `**` in a `view … of x` adds to `*` the scope itself, drawn as an outline round its children,
  and its neighbours: the elements outside it with a line to or from anything inside it, at any
  depth and in either direction. Each neighbour is drawn as itself (a port as its owner, whole and
  with its ports), inside an outline of its parent (one level up, and no further); a top-level neighbour is a plain box. Lines that reach
  only such an outline are not drawn. Without a scope `**` is `*`. The second star means the
  neighbours, not a deeper level: what is inside the scope's children is still lifted to them.
- `exclude` removes from whatever the view holds, the neighbours and their parents too:
  `include **` with `exclude person` leaves out the people around a system. `exclude **` is
  `exclude *`, with a warning.
- An element that `exclude` picks, by its name, its kind, a tag or `*`, takes everything inside it,
  whether or not the view would draw that element: `exclude shop` leaves out the shop, its containers
  and their components, and `exclude system` every system with what it holds. Inside means written in
  the element's block; an element that belongs to a group by `in` is not inside it.
- `include shop` draws the shop alone; `*` and the other names say what else is drawn. To draw what is
  inside a container without its frame, leave the container out of `include`:
  `include shop.web shop.db`.
- `exclude` wins. `include shop.web` with `exclude shop` does not draw `shop.web`, and a warning says
  so. A kind or a tag in `include` gets one too when everything it picks is left out and some of it
  only because of what it is inside. What `exclude` picks itself gets none: `include mail` with
  `exclude mail`.
- In a `view … of x`, `x` and the elements it is in are excluded alone, since the view is of what
  they hold. In a `view … of shop`, `include **` with `exclude shop` draws the shop's containers and
  neighbours without its outline; in a `view … of shop.api`, `include **` with `exclude system` leaves
  out the other systems and keeps the shop's other containers.
- A kind or a tag in `include` that picks nothing in the view is a warning, and so is one in
  `exclude` that leaves nothing out.
- A view without `include` includes `*`. A scoped view whose element has nothing inside it (or
  only ports), and that names no element of its own, is a warning: it shows nothing.
- A view draws a line between two `c4:instance`s in one `c4:environment` for each line between
  what they are `of`, with that line's label, classifiers, kind, tags and look (the blocks that
  name the line too). Like a line lifted to a visible ancestor, it is drawn, not written: renaming
  or removing the container's line changes every deployment diagram, and a line written between
  the two boxes is drawn instead. A line between elements inside what they are `of`, or a view
  that draws only the nodes, gives one line between two boxes, the first, as any lifted line does.
  A drawn line cannot be named by `route` or `connector` yet.

```
view containers of shop {
  include **          // the shop's containers, in an outline of the shop, and who they talk to
}
```

## Scenarios

A scenario is the steps of one interaction, such as logging in: who sends which message to whom,
in order. It lives in the model beside the elements, as `name = scenario "Label" { … }`, and a view
`of` it draws the steps as a sequence diagram, or as numbered lines between boxes (a C4
dynamic diagram). The same participants can take part in many
scenarios, and the model's relationships stay a summary of who talks to whom.

```
model {
  user = person "User"
  web = container "Web"
  api = container "API"

  login = scenario "Log in" {
    user -> web "Log in"          // ->  call, ->> async, --> reply
    activate web
    alt "valid" {
      web --> user "Welcome"
      note "token issued" over web api
    } else "invalid" {
      web --> user "Error"
      note "logged" right of web
    }
    deactivate web
    divider "Later"
    delay "5 minutes"
    ref "Logout" over user web
    loop "every 30 s" { web ->> api "heartbeat" }
  }
}

view login of login {
  autonumber
}
```

- The steps are messages, activations, notes, refs, dividers, delays and frames. Frames are `alt`,
  `opt`, `loop`, `par`, `critical`, `break`, `group`, and UML's `seq`, `strict`, `neg`, `assert`,
  `ignore` and `consider`, each with optional `else "label" { … }` sections. Notes and refs put their text first: `note "text" over a b`, `note "text" left of a`,
  `ref "text" over a b`. A note or a ref in the old order, `note over a b "text"` or
  `ref over a b "text"`, is an error that shows the step to write.
- More steps, for UML's sequence diagrams:

  ```
  sent = user -> web "Log in"          // a named message, for the constraints below
  web -> new session "open"            // creates session: its head is drawn at the message
  destroy session                      // ends session's lifeline with a cross
  web -> lost "ping"                   // a lost message; found -> web "tick" is a found one
  [ -> web "call"                      // a gate: in through the frame's left side
  web -> ] "reply"                     // and out through its right side
  coregion over web { … }              // steps on one lifeline, in any order
  continuation "Logged in" over user web
  invariant "{balance >= 0}" over web  // a state invariant, on one lifeline
  time "{t..t+3}" at sent              // a time constraint on a named message
  duration "{0..13}" from sent to got  // a duration constraint between two messages
  sent before got                      // a general ordering
  ```

  A message has a participant at one end at least. `[` starts a message and `]` ends one; `found`
  is only a source and `lost` only a target, and where an element is named `lost` or `found` the
  word still means the end, with a warning. `new` is read as the keyword only when a name follows
  it on the same line. Message names are unique in their scenario, and `time`, `duration` and
  `before` name messages of it; another name, or an element's, is an error. A message does not
  take the name of an element or a scenario in its scope, which a constraint would read as that. Removing a
  participant removes its messages and the constraints that name them.

  The steps are read in the order they are written, a frame's branches too, `par`'s included: a
  participant that `new` creates takes no part before that message, and one that `destroy` ends
  takes no part after it, so two branches cannot each create the same participant. A coregion's
  messages start or end on its lifeline. `neg`, `assert`, `ignore` and `consider` have one
  section, without `else`. Each of these is an error that says what to move.

  A message is not named after a word that starts a step: `activate`, `deactivate`, `destroy`,
  `note`, `divider`, `delay`, `ref`, `coregion`, `continuation`, `invariant`, `time`, `duration`,
  `autonumber`, a frame's operator, `else` or `before`. A step that ends in a name (`activate`,
  `deactivate`, `destroy`, `time … at`, `duration … from … to`, `before`) has it on the same line.

- A scenario is declared in the model block or in an element. In an element its id is the
  element's id and its name (`shop.checkout`), and its steps name elements from there, as the
  element's relationships do.
- The scenario's name is one of the element names: no element may have it, and naming it where an
  element is expected (`include login`, `a -> login`) is an error that says to draw it with
  `view … of login`.
- The view decides how the steps are drawn. Which participants it draws: without `include`, every
  element the steps name; with `include`, exactly what it lists, as in any view
  (`include user web api`); `exclude` leaves one out, or every one inside a container it names. In a sequence the steps of a participant the
  view does not draw are not drawn, with a warning. The order of the lifelines: they come in the
  order the steps first name them, and `order api web user` puts those in that order, each pulled
  forward to just before the first one that must follow it, the others keeping their order. As in
  a layered view, it orders each two names next to each other in it: a name the view does not
  draw breaks the chain there, and the `order` is reported as not followed. With no `order`, an
  `include` whose names would have put the lifelines in another order (as `include` used to,
  names beside a wildcard or a selector too) gets a warning that shows the `order` to write.
  `autonumber` numbers the messages.

  ```
  view authentication of login {
    include user web              // these two, and no other participant
    order web user
  }
  ```

- A view of a scenario is drawn with `layout sequence`; without a `layout` statement, or with
  one that names no algorithm, it gets it. The printer writes the algorithm of a scenario's view
  when it is another, `layout layered` included.
- With a box layout (`layered`, `fixed`, `grid`, …) the view draws the scenario on the boxes, as
  C4's dynamic diagrams do: each element the steps name is a box, drawn as in any view (with its
  ports, inside its parent when the view shows the parent), and each message is a line between
  two boxes, labelled with its number and text. The messages are numbered in order, `1.`, `2.`; a
  frame or a coregion takes one number and numbers the messages in it under that one, on through
  all its sections, `3.1`, `3.2`, and a frame in it `3.2.1`. The view draws only these lines, not
  the model's relationships, so a `connector` or `route` in it draws nothing, with a warning. An
  async message (`->>`) is drawn as an async line; a call and a reply as plain lines. A message
  to an element the view does not draw (`exclude bank.api.signin`) is drawn to its nearest drawn
  ancestor, as any line is: that is how a view zooms out. A message with no line keeps its
  number. One with an end the view does not draw at all gets a warning that names it and that
  end. One between a box and itself or a box inside it gets no line and no warning, as a written
  line there does not. A lost, found or gate message has no box at one end, so it is drawn only
  by the sequence, as the other steps are: notes, activations, refs, dividers, delays,
  constraints and frames' labels. The messages are always numbered on the boxes, so
  `autonumber` there gets a warning.
  (A sequence's `autonumber` counts the messages it draws, `1`, `2`, without an outline.)

  ```
  view signin of login {
    layout layered direction right
  }
  ```

- A scenario no view draws still gets a diagram: the host adds a view of it, named after it,
  before the default view of everything.
