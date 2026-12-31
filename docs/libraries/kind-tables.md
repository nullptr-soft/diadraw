# Tables, rows, category sets and arcs

Four base shapes draw a kind's elements from what is inside them, or from their lines. The `er`
library uses all four.

| A kind on the base shape | Is drawn as                                                       | In the `er` library                     |
| ------------------------ | ----------------------------------------------------------------- | --------------------------------------- |
| `table`                  | A table: its name in a header, and its children as rows           | `entity`, `relationship`, `associative` |
| `row`                    | A row of a table                                                  | `attribute`                             |
| `category`               | A circle between the element its lines share and their other ends | `category`                              |
| `arc`                    | An arc across its lines, near the element they share              | `arc`                                   |

## Tables

A kind on `table` draws an element as a table when all its children are drawn as `row`s. The name
goes in a header, and each child under it as a row. The layout does not place a row as a box of
its own.

| What the table holds                | How it is drawn                        |
| ----------------------------------- | -------------------------------------- |
| Rows, and ports on the table itself | As a table: such a port does not count |
| Any other child, or a port on a row | As an ordinary container               |

## Rows

A kind on `row` is such a row: its name on one line, its classifiers on the right, and a column
for its marks.

- A row's own children are rows of the same table, set in.
- A line written to a row leaves the table from that row's side, also when the line is drawn as
  connectors.

### Marks

`marks` says what a row shows for a fact it states.

| The mark                                   | A row that states | Shows                   |
| ------------------------------------------ | ----------------- | ----------------------- |
| `"key": { "text": "PK" }`                  | `key`             | `PK`                    |
| `"alternate": {}`, a mark without a `text` | `alternate "AK1"` | The fact's value, `AK1` |

A notation can put a table's key rows first, above a line: see `keyArea` in
[What only a notation draws](notation-drawings.md#the-key-area-of-idef1x).

### No compartments

Neither a table nor a row takes compartment lines. A table's rows, and the rows set in under a
row, are elements inside it. So a compartment on such a kind is a warning, and a line in one is
an error.

## Category sets

A kind on `category` is drawn from the lines `in` its elements, as a circle between the element
they share and their other ends: see
[Category sets and exclusive arcs](../dsl/category-sets-and-exclusive-arcs.md).

The circle takes its marks from the facts the kind declares, as written or by their defaults:

| The fact                   | What the circle shows |
| -------------------------- | --------------------- |
| `overlap` is `overlapping` | `o`                   |
| `overlap` is anything else | `d`                   |
| `complete` is `true`       | A double stem         |

A kind that declares neither fact draws `d` and a single stem.

## Exclusive arcs

A kind on `arc` is drawn across its lines, near the element they share, and takes no room in the
layout.
