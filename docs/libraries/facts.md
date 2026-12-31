# Facts in the manifest

A fact is a clause that an element or a line states about itself, such as `trigger message`. A
library says under `facts` which facts its kinds take.
[Kind facts](../dsl/kind-facts.md), in the language reference, says how a document writes them.

```json
{
  "name": "team-flows",
  "version": "1.0.0",
  "license": "MIT",
  "kinds": {
    "event": {
      "base": "ellipse",
      "facts": {
        "trigger": {
          "values": ["none", "message", "timer"],
          "default": "none",
          "description": "What starts it"
        },
        "interrupting": { "type": "bool", "default": true }
      }
    },
    "task": {
      "base": "rounded",
      "facts": { "loop": { "values": ["none", "standard"], "default": "none" } }
    },
    "end": { "base": "ellipse" },
    "exchange": {
      "base": "rect",
      "facts": { "party": { "type": "elements" }, "initiator": { "type": "element" } }
    }
  },
  "relationships": {
    "message": { "label": "Message", "facts": { "message": { "type": "element" } } }
  },
  "plainRelationship": {
    "facts": { "condition": { "type": "text" }, "default": { "type": "bool", "default": false } }
  }
}
```

## Where facts are declared

| `facts` under                          | Declares the facts of                                                 |
| -------------------------------------- | --------------------------------------------------------------------- |
| A kind in `kinds`                      | The kind's elements                                                   |
| A shape in `shapes` that is a kind     | Elements declared with the shape as their kind                        |
| A relationship kind in `relationships` | Lines of that kind                                                    |
| `plainRelationship`                    | Plain lines (`->` or `<->`) whose source is of a kind of this library |

A shape is a kind when it has a `kind` and no kind in `kinds` has its name. The facts of a shape
that is no kind reach no element, and `lib build` warns at them.

A kind built on another has the facts of every kind it is built on, the nearest first. That holds
for a shape's `kind` and for a kind that a document declares.

## The keys of a fact

Each fact is a name and an object of these keys:

| Key           | What it holds                                                                                                              |
| ------------- | -------------------------------------------------------------------------------------------------------------------------- |
| `values`      | The words the fact takes, as a list                                                                                        |
| `type`        | `bool`, `text`, `element` or `elements`, for a fact that takes no list of words                                            |
| `default`     | The value of a fact that an element or a line does not state                                                               |
| `description` | What the fact says. Completion shows it beside the fact's name, and the inspector as the tip of an `element` fact's picker |

A fact has `values` or a `type`, never both. `default` and `description` are optional. What a
document writes depends on which of the two it has:

| The fact has       | A document writes                                  | Its `default`       |
| ------------------ | -------------------------------------------------- | ------------------- |
| `values`           | One of the words: `trigger message`                | One of the `values` |
| `type: "bool"`     | `true` or `false`: `interrupting false`            | `true` or `false`   |
| `type: "text"`     | A text in quotes: `condition "missing items"`      | A string            |
| `type: "element"`  | An element: `initiator buyer`                      | None                |
| `type: "elements"` | One element per clause: `party buyer party seller` | None                |

## Names a fact cannot have

A fact's name is an identifier. It cannot be a word that the language already reads another way:

| Kind of word                           | Words                                                                                                                |
| -------------------------------------- | -------------------------------------------------------------------------------------------------------------------- |
| A clause                               | `classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `in`, `source`, `target`, `port` |
| An end's fact                          | `navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`                                                      |
| A word that starts a statement         | `group`, `use`, `import`, `model`, `view`, `theme`, `kind`                                                           |
| The kind block's own word              | `compartment`                                                                                                        |
| The word that declares a scenario      | `scenario`                                                                                                           |
| Reserved for compatibility             | `attribute`, `method`                                                                                                |
| A style key of an element or of a line | `fill`, `dashed`, `participant` and the rest: a style key is a look, and a look goes in a style block                |

Four of them are old spellings: `shape` and `style` on a declaration, `port` as a clause, and
`use`. The language still reads them, to say what to write now.

Give an `elements` fact a singular name, since a document writes it once per element.

## A fact and a compartment of one name

A text fact and a compartment's line are both written `name "text"`. So no kind has a fact and a
compartment of one name, counting the kinds it is built on.

Which of the two a clause is comes from the kind. It is the kind's fact if the kind declares one
of that name, otherwise its compartment.

## What lib build and lib add report

`lib build` refuses a library with a fault in the facts of a kind, of a shape, of a relationship
kind or of `plainRelationship`. So does `lib add` of the library's folder, which builds it.

| The fault                                    | The message                                                                   |
| -------------------------------------------- | ----------------------------------------------------------------------------- |
| Neither `values` nor a `type`, or both       | `A fact has either values or a type`                                          |
| A `type` that is not one of the four         | `A fact's type is bool, text, element or elements`                            |
| A value listed twice                         | `Value "timer" is listed twice`                                               |
| A default the fact does not take             | `Default "never" is not one of the fact's values`                             |
| A default on an `element` or `elements` fact | `An element fact has no default`                                              |
| A name that is a clause, or reserved         | `"on" is a clause of every declaration and cannot be a fact`                  |
| A name that is a style key                   | `"fill" is a style key, a look written in a style rule, and cannot be a fact` |
| A fact and a compartment of one name         | `"notes" is a fact of the kind, so it cannot name a compartment too`          |

The last message is worded by where the two meet: a shape's fact against a compartment of its
kind reads `"notes" is a compartment of the kind it draws, so it cannot name a fact too`.

They also report a name that is not an identifier, values that are not a list of words, and a
default of the wrong type.

`lib add` of a built bundle with a fault from this table refuses the file and names the first
fault:

```text
lib add: team-flows.json is not a DiaDraw library: kinds.event.facts.trigger.default: Default "never" is not one of the fact's values
```

### What lib build warns at

A warning stops nothing: the library is built, and `lib add` adds it. `lib build` warns at a
declaration of facts in three cases:

| The case                                 | The warning                                                                                                              |
| ---------------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| A key of a fact that is none of the four | `Unknown fact key "note"`                                                                                                |
| Facts on a shape that has no `kind`      | `A shape with facts needs a kind: without one no element is declared with the shape`                                     |
| Facts on a shape with the name of a kind | `A kind has this shape's name, and the name means the kind, so the shape's facts are not read: declare them on the kind` |
