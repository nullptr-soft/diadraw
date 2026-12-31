# The cmmn library

`import "cmmn"` gives the kinds of CMMN 1.1's case models. What CMMN draws as a decorator is a
fact that the plan item states: `required true`, `manual true`. Version 1.0.0 has 16 kinds, 3
relationship kinds and one fragment.

```diadraw example
import "cmmn"

model {
  claim = cmmn:caseplan "Claim" {
    review = cmmn:humantask "Review claim"
    call = cmmn:humantask "Call the customer" discretionary true blocking false
    pay = cmmn:processtask "Pay claim" required true manual true
    closed = cmmn:milestone "Claim closed"
    form = cmmn:casefileitem "Claim form"
  }
  claim.review -[cmmn:planning]-> claim.call
}

view case {
  include *
  layout direction right
}
```

## Every kind

[Every kind of the cmmn library](../../assets/builtin/cmmn/diadraw-library.json)

### Every kind of line

[Every kind of line of the cmmn library](../../assets/builtin/cmmn/diadraw-library.json#relationships)

## Kinds

| Kind                              | Drawn as                                     |
| --------------------------------- | -------------------------------------------- |
| `caseplan`                        | A box with the case's name on a tab above it |
| `stage`                           | A box with its corners cut off               |
| `planfragment`                    | A dashed rounded box                         |
| `task`                            | A rounded box                                |
| `milestone`                       | A box with round ends                        |
| `eventlistener`                   | A double circle                              |
| `casefileitem`                    | A page with a folded corner                  |
| `entrycriterion`, `exitcriterion` | A hollow diamond and a filled diamond        |
| `annotation`                      | Its text beside an open bracket              |

Six more kinds are built on `task` or on `eventlistener`, each with a mark of its own:

| Kind                 | Drawn as                                                  |
| -------------------- | --------------------------------------------------------- |
| `humantask`          | A task with a person, or with a hand for `blocking false` |
| `processtask`        | A task with a chevron                                     |
| `casetask`           | A task with a folder                                      |
| `decisiontask`       | A task with a table                                       |
| `timereventlistener` | An event listener with a clock                            |
| `usereventlistener`  | An event listener with a person                           |

A criterion is written `on` the plan item that it guards. That says what it belongs to, and the
view still places it ([Attached elements](../dsl/attached-elements.md)).

## Facts

| Fact            | Stated by                      | Drawn as             |
| --------------- | ------------------------------ | -------------------- |
| `discretionary` | A task or a stage              | A dashed outline     |
| `required`      | A task, a stage or a milestone | `!`                  |
| `repetition`    | A task, a stage or a milestone | `#`                  |
| `manual`        | A task or a stage              | A play triangle      |
| `autocomplete`  | A stage or the case plan       | Not drawn yet        |
| `blocking`      | A human task                   | `false` draws a hand |
| `condition "…"` | A criterion                    | Not drawn            |

A task here is `task` or a kind built on it. A task and a milestone draw their decorators. A
stage and the case plan do not draw theirs yet, so `required`, `repetition` and `manual` show
nothing on a stage.

## Lines

| Kind          | Drawn as    | From and to                                                   |
| ------------- | ----------- | ------------------------------------------------------------- |
| `onpart`      | Dash-dotted | A plan item or a case file item, to the criterion it triggers |
| `planning`    | Dashed      | A human task, to a discretionary item that it offers          |
| `association` | Dotted      | An annotation, to what it is about                            |

None has an arrowhead. An `onpart` states the `event` that it listens for. Here paying starts
once the review completes:

```
reviewed = cmmn:entrycriterion on pay
review -[cmmn:onpart]-> reviewed event complete
```

`event` takes CMMN's standard events: `complete`, `occur`, `start`, `terminate` and 19 others.

## The fragment

"Task started by another" adds two human tasks. The second has an entry criterion, which the
first one triggers when it completes.

## Import

The CMMN import writes these kinds, with each element's id as `prop "cmmn.id"`:

- A decorator is written as its fact, such as `blocking false`.
- A sentry's criterion is written `on` its plan item, and each of its on parts as an `onpart` line
  with its `event`.

DiaDraw has no CMMN export.

[DiaDraw's code](../guide/code.md#libraries-that-a-script-writes) says which script writes the
library.
