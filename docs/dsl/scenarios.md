# Scenarios

A scenario is the steps of one interaction, such as logging in: who sends which message to whom,
in order. It lives in the model beside the elements, as `name = scenario "Title" { … }`. The title
is optional: without one, the scenario's name stands in for it.

A view `of` it draws the steps as a sequence diagram, or as numbered lines between boxes (a C4
dynamic diagram). The same participants can take part in many scenarios, and the model's
relationships stay a summary of who talks to whom.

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

## Steps

The steps are messages, activations, notes, refs, dividers, delays and frames.

| Step          | Written                                                                       |
| ------------- | ----------------------------------------------------------------------------- |
| A message     | `user -> web "Log in"`: `->` is a call, `->>` an async message, `-->` a reply |
| An activation | `activate web`, then `deactivate web`                                         |
| A note        | `note "text" over a b`, `note "text" left of a` or `note "text" right of a`   |
| A ref         | `ref "text" over a b`                                                         |
| A divider     | `divider "Later"`                                                             |
| A delay       | `delay "5 minutes"`                                                           |
| A frame       | `alt "valid" { … } else "invalid" { … }`                                      |

Notes and refs put their text first. A note or a ref in the old order, `note over a b "text"` or
`ref over a b "text"`, is an error that shows the step to write.

### Frames

| Frames                                                                                  | Sections                               |
| --------------------------------------------------------------------------------------- | -------------------------------------- |
| `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group`, and UML's `seq` and `strict` | Optional `else "label" { … }` sections |
| UML's `neg`, `assert`, `ignore` and `consider`                                          | One section: an `else` is an error     |

## More steps for UML's sequence diagrams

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

### The ends of a message

A message has a participant at one end at least.

| Written | Rule             |
| ------- | ---------------- |
| `[`     | Starts a message |
| `]`     | Ends one         |
| `found` | Is only a source |
| `lost`  | Is only a target |

Where an element is named `lost` or `found` the word still means the end, with a warning. `new` is
read as the keyword only when a name follows it on the same line.

### Message names

- Message names are unique in their scenario.
- `time`, `duration` and `before` name messages of it; another name, or an element's, is an error.
- A message does not take the name of an element or a scenario in its scope, which a constraint
  would read as that.
- Removing a participant removes its messages and the constraints that name them.

A message is not named after a word that starts a step: `activate`, `deactivate`, `destroy`,
`note`, `divider`, `delay`, `ref`, `coregion`, `continuation`, `invariant`, `time`, `duration`,
`autonumber`, a frame's operator, `else` or `before`.

A step that ends in a name (`activate`, `deactivate`, `destroy`, `time … at`,
`duration … from … to`, `before`) has it on the same line.

### The order of the steps

The steps are read in the order they are written, a frame's branches too, `par`'s included:

- a participant that `new` creates takes no part before that message;
- one that `destroy` ends takes no part after it;
- so two branches cannot each create the same participant.

A coregion's messages start or end on its lifeline.

Breaking one of these rules is an error that says what to move.

## Where a scenario is declared

A scenario is declared in the model block or in an element. In an element its id is the element's
id and its name (`shop.checkout`), and its steps name elements from there, as the element's
relationships do.

The scenario's name is one of the element names, so no element may have it. Naming it where an
element is expected (`include login`, `a -> login`) is an error that says to draw it with
`view … of login`.

## A view of a scenario

The view decides how the steps are drawn.

### Participants

| The view         | Draws                                                          |
| ---------------- | -------------------------------------------------------------- |
| Has no `include` | Every element the steps name                                   |
| Has an `include` | Exactly what it lists, as in any view (`include user web api`) |
| Has an `exclude` | Not the one it names, or every one inside a container it names |

In a sequence the steps of a participant the view does not draw are not drawn, with a warning.

### The order of the lifelines

The lifelines come in the order the steps first name them. `order api web user` puts those in
that order: each is pulled forward to just before the first one that must follow it, and the
others keep their order.

As in a layered view, `order` orders each two names next to each other in it. A name the view
does not draw breaks the chain there, and the `order` is reported as not followed.

With no `order`, an `include` whose names would have put the lifelines in another order gets a
warning that shows the `order` to write. That is the order `include` used to give, names beside a
wildcard or a selector too.

```
view authentication of login {
  include user web              // these two, and no other participant
  order web user
}
```

### Numbering the messages

`autonumber` numbers the messages. A sequence's `autonumber` counts the messages it draws, `1`,
`2`, without an outline. On boxes the messages are always numbered: see [Numbers](#numbers).

### Layout

A view of a scenario is drawn with `layout sequence`. It gets that without a `layout` statement,
or with one that names no algorithm. The printer writes the algorithm of a scenario's view when
it is another, `layout layered` included.

## A scenario on boxes

With a box layout (`layered`, `fixed`, `grid`, …) the view draws the scenario on the boxes, as
C4's dynamic diagrams do.

| Each                   | Is drawn as                                                                             |
| ---------------------- | --------------------------------------------------------------------------------------- |
| Element the steps name | A box, as in any view: with its ports, inside its parent when the view shows the parent |
| Message                | A line between two boxes, labelled with its number and text                             |

```
view signin of login {
  layout layered direction right
}
```

### Numbers

The messages are numbered in order, `1.`, `2.`. A frame or a coregion takes one number and
numbers the messages in it under that one, on through all its sections: `3.1`, `3.2`, and the
messages of a frame in it `3.2.1`.

The messages are always numbered on the boxes, so `autonumber` there gets a warning.

### Which messages get a line

The view draws only these lines, not the model's relationships. So a `connector` or `route` in it
draws nothing, with a warning.

| A message                                                        | On the boxes                                               |
| ---------------------------------------------------------------- | ---------------------------------------------------------- |
| An async one (`->>`)                                             | An async line                                              |
| A call or a reply                                                | A plain line                                               |
| To an element the view does not draw (`exclude bank.api.signin`) | A line to its nearest drawn ancestor, as any line is       |
| With an end the view does not draw at all                        | No line, and a warning that names the message and that end |
| Between a box and itself, or a box inside it                     | No line and no warning, as a written line there does not   |
| A lost, found or gate message                                    | No line: it has no box at one end                          |

Drawing a message to the nearest drawn ancestor is how a view zooms out. A message with no line
keeps its number.

A lost, found or gate message is drawn only by the sequence, as the other steps are: notes,
activations, refs, dividers, delays, constraints and frames' labels.

## A scenario no view draws

A scenario no view draws still gets a diagram: the host adds a view of it, named after it, before
every other view, the default view of everything included.
