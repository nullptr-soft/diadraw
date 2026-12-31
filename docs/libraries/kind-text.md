# A kind's name, label and compartments

Four keys of a kind say what text its elements show.

| Key               | What it does                                                        |
| ----------------- | ------------------------------------------------------------------- |
| `hideName: true`  | Draws its elements without a name, unless one is written            |
| `kindLabel: true` | Draws the kind's `label` under its elements' names                  |
| `stereotype`      | Labels a boundary of the kind, or stands over the name as a keyword |
| `compartments`    | Lists the compartments its elements draw                            |

## No name

`hideName: true` draws its elements without a name unless one is written. A `uml` initial node is
`begin = uml:initial`, and `begin = uml:initial "Start"` shows Start.

## The kind's label under the name

`kindLabel: true` draws the kind's `label` in the classifier line under its elements' names,
before their classifiers. So `db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"` draws Orders
over `[Cloud SQL: PostgreSQL 15]`.

An element whose name is not written (`db = gcp:cloudsql`), or is the label, draws the label
once, as its name.

### Which label is drawn, and who can turn it off

| For                                | The label                                                                   |
| ---------------------------------- | --------------------------------------------------------------------------- |
| A kind of the library built on it  | Its own label, unless it sets `kindLabel: false`                            |
| A document's kind built on it      | The library kind's label                                                    |
| A notation                         | On or off for its drawing, as the notation says                             |
| The elements a style block reaches | On or off with all the kind's text: `style gcp:cloudsql { kindText false }` |

[Kind text](../dsl/element-style-keys.md#kind-text) explains `kindText`.

### What the label replaces

The label takes the place of the kind's `stereotype` beside a boundary's written name. A box with
compartment lines draws no label: it says its classifiers as a class does.

`lib build` warns about a kind that draws its label in three cases:

- It has a stereotype, its own or its direct base's.
- It has compartments, its own or those it is built on.
- It has no `label` of its own, so its id would be drawn, capitalised.

It warns the same about a kind that draws its label only in a notation, which turns it on for the
kind or for one it is built on.

## Stereotype

| The kind                  | How its `stereotype` is drawn                                                 |
| ------------------------- | ----------------------------------------------------------------------------- |
| A kind of another library | An element that has children draws as a boundary labelled `Name [stereotype]` |
| A `uml` kind              | As its keyword, `«device»` over the name, with or without children            |

## Compartments

`compartments` lists the compartments its elements draw, in order. Each is a name (`"slot"`) or
an object with these keys:

| Key                   | What it says                                                                 |
| --------------------- | ---------------------------------------------------------------------------- |
| `name`                | The word a line of the compartment is written with: `slot "id = 42"`         |
| `title`               | Heads the compartment in italics: `"extension points"`                       |
| `keepEmpty: true`     | Draws the compartment even without lines, as a class's attributes are        |
| `placement: "corner"` | Draws it in a dashed box in the top right corner, as template parameters are |

A word the kind has no compartment for is an error. A name cannot be another clause's
(`classifier`, `tag`, `on`, …), an end's fact (`composite`, …) or a style key (`fill`, …).

A kind has one corner compartment at most, counting the kinds it is built on. The corner shows
the lines alone, so `lib build` warns about a `title` or `keepEmpty` there.

[Writing the lines](../dsl/compartments-and-ends.md#writing-the-lines), in the language
reference's chapter on compartments, says how a document writes them.

### Compartments of the kind it is built on

A kind takes the compartments of the library's kinds it is built on, before its own, as a
declared kind does. It may list one of them again, to change it:

- The compartment keeps the place its base gave it.
- What the entry leaves out stays as it was, the corner too.
- `"title": ""` takes a title away.
- `keepEmpty: false` hides the compartment when it is empty.

`lib build` warns about such an entry that gives no option.
