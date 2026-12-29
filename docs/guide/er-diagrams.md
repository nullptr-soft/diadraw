# Drawing ER diagrams on the canvas

The er library (`import "er"`) gives an entity-relationship diagram its kinds: entities with
their attributes, relationships, associative entities, category sets and exclusive arcs, and the
lines `er:relates`, `er:participates` and `er:subtype` (see [libraries](../libraries.md) for what
each one means and draws). Every app lets you add them, put attributes in an entity, draw the
right line between two of them and pick each end's cardinality without typing.

## Adding entities and attributes

**Add** in the toolbar opens a panel beside the canvas with a picture of each kind: the built-in
kinds under **Basic**, then the flowchart's, then **ER** with the library's kinds grouped as the
library groups them: Entities and relationships, Attributes, and Subtypes. The search at the top of
the panel narrows it to the kinds whose name, library or group holds what you type.

Clicking one adds an element of that kind to the view on the canvas. If the document does not
use the er library yet, its `import` is written at the same time, and one Undo takes both away
(two in the web app), as for the [flowchart](flowcharts.md#adding-a-symbol) kinds.

An attribute is a row of its entity, so it goes where it belongs: with an entity (or a
relationship, or an associative entity) selected, **Attribute** in the Add panel adds the attribute
inside it. The new attribute is selected, and adding another puts it beside the first, so
clicking Attribute again and again fills in an entity's rows one after another:

```diadraw example
import "er"

model {
  entity1 = er:entity "New entity" {
    attribute1 = er:attribute "New attribute"
    attribute2 = er:attribute "New attribute"
  }
}
```

With nothing selected, or anything else, an attribute is added to the view like any other kind.
A composite attribute, one with attributes of its own, is written in the text, by moving
attribute lines inside another attribute's `{ … }`.

An attribute's key, foreign key and other facts (`key`, `foreign`, `alternate "AK1"`, …) are
written in the text, and in the inspector once the apps can edit a kind's facts.

## Lines between entities

Draw a line between two elements and it takes the line kind the er library draws between their
kinds:

- between two entities, or two associative entities, `er:relates`, a binary relationship:
  `customer -[er:relates]-> order`;
- between two attributes, `er:relates` too, a foreign key drawn row to row;
- between an entity and a relationship (or an associative entity), `er:participates`, written
  from the entity whichever way you drew it: `student -[er:participates]-> enrolment`.

Any other line stays a plain line (`->`), and `er:subtype` is picked in the line's inspector, in
its **Kind** field. The library says which kinds each line kind joins (its manifest's
`connects`), so a library of your own can do the same.

## Cardinality at each end

Select a line and the inspector's **Source multiplicity** and **Target multiplicity** fields
offer what the line's kind draws: for `er:relates` and `er:participates`, `1` (exactly one),
`0..1` (zero or one), `1..*` (one or more), `0..*` (zero or more), and `*`, `N` and `M` (many),
each drawn as its crow's foot. On Linux, macOS and Windows they are lists beside the field, and
in the web app suggestions under it. You can still type any other multiplicity (`2..5`), which is
written at the end as text:

```
customer -[er:relates]-> order
  source multiplicity "1"
  target multiplicity "0..*"
```

A line of another kind offers no list; its multiplicities are typed.

## Category sets and exclusive arcs

**Category set** and **Exclusive arc** in the Add panel add a set or an arc. What it draws comes from
the subtype or relationship lines that are its members, which are written in the text for now.
