# Element kinds from libraries

A library can add element kinds (its manifest's `kinds`, see
[Kinds in the manifest](../libraries/kinds.md)). A document names them through the library's alias,
as it names its shapes:

```
import "acme-platform@^1" as acme

model {
  orders = acme:service "Orders" classifier "Go"
  events = acme:topic "Order events"
  jobs = acme:queue "Jobs" {
    worker = component "Worker"
  }
  orders -> events "publishes"
}
```

The kind is stored as written, `acme:topic`, so the model and the printed text keep it. Library
kinds are always qualified, so they never collide with built-in kinds or with each other.

## How an element of a library kind is drawn

An element of a library kind draws as the kind's shape (a library drawing or a base shape) in the
kind's colours, unless it sets its own `shape` or `style`.

With children it draws as a boundary, with the kind's drawing, if it has one, in the corner. The
boundary is labelled with the element's classifiers, or without any with the kind's stereotype
(`Jobs [queue]`), as C4 kinds are.

Some kinds treat their children another way:

| The kind               | Its children                                                           |
| ---------------------- | ---------------------------------------------------------------------- |
| Drawn as a `looplimit` | The element draws as a loop round them                                 |
| Closed                 | They are the element's definition, drawn only in a view of the element |

For a closed kind, see `*` under [Views and selectors](views-and-scenarios.md#views-and-selectors).

A view can draw a library's kinds another way with `notation`, when the library offers one (see
[Notations](notations.md)).

## A shape that is a kind too

A library shape that says which kind of element it draws (its `kind` in the manifest) is a kind
too. So `db = team:store "Orders"` draws the shape, as `db = database "Orders"` with
`style db { shape team:store }` does.

A kind of the library comes before a shape of its name: when the library has a kind `store` as
well, `team:store` is that kind.

The c4 library's shapes say none: they are looks (`style db { shape c4:database }`), and C4's
elements are the built-in kinds and the library's own.

## What is reported

| Written                                            | Reported                                                          |
| -------------------------------------------------- | ----------------------------------------------------------------- |
| A kind whose alias no `import` declares            | A parse warning                                                   |
| A kind the library does not have                   | A warning at the kind as written, with the library's closest kind |
| The library's relationship kind on an element      | A warning that says to write it in an arrow                       |
| One of the library's shapes that is not a kind     | A warning that shows how to draw it as a shape                    |
| A kind the library has renamed                     | An error that shows the new spelling                              |
| A kind that is only built on, such as `bpmn:event` | An error that lists the kinds built on it                         |

For `er:attribute2` the warning asks: did you mean `er:attribute`? An element of a kind the
library does not have draws as a box in the default colours.

The built-in libraries' kinds are checked as the text is read, in every editor. A library on disk
is checked where libraries are resolved: by `diadraw check`, `diadraw render` and the language
server. Either way, a document with these warnings still lowers.
