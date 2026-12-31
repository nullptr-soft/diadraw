# Notations in the manifest

Some diagrams are drawn several ways from the same model: an ER model with crow's feet, the Chen
way or in IDEF1X. A library draws its kinds its own way, with its `kinds` and `relationships`. It
can declare other ways under `notations`, and a view picks one with `notation alias:id`
([Notations](../dsl/notations.md)).

```json
"kinds": {
  "attribute": { "label": "Attribute", "base": "rect" }
},
"relationships": {
  "relates": {
    "style": { "endArrow": "none" },
    "endArrows": { "1": { "arrow": "ERmandOne" }, "0..*": { "arrow": "ERzeroToMany" } }
  }
},
"notations": {
  "chen": {
    "label": "Chen",
    "description": "Attributes as ovals, multiplicities as text",
    "kinds": { "attribute": { "base": "ellipse", "width": 90, "height": 40 } },
    "relationships": { "relates": { "endArrows": {} } }
  }
}
```

In a view with this notation an attribute is an oval, and a line's multiplicities are written as
text. A view without it draws a box and crow's feet.

The `er` library declares three notations. Here is one model in the library's own drawing, and
under it in `er:chen`:

```diadraw example
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id" key true
    name = er:attribute "name"
  }
  purchase = er:entity "Order" {
    number = er:attribute "number" key true
  }
  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
}

view crow {
  include *
}

view chen {
  include *
  notation er:chen
}
```

```diadraw render view=chen
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id" key true
    name = er:attribute "name"
  }
  purchase = er:entity "Order" {
    number = er:attribute "number" key true
  }
  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
}

view crow {
  include *
}

view chen {
  include *
  notation er:chen
}
```

## The keys of a notation

| Key                    | What it holds                                                                 |
| ---------------------- | ----------------------------------------------------------------------------- |
| `label`, `description` | The notation's name and a line about it, where an editor offers the notations |
| `kinds`                | An entry for each kind of the library that the notation draws another way     |
| `relationships`        | An entry for each relationship kind that it draws another way                 |

An entry takes two groups of keys:

| In an entry for                         | Keys                                                                                                                                  |
| --------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| A kind, for its look                    | `shape`, `base`, `fill`, `stroke`, `fontColor`, `style`, `width`, `height`, `drawing`, `hideName`, `kindLabel`, `marks`, `factStyles` |
| A kind, in a notation only              | `keyArea`, `attached`, `hidden`, `listed`                                                                                             |
| A relationship kind, for its look       | `style`, `endArrows`, `sourceArrows`, `factStyles`                                                                                    |
| A relationship kind, in a notation only | `participation`, `node`, `nest`                                                                                                       |

A key for a look means what it means in a kind ([Kinds in the manifest](kinds.md)) or in a
relationship kind ([Relationship kinds in the manifest](relationships.md)). The other seven are
a notation's alone: [What only a notation draws](notation-drawings.md).

## A notation writes only what differs

An entry is laid over the kind's own drawing:

| In the notation                               | Is drawn with                                             |
| --------------------------------------------- | --------------------------------------------------------- |
| A key that the entry gives                    | The entry's value, in place of the kind's whole value     |
| A `style` key that the entry gives            | The entry's value, and the kind's other `style` keys stay |
| A key that the entry leaves out               | The kind's own value                                      |
| A kind with no entry                          | Its own drawing                                           |
| A kind built on a kind with an entry (`kind`) | What it takes from that kind, as the entry draws it       |

An empty value replaces the kind's too. The `er` library's `chen` gives an attribute
`"marks": {}`, so an attribute shows no marks. With `"endArrows": {}` no multiplicity draws an
arrowhead, so each end's multiplicity is written as text.

A key cannot be `null`: leave it out to keep the kind's own value.

## What a notation cannot change

A notation draws the library's own kinds and relationship kinds only, and changes nothing about
what a kind is. Style rules and `include` pick a kind's elements as before.

These keys stay the kind's, and each is an error in a notation's entry:

| In the entry for    | Keys that stay the kind's                                                                                                                       |
| ------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------- |
| A kind              | `label`, `description`, `category`, `keywords`, `stereotype`, `kind`, `facts`, `compartments`, `closed`, `canContain`, `abstract`, `on`, `owns` |
| A relationship kind | `label`, `description`, `ends`, `facts`, `targetFacts`, `participationEnd`, `twoWay`, `row`                                                     |

```text
team-model: error: notations.chen.kinds.attribute.label: `label` belongs to the kind, not a notation
```

## The model stays as written

A notation changes the drawing, not the model:

- The document, the outline and the Properties panel keep the model's elements and lines.
- What only the notation draws, such as a Chen diamond, has an id starting with `~`, which no
  document can write. The canvas does not move it.
- A view's layout is the layout of its drawing, so a view is laid out again when another notation
  is picked.

## What lib build reports

`lib build` and the core check an entry with the kind it is laid over, by the rules for a kind:
the same keys and types.

| In a notation                                                        | Reported as                           |
| -------------------------------------------------------------------- | ------------------------------------- |
| A name that is not an identifier, such as `my-way`                   | An error                              |
| An entry for a kind or a relationship kind that is not the library's | An error                              |
| A key that stays the kind's, or a key set to `null`                  | An error                              |
| Any other key in a relationship kind's entry, such as `connects`     | An error that lists the keys it takes |
| Any other key in a kind's entry                                      | Nothing                               |
| A key of the notation itself that is not one of its four             | A warning                             |
| A mark or a fact's look for a fact that the kind's `facts` leave out | A warning                             |
| `marks` in the entry for a kind that is not drawn as a row           | A warning                             |

A kind with no `facts` gets no warning for a fact. Neither does a fact that a line gives its
target ([What only a notation draws](notation-drawings.md#a-fact-that-a-line-gives-its-target)).

The checks of the seven keys that only a notation takes are in
[What only a notation draws](notation-drawings.md).
