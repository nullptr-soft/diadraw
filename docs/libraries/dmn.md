# The dmn library

`import "dmn"` gives the kinds of DMN's decision requirements diagrams: decisions, what they
need, and the requirements between them. Version 1.0.0 has 7 kinds, 4 relationship kinds and one
fragment. A decision's logic, such as a decision table, is not drawn.

```diadraw example
import "dmn"

model {
  quote = dmn:decisionservice "Quote"
  price = dmn:decision "Price" question "What does it cost?" in quote
  discount = dmn:decision "Discount" encapsulated true in quote
  customer = dmn:inputdata "Customer"
  rules = dmn:businessknowledgemodel "Discount rules"
  policy = dmn:knowledgesource "Pricing policy"
  remark = dmn:annotation "Reviewed each year"
  discount -[dmn:information]-> price
  customer -[dmn:information]-> discount
  rules -[dmn:knowledge]-> discount
  policy -[dmn:authority]-> discount
  remark -[dmn:association]-> policy
}

view requirements {
  include *
  layout direction up
}
```

## Every kind

[Every kind of the dmn library](../../assets/builtin/dmn/diadraw-library.json)

### Every kind of line

[Every kind of line of the dmn library](../../assets/builtin/dmn/diadraw-library.json#relationships)

## Kinds

| Kind                     | What it is, and its drawing                                 |
| ------------------------ | ----------------------------------------------------------- |
| `decision`               | An output worked out from its inputs: a box                 |
| `businessknowledgemodel` | Logic that decisions invoke: a box with two corners cut off |
| `decisionservice`        | Decisions invoked as one: a rounded box round those `in` it |
| `inputdata`              | Information from outside: a box with round ends             |
| `knowledgesource`        | A policy or an expert: a page with a wavy bottom edge       |
| `annotation`             | A comment: its text beside an open bracket                  |
| `group`                  | A dashed box round the elements that are `in` it            |

A decision is `in` its service and stays in the model, so it can be in several services
([Belonging to groups](../dsl/belonging-to-groups.md)).

## Facts of a decision

| Fact                | What it says                                                           |
| ------------------- | ---------------------------------------------------------------------- |
| `question "…"`      | The question that the decision answers                                 |
| `answers "…"`       | The answers that it allows, as DMN writes them                         |
| `encapsulated true` | Its service uses it only inside. Without it, the decision is an output |

A fact is written before `in`.

## Requirements

| Kind          | Drawn as                       | From and to                                    |
| ------------- | ------------------------------ | ---------------------------------------------- |
| `information` | Solid, with a filled arrowhead | An input data or a decision, to a decision     |
| `knowledge`   | Dashed, with an open arrowhead | A business knowledge model, to what invokes it |
| `authority`   | Dashed, ending in a filled dot | A knowledge source, to what it governs         |
| `association` | Dotted, without arrowheads     | An annotation, to what it is about             |

## The fragment

"Decision and its requirements" adds a decision with the input data, the business knowledge model
and the knowledge source that it requires, and the three lines to it.

## Import

The DMN import writes these kinds, with each element's id as `prop "dmn.id"`:

- A decision service's decisions are written `in` it, with `encapsulated true` on each that is not
  one of its outputs.
- A decision's logic is dropped, with a line that says so.

DiaDraw has no DMN export.

[DiaDraw's code](../guide/code.md#libraries-that-a-script-writes) says which script writes the
library.
