# Checking a view's notation

A diagram reads best when everything on it speaks one notation: C4's people, systems and
containers, or UML's classes and their lines, or a flowchart's steps. Sometimes a shape from
another notation is just what you want, and sometimes one slips in by accident.

The notation check finds them, so you can decide. It is off until you turn it on.

```diadraw example
import "uml"

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
  }
  order = uml:class "Order"
}

view context {
  include *
}
```

Here the check warns about `order`, a UML class on a view of C4 kinds:

```text
"order" is of kind uml:class, but view "context" draws mostly c4 kinds (3 of 4 counted elements)
```

## Turning it on

| Where                                        | How                                                                     |
| -------------------------------------------- | ----------------------------------------------------------------------- |
| The web app and the desktop app, once        | Choose **Edit ▸ Check notation**                                        |
| The web app and the desktop app, as you type | Tick **Check notation** in the **⋯** menu beside the **Source** heading |
| VS Code                                      | Turn on the setting `diadraw.checkNotation`                             |
| The command line                             | Run `diadraw check --lint file.draw`                                    |
| An AI agent                                  | Pass `lint: true` to the `check` tool of the [MCP server](agents.md)    |

**Edit ▸ Check notation** checks the diagram once. A message at the bottom of the canvas lists
the diagram's problems, the notation's among them, or says **No problems**.

The box keeps the check on while you type, and the app remembers it for every diagram.

## Where the warnings show

| Where                                                       | What you see                                                        |
| ----------------------------------------------------------- | ------------------------------------------------------------------- |
| The text, in the app with the box ticked                    | A wavy underline. Point at it to read the warning                   |
| The [status line](panels.md#the-status-line-under-the-text) | The count, such as `1 warning`. Click it to go to the first problem |
| VS Code                                                     | The warning beside the text's other problems                        |
| The command line                                            | `file.draw:8:11: warning:` and the message, one line for each       |

A warning is only advice. The diagram draws the same either way, and `diadraw check --lint` still
succeeds.

## What it warns about

For each view, the check works out the view's notation: the library most of its boxes are of. Then
it warns about what is of another library.

| It warns about                              | For example                                        | The underline is under |
| ------------------------------------------- | -------------------------------------------------- | ---------------------- |
| An element of another library's kind        | A `uml:class` on a view of containers              | The element's kind     |
| A line of another library's kind            | `web -[uml:inherits]-> api` between two containers | The line's arrow       |
| An element drawn as another library's shape | `style order { shape c4:person }` on a UML class   | The `shape` entry      |

A line is checked where the view draws it: between its two ends, or between the boxes that hold
them. A shape that a kind you declare names is checked as a style block's is.

Each warning names every view the element or the line is off in:

```text
"order" is of kind uml:class, but views "context" and "containers" draw mostly c4 kinds
```

## How a view's notation is worked out

The check counts the boxes a view draws by the library their kinds come from, and takes the
library with the most.

| Kind of a box                                                               | Counts as                                     |
| --------------------------------------------------------------------------- | --------------------------------------------- |
| A library's, such as `uml:class`, `er:entity` or `bpmn:task`                | That library, whatever alias its `import` has |
| `person`, `system`, `container` or `component`                              | `c4`                                          |
| One you declare, such as `kind service = container { }`                     | What it is built on, here `c4`                |
| `process`, `decision`, `start`, `end`, `group`, `port`, `database`, `queue` | Nothing                                       |
| One built on `note`                                                         | Nothing                                       |

A box that counts as nothing is left out of the count, and its kind never gets a warning.

Because the notation comes from what the view draws, adding or removing a box can change it. A
view of three containers and two classes warns about the classes. One more class makes it a tie,
and a tie warns about nothing.

A view's [`notation`](../dsl/notations.md) statement breaks a tie in favour of
its library. Two entities and two classes on a view with `notation er:chen` warn about the
classes, and the warning says that the statement broke the tie.

## What is not checked

| Not checked                                          | Why                                                   |
| ---------------------------------------------------- | ----------------------------------------------------- |
| A sequence diagram                                   | Its lifelines are whatever takes part in the scenario |
| The outline `include **` draws round a neighbour     | It only shows where the neighbour lives               |
| Shapes, in a document with `theme drawio`            | An import from draw.io keeps draw.io's look           |
| A shape without a library's alias, such as `ellipse` | It belongs to no notation                             |

The neighbour itself is counted, and in a document with `theme drawio` the kinds still are.

A document without a view is checked as the view it gets by default, which a warning calls
`default`.

## When you mean it

When a shape from another notation is what you want, leave it. Turn the check off when you no
longer need it: clear the box, or the setting in VS Code.
