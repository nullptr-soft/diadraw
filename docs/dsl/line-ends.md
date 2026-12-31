# What ends with its line

This is the sixth of the [line rules](lines.md). Inside a statement, these end with their line:

| What ends with its line    | Which                                                                                     |
| -------------------------- | ----------------------------------------------------------------------------------------- |
| A list of names            | The one after `include`, `exclude`, `align`, `order`, `around`, `over` and `in`           |
| An end's facts             | Those after `source` or `target`                                                          |
| A step that ends in a name | `activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to` and `… before …` |
| A name                     | The one after `on`                                                                        |

A list and an end's facts take any number of words, so the end of the line is what ends them: the
words on the next line are not read as more of them. A step's name, and the name after `on`, is
on the keyword's own line. [`over`](#over-with-no-name-on-its-line) differs when its own line has
no name.

Because of this, `source`, `target`, `on`, `in` and an end's facts are clauses on a line that
continues a statement, and names on a line of their own. So an element may be named `source` or
`in`, and a line that starts with that name starts a statement about it.

## The next line goes on with the next clause

A line that continues the statement goes on with its next clause. Here the list after `align` ends
with its line, and the indented line goes on with `align`'s next clause, `horizontally`:

```
view v {
  include *
  align customer shop
    horizontally
}
```

An end's facts work the same way: they end with their line, or at the next clause's word, the
other end's `source` or `target` included. Here each end has a line of its own, as the printer
writes them:

```
import "uml"

model {
  loan = uml:class "Loan"
  item = uml:class "Item"
  loan -[uml:associates]-> item "of"
    source multiplicity "0..*" qualifier "copy: Int"
    target navigable
}
```

## A list can't go on over lines

Names after `include`, `exclude`, `align`, `order` or `around` written on the next line are an
error, which says to write them on the list's line:

```
view v {
  include api
    web                        // error: a list of names ends with its line
}
```

Write a long list as several statements instead. `include` and `exclude` may be written as many
times as needed:

```
view v {
  include customer shop
  include payments warehouse
}
```

## Every word after `include` or `exclude` is a name

On its line, every word after `include` or `exclude` is a name (or a `tag "…"` selector, which
[joins the name before it](views-and-scenarios.md#views-and-selectors)). So
`include api layout web` lists three elements, one of them named `layout`. If no element has that
name, the error says to start `layout` on a line of its own:

```
view v {
  include api layout direction right   // error: start layout on a line of its own
}
```

The other lists also end at their own words, on the same line:

| The list of | Ends at                                                                         |
| ----------- | ------------------------------------------------------------------------------- |
| `align`     | `horizontally` or `vertically`                                                  |
| `pin`       | `first` or `last`                                                               |
| `around`    | `style`, a [removed spelling](keywords.md#removed-spellings) read for its error |
| `in`        | The next clause's word                                                          |

In an `align`, and a `pin` that ends in `first` or `last`, `tag "…"` is a selector too, and joins a
kind before it.

## `over` with no name on its line

A step with `over` reads its names from the next line when none is on `over`'s own line:
`note "n" over`, then `web api` indented under it, is read as `note "n" over web api`. Only that
one line is read: a name on a line after the one that has `over`'s names is an error.

## The errors, in short

| What was written                                                                                                  | What the error says, for example                                                  |
| ----------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| Names after `include`, `exclude`, `align`, `order` or `around` on the next line                                   | a list of names ends with its line                                                |
| A group after `in`, or a name after `on`, on the next line                                                        | "ops" is no clause of this declaration: a clause has a value on its line          |
| An end's fact on the next line. `multiplicity` has a message of its own                                           | `` `navigable` says what a line says about one of its ends, on that end's line `` |
| A step's participant on the next line                                                                             | Expected a participant on the same line                                           |
| The message a `time … at`, `duration … from … to` or `… before …` step names, on the next line                    | Expected a message's name on the same line                                        |
| A name after `over`, in a note, a ref, a continuation or an invariant, on a line after the one that has its names | a line indented under a statement goes on with it                                 |
| An element named like a view keyword, not declared, in an `include` or `exclude` list                             | start layout on a line of its own (after "Unknown element")                       |

A word on the next line that the list would not take, such as a name no element has, gets
`a line indented under a statement goes on with it` instead of the first of these.

The errors of the other rules are in [Lines and statements](lines.md#the-errors-in-short).
