# The er library

`import "er"` gives entity-relationship kinds: `customer = er:entity "Customer"`. An entity is
drawn as a table of its attributes, and a line between two entities in crow's foot notation. A
view can pick Chen's, IDEF1X's or Barker's notation instead.

```diadraw example
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute classifier "uuid" key true
    email = er:attribute classifier "text" alternate "AK1"
  }
  purchase = er:entity "Order" {
    number = er:attribute key true
    customerId = er:attribute "customer_id" foreign true
  }
  line = er:entity "Order line" {
    position = er:attribute partial true
    quantity = er:attribute
  }

  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
  purchase -[er:relates]-> line "contains" identifying true
    source multiplicity "1"
    target multiplicity "1..*"
}

view orders {
  include *
  layout direction right
}
```

[Drawing ER diagrams on the canvas](../guide/er-diagrams.md) shows how to draw one in the app.

## Every kind

[Every kind of the er library](../../assets/builtin/er/diadraw-library.json)

### Every kind of line

The marks at a line's ends come from its [multiplicity lines](#each-ends-multiplicity), as on
`er:relates` here. `er:participates` takes them too.

[Every kind of line of the er library](../../assets/builtin/er/diadraw-library.json#relationships)

## Kinds

| Kind              | What it is                                                                 | Drawn as              |
| ----------------- | -------------------------------------------------------------------------- | --------------------- |
| `er:entity`       | An entity                                                                  | A table               |
| `er:attribute`    | An attribute of the element it is written in                               | A row of that table   |
| `er:relationship` | A relationship with attributes of its own, or among three or more entities | A table               |
| `er:associative`  | A relationship that is also an entity, with relationships of its own       | A table               |
| `er:category`     | A set of subtypes                                                          | A circle on its lines |
| `er:arc`          | A choice: one of its lines holds for each instance                         | An arc on its lines   |

- An attribute's type is its classifier: `classifier "uuid"`.
- A composite attribute has its parts inside it, as attributes.
- Attributes are elements, so an `attribute "…"` line on an entity is an error: the kinds declare
  no compartments.

`er:category` and `er:arc` hold lines rather than elements. A category set can state `complete true`
and `overlap overlapping`.
[Category sets and exclusive arcs](../dsl/category-sets-and-exclusive-arcs.md) shows both.

## An attribute's facts

| Fact               | The attribute                      | Its row                         |
| ------------------ | ---------------------------------- | ------------------------------- |
| `key true`         | Is part of the primary key         | `PK` before an underlined name  |
| `partial true`     | Is part of a weak entity's key     | `PK` before an underlined name  |
| `foreign true`     | Comes from another entity's key    | `FK` before the name            |
| `alternate "AK1"`  | Is part of the alternate key `AK1` | The fact's text before the name |
| `multivalued true` | Holds several values               | No mark                         |
| `derived true`     | Is worked out from others          | No mark                         |
| `optional true`    | May have no value                  | No mark                         |

An attribute can be in several alternate keys: `alternate "AK1, AK2"`. The facts with no mark show
in [other notations](#other-notations).

## Lines

| Kind              | From                      | To                                           |
| ----------------- | ------------------------- | -------------------------------------------- |
| `er:relates`      | An entity                 | Another entity                               |
| `er:participates` | An entity that takes part | A relationship or an associative entity      |
| `er:subtype`      | A subtype                 | Its supertype, usually `in` an `er:category` |

`er:relates` also joins two attributes, for a foreign key drawn row to row. A line that ends on an
attribute leaves the table straight from that row.

### Each end's multiplicity

An end's multiplicity says how many of that end's element there are for one of the other end. In the
example a customer has `"0..*"` orders, and an order has `"1"` customer.

| Multiplicity  | Means                         | Drawn as                 |
| ------------- | ----------------------------- | ------------------------ |
| `"1"`         | Exactly one                   | Two bars                 |
| `"0..1"`      | Zero or one                   | A ring and a bar         |
| `"1..*"`      | One or more                   | A bar and a crow's foot  |
| `"0..*"`      | Zero or more                  | A ring and a crow's foot |
| `"*"`         | Many, with the least unstated | A crow's foot            |
| `"N"`, `"M"`  | The same, as Chen writes it   | A crow's foot            |
| Any other one | What it says                  | The text at the end      |

### Identifying relationships

An `er:relates` line is dashed. With `identifying true` it is solid, and the entity it ends on is
**weak**: it is known only through the other one, as an order line is through its order.

`er:relationship` has the fact `identifying` too.

## Other notations

A view draws the same model in another notation with `notation er:chen`, `notation er:idef1x` or
`notation er:barker`. [What only a notation draws](notation-drawings.md) has a drawn example of
each.

### Chen's

| The model has                   | Drawn as                                        |
| ------------------------------- | ----------------------------------------------- |
| An entity                       | A box, double when weak                         |
| An attribute                    | An oval joined to its owner                     |
| `key` or `partial`              | An underlined name                              |
| `multivalued`                   | A double oval                                   |
| `derived`                       | A dashed oval                                   |
| An `er:relationship`            | A diamond, double when `identifying`            |
| An `er:relates` line            | The same diamond between the two entities       |
| The end of an `er:relates` line | `1` or `N`; `"M"`, `"2..5"` or `"7"` as written |
| A category set                  | A circle, as in crow's foot                     |

An `er:participates` line has the same text at the entity's end: `1`, `N` or as written. Its other
end says how often the entity takes part:

| Multiplicity at the relationship | Drawn as                            |
| -------------------------------- | ----------------------------------- |
| `"1..*"`                         | A double line: every entity does    |
| `"0..*"`, `"*"` or none          | A plain line                        |
| Any other, such as `"0..1"`      | A `(min,max)` pair, such as `(0,1)` |

### IDEF1X's

| The model has             | Drawn as                                  |
| ------------------------- | ----------------------------------------- |
| An entity                 | A table, with rounded corners when weak   |
| `key`                     | The attribute's row above a line, no `PK` |
| `partial`                 | No mark, and the row stays below the line |
| `foreign` and `alternate` | `FK`, and the alternate key's text        |
| `er:relates`              | A dashed line, solid when `identifying`   |

Only an `er:entity` has the line below its key, and only `er:relates` has dots: `er:participates`
keeps its crow's feet.

A dot at a line's end says that there can be several, or marks the target:

| Multiplicity                  | At the target  | At the source    |
| ----------------------------- | -------------- | ---------------- |
| `"1"`                         | A dot with `1` | No mark          |
| `"0..1"`                      | A dot with `Z` | A hollow diamond |
| `"1..*"`                      | A dot with `P` | A dot with `P`   |
| `"0..*"`, `"*"`, `"N"`, `"M"` | A dot          | A dot            |

### Barker's

| The model has              | Drawn as                                              |
| -------------------------- | ----------------------------------------------------- |
| An entity                  | A table with rounded corners                          |
| `key` or `partial`         | `#` before the name                                   |
| `optional`                 | `o` before the name                                   |
| `foreign` and `alternate`  | No mark                                               |
| `er:relates`               | A solid line                                          |
| An end that can be many    | A crow's foot with no bar or ring                     |
| An end that is at most one | No mark                                               |
| `er:subtype`               | The subtype inside its supertype, and no category set |

A supertype with attributes of its own keeps its table, its subtypes' lines and the set.
[Barker subtypes that stay lines](../dsl/notations.md#barker-subtypes-that-stay-lines) has the
other cases.

## What the importers write

### Mermaid

An `erDiagram` becomes the library's kinds:

| In Mermaid                         | Written as                                                                    |
| ---------------------------------- | ----------------------------------------------------------------------------- |
| `CUSTOMER`                         | An `er:entity`                                                                |
| `string email UK "for sign-in"`    | An `er:attribute`, with the type as classifier and the comment as description |
| `PK` and `FK`                      | `key true` and `foreign true`                                                 |
| `UK`                               | `alternate "AK1"`, then `"AK2"` for the entity's next one                     |
| `CUSTOMER \|\|--o{ ORDER : places` | An `er:relates` line with both multiplicities                                 |
| A solid line, `--`                 | `identifying true`                                                            |

### draw.io

The draw.io importer reads crow's foot, Chen and EER pages, and Barker's nested subtypes, as these
kinds. [ER diagrams and draw.io](er-drawio.md) says how it reads each shape, and what the export
writes back.
