# BPMN diagrams

A BPMN diagram shows who does what in a process, step by step. Its symbols come from the `bpmn`
library, one kind for each.

```diadraw example
import "bpmn"

model {
  received = bpmn:start "Order received" trigger message
  check = bpmn:usertask "Check stock"
  ok = bpmn:exclusive "In stock?"
  ship = bpmn:servicetask "Ship"
  sorry = bpmn:sendtask "Apologise"
  done = bpmn:end "Done"

  received -> check
  check -> ok
  ok -> ship "yes"
  ok -> sorry "no" default true
  ship -> done
  sorry -> done
}

view process {
  include *
  layout direction right
}
```

## The symbols

| To draw                      | Write                                                                                      |
| ---------------------------- | ------------------------------------------------------------------------------------------ |
| The start and the end        | `bpmn:start "Order received"`, `bpmn:end "Done"`                                           |
| A task                       | `bpmn:task "Pack"`, or a person's `bpmn:usertask`, a program's `bpmn:servicetask` and more |
| A choice of one way          | `bpmn:exclusive "In stock?"`                                                               |
| Ways that run side by side   | `bpmn:parallel ""`, one to split and one to join                                           |
| A process inside the process | `bpmn:subprocess "Pay" { … }`                                                              |
| A document, a data store     | `bpmn:dataobject "Invoice"`, `bpmn:datastore "Orders"`                                     |
| A remark                     | `bpmn:annotation "Within a day"`                                                           |

What BPMN draws inside a symbol is a word after its name: `trigger message` on an event is an
envelope, `trigger timer` a clock, `loop parallel` on a task three bars.

[The bpmn library](../libraries/bpmn.md) has the rest of the 41 kinds and every such word.

## The lines

| To draw                          | Write                                    |
| -------------------------------- | ---------------------------------------- |
| The order of the steps           | `check -> ok`                            |
| The way taken when no other fits | `ok -> sorry "no" default true`          |
| A message to another pool        | `order -[bpmn:messageflow]-> seller`     |
| A step's document                | `invoice -[bpmn:dataassociation]-> bill` |

## Pools, lanes and boundary events

| To draw                    | Write                                                 |
| -------------------------- | ----------------------------------------------------- |
| A pool with its steps      | `shop = bpmn:pool "Web shop" { … }`                   |
| A lane                     | `sales = bpmn:lane "Sales"`, in the pool              |
| The lane that a step is in | `in sales` at the end of the step's line              |
| An event on a task's edge  | `late = bpmn:boundary "2 days" on ship trigger timer` |

With `layout direction right` the lanes lie one above the other, as BPMN tools draw them.

DiaDraw does not put an event on its task's edge by itself. For that, draw the process by hand in a
[fixed view](fixed-views.md).

## On the canvas

| To                      | Do this                                                                               |
| ----------------------- | ------------------------------------------------------------------------------------- |
| Add a symbol            | **Add shape**, then **BPMN**. The kinds are in groups such as Activities and Gateways |
| Change what a symbol is | Select it and pick another **Kind** in Properties                                     |
| Set a trigger or a loop | Select it, and write `trigger timer` in **Facts** in Properties                       |
| Connect two steps       | Drag the round handle of one onto the other                                           |

## Next

- **File ▸ Examples… ▸ BPMN** has [two processes](examples.md#bpmn) with pools and lanes.
- [Import and export](import-export.md#bpmn-dmn-and-cmmn) reads a `.bpmn` file and writes one back.
