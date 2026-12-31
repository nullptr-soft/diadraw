# Drawing ER diagrams on the canvas

The er library gives an entity-relationship diagram its kinds: entities with their attributes,
relationships, associative entities, category sets and exclusive arcs. In the web app and in the
desktop app you add them, put attributes into an entity, draw the right line between two of them
and pick each end's cardinality, all without typing.

```diadraw example
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id" key true
    name = er:attribute "name"
  }
  purchase = er:entity "Order" {
    number = er:attribute "number" key true
    customer_id = er:attribute "customer_id" foreign true
  }
  product = er:entity "Product"
  item = er:associative "Order line" {
    quantity = er:attribute "quantity"
  }
  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
  purchase -[er:participates]-> item
    source multiplicity "1"
    target multiplicity "1..*"
  product -[er:participates]-> item
}

view main {
  include *
}
```

| To                       | Do this                                             | What is written                             |
| ------------------------ | --------------------------------------------------- | ------------------------------------------- |
| Add an entity            | Choose **Entity** in **Add shape**, under **ER**    | `entity1 = er:entity "New entity"`          |
| Add an attribute         | Select the entity, then choose **Attribute** there  | `attribute1 = er:attribute "New attribute"` |
| Relate two entities      | Draw a line between them                            | `customer -[er:relates]-> purchase`         |
| Set an end's cardinality | Pick it under **Ends**, in the line's Properties    | `target multiplicity "0..*"`                |
| Mark a key               | Write `key true` in the attribute's **Facts** field | `id = er:attribute "id" key true`           |

[The er library](../libraries/er.md) says what each kind means and draws.

## Adding entities and attributes

**Add shape** lists the library under **ER**, in three groups.
[Adding a symbol](flowcharts.md#adding-a-symbol) describes the list itself.

| Group                      | Its kinds                                |
| -------------------------- | ---------------------------------------- |
| Entities and relationships | Entity, Relationship, Associative entity |
| Attributes                 | Attribute                                |
| Subtypes                   | Category set, Exclusive arc              |

Click one to add it. The first one brings `import "er"` with it, and Undo takes the two away in two
steps.

### Where an attribute goes

An attribute is a row of its entity, so **Attribute** adds it where it belongs:

| What is selected                                   | Where the new attribute goes        |
| -------------------------------------------------- | ----------------------------------- |
| An entity, a relationship or an associative entity | Inside it                           |
| An attribute                                       | Beside it, in the same entity       |
| Nothing, or anything else                          | Into the model, like any other kind |

The new attribute is selected. So choosing Attribute again and again fills in an entity's rows, one
after another:

```
customer = er:entity "Customer" {
  attribute1 = er:attribute "New attribute"
  attribute2 = er:attribute "New attribute"
}
```

To change the order of the rows, select one and press Alt+↑ or Alt+↓ (⌥↑ and ⌥↓ on a Mac), or
choose **Move up** or **Move down** in **Edit › Order**.

### Composite attributes

A composite attribute has attributes of its own, set in under it:

```
customer = er:entity "Customer" {
  id = er:attribute "id" key true
  address = er:attribute "address" {
    street = er:attribute "street"
    city = er:attribute "city"
  }
}
```

Put the attributes in rows below it, select the first of them and choose **Edit › Order › Move into
the row above**, then the next one. **Move out of its row** puts an attribute back in the table,
after the row it was in. Both are in the canvas menu too.

The id of an attribute that moves follows, `customer.street` becoming `customer.address.street`,
with everything in the document that names it.

### Keys and other facts

Whether an attribute is a key or a foreign key is a fact of it. Select the attribute and write the
fact in **Facts**, under **Advanced** in [Properties](panels.md#the-properties-panel), one to a
line:

| In Facts          | What is written                                         | How the row is drawn     |
| ----------------- | ------------------------------------------------------- | ------------------------ |
| `key true`        | `id = er:attribute "id" key true`                       | Underlined, after **PK** |
| `foreign true`    | `customer_id = er:attribute "customer_id" foreign true` | After **FK**             |
| `alternate "AK1"` | `email = er:attribute "email" alternate "AK1"`          | After **AK1**            |

The field names the facts the kind has. For an attribute they are `key`, `partial`, `alternate`,
`foreign`, `multivalued`, `derived` and `optional`.

## Lines between entities

Draw a line between two elements, and it takes the line kind the library draws between their
kinds:

| Between                                               | The line becomes                                 |
| ----------------------------------------------------- | ------------------------------------------------ |
| Two entities, or two associative entities             | `er:relates`, a binary relationship              |
| Two attributes                                        | `er:relates` too, a foreign key drawn row to row |
| An entity and a relationship or an associative entity | `er:participates`                                |
| Anything else                                         | A plain line (`->`)                              |

```
customer -[er:relates]-> purchase
purchase.customer_id -[er:relates]-> customer.id
student -[er:participates]-> enrolment
```

An `er:participates` line is written from the entity, whichever way you drew it.

For a subtype, select the line and type or pick `er:subtype` in **Kind**, under **Advanced** in its
Properties.

A library says which kinds each of its line kinds joins, in its manifest's `connects`, so a library
of your own can do the same
([Relationship kinds in the manifest](../libraries/relationships.md#lines-drawn-on-the-canvas)).

## Cardinality at each end

Select a line and open **Ends** in Properties. **Source multiplicity** and **Target multiplicity**
offer what the line's kind draws. For `er:relates` and `er:participates` that is:

| Multiplicity  | Means        |
| ------------- | ------------ |
| `1`           | Exactly one  |
| `0..1`        | Zero or one  |
| `1..*`        | One or more  |
| `0..*`        | Zero or more |
| `*`, `N`, `M` | Many         |

Each is drawn as its crow's foot:

```
customer -[er:relates]-> purchase
  source multiplicity "1"
  target multiplicity "0..*"
```

You can type any other multiplicity, such as `2..5`. It is drawn at the end as text. A line of
another kind offers no list, and its multiplicities are typed.

## Category sets and exclusive arcs

**Category set** and **Exclusive arc** in Add shape add a set or an arc. What it draws comes from
the lines that are its members: subtype lines for a set, relationship lines for an arc.

To make a line a member, select it and write the set's or the arc's name in **In groups**, under
**Advanced** in its Properties:

```
byKind = er:category "kind"
individual -[er:subtype]-> customer in byKind
company -[er:subtype]-> customer in byKind
```

[Category sets and exclusive arcs](../dsl/category-sets-and-exclusive-arcs.md)
says how each one is drawn.
