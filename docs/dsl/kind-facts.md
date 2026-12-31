# Kind facts

A library kind can declare facts: clauses its elements (or lines) state about themselves, such as
what starts an event or whether a flow is the default one. A fact is written as its name and one
value after the declaration, as the other clauses are:

```
import "team-flows@^1" as flow

model {
  buyer = person
  seller = person
  paid = flow:event "Paid" trigger message
  review = flow:task "Review" loop standard
  late = flow:event "2 days" on review trigger timer interrupting false
  done = flow:end "Done"
  deal = flow:exchange "Deal" party buyer party seller initiator buyer
  review -> paid "rework" condition "missing items"
  review -> done default true
}
```

`team-flows` is the manifest example in [Facts in the manifest](../libraries/facts.md).

## A fact's type

| A fact's type | Written as                                 | Example                     |
| ------------- | ------------------------------------------ | --------------------------- |
| values        | one of the words the kind lists            | `trigger message`           |
| `bool`        | `true` or `false`                          | `interrupting false`        |
| `text`        | a text in quotes                           | `condition "missing items"` |
| `element`     | an element, named as a line's end names it | `initiator buyer`           |
| `elements`    | one element per clause; the clause repeats | `party buyer party seller`  |

The kind's manifest says which facts it has, and of which type
([Facts in the manifest](../libraries/facts.md)). A fact that is not set has the kind's default, if
the manifest gives one.

## Which facts an element or a line has

| Declared                                      | Its facts                                                          |
| --------------------------------------------- | ------------------------------------------------------------------ |
| An element of a library kind                  | The kind's                                                         |
| An element of a kind built on a library kind  | That library kind's too                                            |
| A line of a library kind, `-[flow:message]->` | The kind's                                                         |
| A line with no kind, `->` or `<->`            | The line facts of the library its source element's kind comes from |

A kind built on a library kind is a declared kind, or a library shape that draws a kind. A line
with no kind takes the facts in the manifest's `plainRelationship`, so `review -> done default true`
says the flow is the default one.

## Where a fact is written

Clauses may go on lines of their own indented under the declaration's head, several to a line
(`party buyer party seller`). A fact keeps its place when it is edited, and the printer writes
facts after `on` and before tags and `in`.

A line that is not indented is a statement of its own: `b person` there is a declaration missing
its `=`, and the error says so. Indented, `b person` is a fact. When the kind's facts are known and
none is close to `b`, it too is reported as a declaration missing its `=`.

### Before `in`, and before a line's ends

A fact whose value is a word or a name goes before an `in` on the same line, whose list of groups
would take its words as groups: `a = er:attribute "a" key true in g`. A text fact ends the list,
as a compartment's line does.

On a line, a fact goes on the head or on a line indented under it. It does not go after `source`
or `target`, whose facts run to the end of their line.

| Written                                  | The error                                                                                                        |
| ---------------------------------------- | ---------------------------------------------------------------------------------------------------------------- |
| A word or a name fact after `in`         | `` `key` is a fact of er:attribute: write it before `in` ``                                                      |
| A line's fact after `source` or `target` | `` `identifying` is a fact of the line: write it before `source`, or on a line indented under the line's head `` |

An edit that adds a fact puts it before the `in`, and completion offers no fact after `in`.

## A text fact or a compartment's line

A text fact reads like a compartment's line (`alternate "AK1"`). On an element, the first row that
fits says which of the two it is:

| The element's kind                                                  | The clause is          |
| ------------------------------------------------------------------- | ---------------------- |
| Declares a fact of that name                                        | The fact               |
| Has that compartment, its own or one of a library's the host passed | The compartment's line |
| Declares facts                                                      | A fact                 |

By the last row, a misspelt `alternat "AK1"` is a warning that asks `did you mean alternate?` and
lists the kind's compartments too. A kind of a library the parser was not given (a binding that
parses without its host's libraries) keeps the compartment's line.

A line has no compartments, so there the clause is a fact. The exception is a word that is a
compartment's and not a fact of the line, which is the error that says compartments belong to
elements.

A library never gives a kind a fact and a compartment of one name, counting the kinds it is built
on. A document's kind that declares a compartment named as a fact of its base is a warning.

## What is reported

| Written                                               | Reported                                            |
| ----------------------------------------------------- | --------------------------------------------------- |
| A fact the kind does not declare                      | A warning that lists the kind's facts               |
| A value the fact does not take                        | A warning that lists the values it takes            |
| A word where the fact takes a text                    | A warning that shows the text in quotes             |
| A text where the fact takes a word                    | A warning that lists the words it takes             |
| A fact that takes one value, written twice            | A warning, and the last value the kind takes counts |
| An element a fact names that is not in the model      | An error                                            |
| A fact's name at the end of its line, without a value | An error                                            |

With a warning the element still lowers. For a fact written twice, see
[A clause written twice](semantics.md#a-clause-written-twice). The facts of a library on disk are
checked by the editor, `diadraw check` and `render`, as its kinds are.

## Facts are not looks or properties

Facts are not looks: no fact may have a style key's name, an element's or a line's. A style key
written as a clause (`fill "#fde68a"`, or `fill` alone) is the error that says to write a style
rule.

A fact is written as a clause, not as a property. `prop "trigger" "timer"` on a kind of a built-in
library that declares `trigger` is a warning that shows the clause.

## A fact that names an element

An element fact names an element from the innermost scope out, as `on` does. Renaming the element
rewrites the fact, and removing it removes it from the fact.

This holds for a library on disk too where the host passes its libraries to the parser, as the
editors, the language server, MCP and the CLI do.

## In the Properties panel and in model JSON

The Properties panel shows the facts in a Facts field, one `name value` clause per line, with what
the kind declares under it. Under an element's Facts field is a pop-up for each fact of its kind
that names one element, which sets that fact's line.

| The fact               | The pop-up lists                                                                  |
| ---------------------- | --------------------------------------------------------------------------------- |
| A `c4:instance`'s `of` | The systems, containers, databases and queues: the kinds it can be an instance of |
| Any other              | The other elements                                                                |

Completion after `of` (or another such fact's name) offers the same elements.

In model JSON, an element's or a line's `facts` is a list of `{ "name", "values", "valueKind" }`.
`valueKind` is `text` or `element`, and absent for a word.
