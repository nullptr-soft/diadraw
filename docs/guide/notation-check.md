# Checking a view's notation

A diagram reads best when everything on it speaks one notation: C4's people, systems and
containers, or UML's classes and their lines, or a flowchart's steps. Sometimes a shape from
another notation is just what you want, and sometimes one slips in by accident. **Check Notation**
finds them, so you can decide.

It is off until you turn it on. On macOS and Windows choose **Edit ▸ Check Notation**; on Linux
choose **Check Notation** in the menu; in the web app tick **Check notation** above the text. The
app remembers it for every diagram. In VS Code set `diadraw.checkNotation` in the settings; on the
command line run `diadraw check --lint file.draw`; and an AI agent passes `lint: true` to the MCP
server's `check` tool.

## What it looks at

For each view, the check counts the boxes it draws by the library their kinds come from (`uml`,
`c4`, `bpmn`, `er`, `flowchart`, `aws`, `gcp` or a library of your own, whatever alias your `import`
gives it), and takes the one with the most. When several are level, the library of the view's
[`notation`](../dsl/libraries-and-facts.md#notations) breaks the tie; otherwise the view is not checked. Then it warns
about:

- an element of another library's kind, such as a `uml:class` on a view of containers;
- a line of another library's kind, such as a `uml:inherits` between two containers, where the
  view draws it (between the containers, or between the boxes that hold them);
- an element that a style block (or its own kind) draws as another library's shape, such as
  `style order { shape c4:person }` on a UML class.

```
import "uml"

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
  }
  order = uml:class "Order"   // "order" is of kind uml:class, but view "context"
                              // draws mostly c4 kinds (3 of 4 counted elements)
}

view context { include * }
```

Each warning names every view the element or line is off in. Of the built-in kinds, `person`,
`system`, `container` and `component` count as C4's. A kind you declare counts as its base does.
The other built-in kinds (`process`, `decision`, `start`, `end`, `group`, `port`,
`database`, `queue`), the kinds built on the base `note`, and the base shapes (`cloud`, `ellipse`, …) belong to no notation: they are
not counted and never warn. A sequence view is not checked, since its lifelines are whatever takes
part in the scenario, and neither is the outline `include **` draws round a neighbour. An element
imported from draw.io keeps draw.io's look, so its shape is not checked (its kind is).

Because the view's notation is worked out from what it draws, adding or removing an element can
change it: a view of three containers and two classes warns about the classes, and one more class
makes it a tie, which warns about nothing.

## When you mean it

The warnings are only advice: the diagram draws the same either way, and `diadraw check --lint`
still succeeds. When a shape from another notation is what you want, leave it, and turn the check
off when you no longer need it.
