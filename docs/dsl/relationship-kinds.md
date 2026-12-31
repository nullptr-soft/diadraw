# Relationship kinds

A relationship's kind says what the line means, and the kind draws it. It is written in the
`-[kind]->`:

```
import "uml"

kind weak = relationship { dashed true dashPattern "2 3" }
kind ping = async { stroke "#7c3aed" }

model {
  book -[uml:inherits]-> item
  library -[uml:composes]-> item "catalogue"
  orders ->> billing "order placed"      // -[async]->
  cache -[weak]-> store
  a <-[ping]-> b                         // both ends
}

style relationship uml:inherits { stroke "#999999" }
```

## Writing the kind

| Written          | What it is                                                    |
| ---------------- | ------------------------------------------------------------- |
| `a ->> b`        | The built-in kind `async`, drawn dashed                       |
| `a -[kind]-> b`  | Any kind: `async`, a declared one or a library's `alias:kind` |
| `a <-[kind]-> b` | The kind, with arrowheads at both ends                        |

A kind whose direction is a fact takes no `<-`. An association to both ends is
`-[bpmn:association]-> … towards both`, and `<-[bpmn:association]->` warns.

`print` writes `->>` for `async`, `-[kind]->` for other kinds and `->` without one. Tags stay free
labels: they no longer stand in for what a line means.

## Kinds from libraries

| Library     | Relationship kinds                                                                                                                                                                                                                                                                                               |
| ----------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `uml`       | `associates`, `connects`, `inherits`, `realizes`, `substitutes`, `binds`, `composes`, `aggregates`, `depends`, `requires`, `provides`, `imports`, `merges`, `applies`, `deploys`, `manifests`, `flows`, `extension`, `extends`, `includes`, `annotates`, `transition`, `controlflow`, `objectflow`, `interrupts` |
| `bpmn`      | `messageflow`, `association`, `dataassociation`, `conversationlink`                                                                                                                                                                                                                                              |
| `flowchart` | `transport`, `link`, `deferred`, `jump`, `annotates`                                                                                                                                                                                                                                                             |

Libraries declare their own in their manifest's `relationships` (see
[Relationship kinds in the manifest](../libraries/relationships.md)).

### Keywords on UML lines

The uml library's keyword dependencies write their keyword on the line:

| Written                                | What it draws                                                 |
| -------------------------------------- | ------------------------------------------------------------- |
| `-[uml:imports]->`                     | «import»                                                      |
| `-[uml:includes]->`                    | «include»                                                     |
| `-[uml:deploys]->`                     | «deploy»                                                      |
| `-[uml:merges]-> classifier "deep"`    | «merge, deep»: a `classifier` on the line follows the keyword |
| `-[uml:depends]-> classifier "access"` | «access», a private import                                    |

A keyword of another kind is written as a `uml:depends` with that classifier, as the private
import is. An interrupting edge, `uml:interrupts`, has a lightning bolt across its middle.

## Kinds of your own

`kind name = relationship { … }` declares a relationship kind of its own. `kind name = async`,
`= uml:depends` or `= weak` builds on another.

- The keys are a relationship style block's, drawn over the base's drawing.
- A relationship kind has no `shape`.

## Style blocks for a kind

A style block for a relationship kind starts with `relationship`:
`style relationship uml:inherits { … }`.

- A kind's block reaches the kinds built on it. `style relationship async` restyles `ping` too,
  under `ping`'s own block.
- A line's name stays a bare selector: `style calls { … }`.

## Warnings and errors

| Written                                                                   | What happens                                                         |
| ------------------------------------------------------------------------- | -------------------------------------------------------------------- |
| The bare `style async { … }`                                              | An error that shows the spelling with `relationship`                 |
| A style block for a library's relationship kind the library does not have | A warning that names the closest one                                 |
| An unknown kind in an arrow                                               | A warning                                                            |
| An element kind in an arrow                                               | A warning                                                            |
| A relationship kind on an element                                         | A warning                                                            |
| A library's relationship kind that its library does not have, in an arrow | A warning                                                            |
| A library's element kind that its library does not have                   | A warning where it is written, with the closest kind the library has |

[Element kinds from libraries](library-element-kinds.md) has more on
that last row.
