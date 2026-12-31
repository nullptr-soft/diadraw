# Kinds in the manifest

The DSL builds in twelve element kinds: `person`, `system`, `container`, `component`, `database`,
`queue`, `process`, `decision`, `start`, `end`, `group` and `port`. A library adds more under
`kinds`, and documents use them through the library's alias:

```
import "team-shapes@^0.1" as team

model {
  lb = team:edge "Load balancer"
  orders = team:topic "Orders"
  lb -> orders
}
```

A kind gives its elements their look. Everything else works as for any element: labels,
classifiers, children, ports, relationships and views.

The kinds of UML, BPMN, ER diagrams and flowcharts are library kinds too, of the built-in `uml`,
`bpmn`, `er` and `flowchart` libraries.

There is also the base `note`. No element is a `note`, but a kind that is drawn as a note, such as
a comment, is built on it.

## The keys of a kind

Each entry of `kinds` is the kind's id and its keys.

| Keys                                                                                     | What they say, and where they are explained                                                                                                                       |
| ---------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `label`, `description`, `category`, `keywords`                                           | How **Add shape** names, describes, groups and finds a built-in library's kind: [Kinds in a document and in the editors](#kinds-in-a-document-and-in-the-editors) |
| `kind`, `abstract`                                                                       | The kind it is built on, and whether it is only built on: [A kind built on another](#a-kind-built-on-another)                                                     |
| `shape`, `base`, `fill`, `stroke`, `fontColor`, `style`, `width`, `height`, `factStyles` | The look of its elements: [How a kind is drawn](kind-looks.md)                                                                                                    |
| `drawing`                                                                                | A notation put together from parts, by the element's facts: [A drawing from parts](kind-looks.md#a-drawing-from-parts)                                            |
| `hideName`, `kindLabel`, `stereotype`, `compartments`                                    | The text its elements show: [A kind's name, label and compartments](kind-text.md)                                                                                 |
| `canContain`, `owns`, `closed`, `on`                                                     | What its elements hold, and what they sit on: [What a kind's elements can hold](kind-contents.md)                                                                 |
| `marks`                                                                                  | What a row of a table shows for a fact: [Tables, rows, category sets and arcs](kind-tables.md)                                                                    |
| `facts`                                                                                  | What its elements may state about themselves: [Facts in the manifest](facts.md)                                                                                   |

## Facts

`facts` declares what an element of the kind may state, such as
`"key": { "type": "bool", "default": false }`. A document writes a fact as a clause: `key true`,
`alternate "AK1"` or `trigger timer`. See [Facts in the manifest](facts.md), and
[Kind facts](../dsl/kind-facts.md) for the clauses.

## A kind built on another

`kind` says the kind this one is built on: a built-in kind, or another kind of the library. Two
entries of the `flowchart` library show both: `"merge": { "kind": "process", "base": "merge" }`
and `"tape": { "kind": "data", … }`.

| What reaches the kind                         | How                                                                           |
| --------------------------------------------- | ----------------------------------------------------------------------------- |
| Style blocks, selectors and `include`         | One that names the base kind reaches this kind's elements                     |
| Facts                                         | The kind has its base's facts too                                             |
| The shape and the outline                     | Without a `shape` or `base` of its own, it draws like the kind it is built on |
| Colours                                       | Its base's `fill`, `stroke` and `fontColor`, when it sets none of the three   |
| The stereotype                                | Its base's, when it has none                                                  |
| Compartments                                  | Those of the library's kinds it is built on come before its own               |
| `width` and `height`, `hideName`, `kindLabel` | The nearest one up the kinds it is built on, when it gives none               |

So `style bpmn:event { … }` reaches every BPMN event. The shape is the nearest `shape` up the
kinds it is built on, and the outline, for layout and the exports, the nearest outline.

A kind that a document declares takes the same from its base: see
[Your own kinds](../dsl/your-own-kinds.md).

An `abstract` kind is only built on. An element of it is an error that lists the kinds to write.

## Shapes that are kinds, and renamed kinds

A shape whose manifest entry has a `kind` is a kind as well, drawn with that shape:
`db = team:store "Orders"` is a database.

A kind in `kinds` comes before a shape of its name: with a kind `store` in the library,
`team:store` is that kind, and the shape's `kind` and `facts` are not read.

A kind or a relationship kind that the library lists under `renamed` is an error that shows what
to write now: `"bpmn:user_task" was renamed: write bpmn:usertask`.
[Renamed kinds](manifest.md#renamed-kinds) lists three places where a library that you add does
not get the error.

## Kinds in a document and in the editors

Kinds stay qualified in the model (`team:topic`), so a document keeps them when it is printed.

| Where                                | What it does with a library's kinds                                                  |
| ------------------------------------ | ------------------------------------------------------------------------------------ |
| The language server                  | Completes `alias:` kinds after `=`, and warns at a kind the library lacks            |
| `diadraw check` and `diadraw render` | Warn the same way                                                                    |
| **Add shape** in the web app         | Lists the built-in libraries' kinds, under **Kinds** when a kind names no `category` |

**Add shape** shows a kind's `label` and `description`, groups kinds by `category`, and finds a
kind by its `keywords` too. Adding a kind from it declares an element of that kind. It lists the
libraries that come with DiaDraw only, so a library of your own is not in it.
