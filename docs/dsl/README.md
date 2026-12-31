# DiaDraw DSL

One grammar for every diagram type: a Structurizr-style `model` block that defines things once,
and `view` blocks that pick, arrange and constrain them. Files use the `.draw` extension and are
the source of truth, so diagrams diff and review cleanly in git.

This is the reference. For what the features are for and when to use them, see the
[user guide](../guide/README.md). The principles the language is designed by are in
[dsl-principles.md](../dsl-principles.md).

## Example

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db  = database "Orders DB" classifier "Postgres"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  layout direction right
  pin shop.db below shop.web    // written by a canvas drag
}
```

### Arrows

| Arrow               | What it is                                                                                                        |
| ------------------- | ----------------------------------------------------------------------------------------------------------------- |
| `->`                | A plain line, with an arrowhead at its target                                                                     |
| `<->`               | A line with arrowheads at both ends                                                                               |
| `->>`               | An **asynchronous** flow, drawn dashed. It is short for `-[async]->`                                              |
| `-[uml:inherits]->` | An inheritance, drawn with the uml library's hollow triangle                                                      |
| `-->`               | In the model, an error that names `->>` and `->`. Inside a scenario, a reply: see [Scenarios](scenarios.md#steps) |

A relationship can say what kind it is, as `->>` and `book -[uml:inherits]-> item` do, and the
kind brings its drawing. See [Relationship kinds](relationship-kinds.md#writing-the-kind).

## The words this reference uses

| Word                       | Meaning                                                                                                                        | Example              |
| -------------------------- | ------------------------------------------------------------------------------------------------------------------------------ | -------------------- |
| An **element**             | A thing in the model. The canvas draws it as a **box**                                                                         | `web = container …`  |
| A **container**            | Any element with elements declared inside it, its **children**. It is not the C4 kind `container`                              | `shop`               |
| A **relationship**         | It connects two elements. The canvas draws it as a **line**                                                                    | `web -> db`          |
| An element's **name**      | The identifier before `=`                                                                                                      | `web`                |
| An element's **label**     | The quoted text after the kind, which the canvas shows                                                                         | `"Web app"`          |
| An element's **id**        | The dotted path of names, which the Properties panel shows as **Id**                                                           | `shop.web`           |
| A relationship's **label** | Its quoted text                                                                                                                | `"writes"`           |
| A relationship's **name**  | The optional identifier before `=`, which becomes its id                                                                       | `writes = web -> db` |
| A **classifier**           | A short line beside an element's label that says what the element is or what it is built with. See [Classifiers](#classifiers) | `classifier "React"` |

Where a view draws a container's children, the container draws as a boundary round them. See
[Containers and nesting](containers.md#how-a-container-is-drawn).

### An element without a label

| The element has                      | The canvas shows                  |
| ------------------------------------ | --------------------------------- |
| A label: `web = container "Web app"` | The label                         |
| No label: `web = container`          | The name, `web`                   |
| An empty label: `web = container ""` | No label, and not the name either |

Three cases differ, whether the label is missing or empty:

| The element                                                                                                                | It shows                                           |
| -------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------- |
| Is of a library kind that draws the kind's label ([`kindLabel`](../libraries/kind-text.md#the-kinds-label-under-the-name)) | The kind's label: `gcp:cloudsql` shows `Cloud SQL` |
| Is a `c4:instance`                                                                                                         | The label of what it is `of`                       |
| Is of a kind that hides its name ([`hideName`](../libraries/kind-text.md#no-name)), such as `uml:initial`                  | No text                                            |

## Classifiers

A classifier is a short line beside an element's label that says what the element is (`entity`)
or what it is built with (`Postgres`). Write `classifier "…"`, as often as needed.

This is not UML's classifier, which is the element type itself (a class, an interface). Here it
is the line UML calls a stereotype and C4 a technology.

The kind's drawing shows it:

| On                                       | The classifier is drawn                                       | It looks like         |
| ---------------------------------------- | ------------------------------------------------------------- | --------------------- |
| A UML kind, such as a class or an object | Above its label, in angle quotes. See [UML kinds](#uml-kinds) | `«entity, Java»`      |
| Any other kind                           | Under its label                                               | `[React, TypeScript]` |
| A boundary of any other kind             | Beside its label                                              | `Shop [Kubernetes]`   |
| A relationship                           | Under its label, or in its place when it has none             | `[HTTPS]`             |

Some kinds draw no classifier. Among them are a BPMN task or sub-process, a CMMN task, a DMN
decision, a `uml:actor`, and a `uml:interface` with no attributes or methods.

### Kinds that write their type first

C4's kinds write their type first, as C4 does. They are `person`, `system`, `container`,
`component`, `database`, `queue` and the kinds of the
[c4 library](../libraries/c4.md).

| Written                                                                | Drawn                                |
| ---------------------------------------------------------------------- | ------------------------------------ |
| `web = container "Web app" classifier "React" classifier "TypeScript"` | `[Container: React, TypeScript]`     |
| `shop = system "Shop" classifier "Kubernetes" { … }`                   | `Shop [Software System: Kubernetes]` |
| `billing = system "Billing"`, with no classifier                       | `[Software System]`                  |
| `orders = gcp:cloudsql "Orders" classifier "PostgreSQL 15"`            | `[Cloud SQL: PostgreSQL 15]`         |

The last row is a library kind that writes its label first in the same way (`kindLabel`). A style
block's `kindText false` leaves the kind's text out
([Kind text](element-style-keys.md#kind-text)).

### UML kinds

A UML kind draws its classifiers in angle quotes, after the kind's own keyword when it has one:

| Written                                       | Drawn                                 |
| --------------------------------------------- | ------------------------------------- |
| `phone = uml:device "Phone" classifier "iOS"` | `«device, iOS»` over its label        |
| `a -[uml:merges]-> b classifier "deep"`       | A dashed arrow marked `«merge, deep»` |

A keyword that UML gives a kind of its own is written as that kind, not as a classifier:

| Write               | Not                                       |
| ------------------- | ----------------------------------------- |
| `uml:enumeration`   | `uml:class … classifier "enumeration"`    |
| `-[uml:includes]->` | `-[uml:depends]-> … classifier "include"` |

Two warnings catch such a classifier. A kind declared on a UML kind is checked as that kind.

| The classifier                                                           | The warning                                |
| ------------------------------------------------------------------------ | ------------------------------------------ |
| Is any UML kind's keyword, in any case: `uml:node … classifier "device"` | Shows the kind to write, here `uml:device` |
| Repeats its own kind's keyword: `uml:device … classifier "device"`       | Says the kind draws it already             |

## Chapters

### Syntax and meaning

- [Lexical rules and grammar](syntax.md): lines and statements, whitespace, comments,
  identifiers, strings, numbers and keywords, and the informal grammar.
- [Lines and statements](lines.md): where a statement ends, continuing one over lines, blocks,
  and the errors when a line is in the wrong place, with examples.
- [What ends with its line](line-ends.md): lists of names, an end's facts and the steps that end
  in a name, with examples and their errors.
- [Keywords](keywords.md): every keyword, where it is read as one, what it does and the chapter
  that explains it.
- [References](references-and-diagnostics.md): what a relationship's id is, how a route names
  its line, and how a name finds its element.
- [Semantics](semantics.md): what each statement means, the layout, and what happens when a clause
  is written twice.

### Elements

- [Element kinds](element-kinds.md): the built-in kinds, what a kind's name may be, and the
  warnings for a kind or a shape that does not fit.
- [Your own kinds](your-own-kinds.md): an element kind a document declares, with its base, shape,
  look and compartments.
- [Containers and nesting](containers.md): which elements can hold others, how a view draws and
  lays out a container, what is not one (ports and groups), and nesting on the canvas.
- [What can contain other elements](what-can-contain-other-elements.md): the kinds whose elements
  hold no others.
- [Boundaries](boundaries.md): how an element with children is drawn, its size, and what is in
  its corner.
- [Compartments](compartments-and-ends.md): the lines of text an element lists in its box, such
  as a class's attributes, and how a kind declares its compartments.

### Ports, attached elements and groups

- [Ports](ports-and-groups.md): points on an element's edge where lines end, with their side,
  order and kinds.
- [Attached elements and lines on lines](attached-elements.md): `on`, which attaches an element
  to another or to a line, and lines that end on a line.
- [Belonging to groups](belonging-to-groups.md): `in`, for lanes, regions and other groups that
  cut across the tree of elements.
- [Category sets and exclusive arcs](category-sets-and-exclusive-arcs.md): two shapes drawn from
  the lines in them.

### Relationships

- [Relationship kinds](relationship-kinds.md): what a line means, the kinds libraries bring and
  kinds of your own.
- [A relationship's ends](relationship-ends.md): what `source` and `target` say about each end:
  a role, a multiplicity, navigability, aggregation and qualifiers.
- [Provided and required interfaces](provided-and-required-interfaces.md): UML's balls and
  sockets, drawn from the lines to an interface, or lists of names in a component's box.

### Views and scenarios

- [Views](views-and-scenarios.md): views of a model and what they include.
- [Scenarios](scenarios.md): scenarios and their steps, drawn as sequence diagrams or on boxes.
- [Notations](notations.md): `notation er:chen`, what a notation changes in a view, and what the ER
  and UML libraries' notations draw.
- [Notes and decorations](decorations-and-connectors.md): notes, free text, boxes and legends,
  which belong to one view and annotate it.
- [Arrows to and from decorations](decoration-arrows.md): a line from a note, text, box or
  legend to an element or to another of them.

### Pins, turned elements, routes and connectors

- [Freeform diagrams](freeform.md): diagrams drawn by hand, which keep their geometry and look
  in the text.
- [Pins inside a container](pins-inside-a-container.md): where the point of a `pin … at` counts
  from.
- [Turned elements](turned-elements.md): what `rotate` turns, and which hints it sets aside.
- [Routes](routes.md): a line's bend points and ends in a fixed view, and lines on one track.
- [Connectors](connectors.md): drawing a long line as a pair of labelled connectors, or as an
  off-page connector.

### Styles, themes and shapes

- [Styles and themes](styles-and-themes.md): themes, style blocks, their selectors and values, and
  colours.
- [Which style wins](which-style-wins.md): the order in which themes, kinds and style blocks apply.
- [Predefined styles](predefined-styles.md): the colour tags every theme has, and their swatches.
- [Your own themes](your-own-themes.md): a theme a document declares, with its keys and rules.
- [Style keys for elements](element-style-keys.md): the keys of an element's look.
- [Style keys for lines](line-style-keys.md): a line's keys, its ends and where its label sits.
- [Base shapes](base-shapes.md): what `shape` takes.

### Libraries and models in several files

- [Element kinds from libraries](library-element-kinds.md): kinds a library adds, such as
  `acme:topic`, how their elements are drawn, and what is reported.
- [Kinds of the built-in libraries](built-in-library-kinds.md): the kinds of C4, UML, BPMN, CMMN,
  DMN, ER, flowcharts, AWS and Google Cloud, and how a library's name is written.
- [What the built-in libraries draw](library-drawings.md): the drawing of each library kind, and
  the sizes some have of their own.
- [Kind facts](kind-facts.md): clauses a library kind declares, such as `trigger timer`: their
  types, where they are written, and what is reported.
- [Models in several files](models-in-several-files.md): `import "people.draw"`, what an import
  brings, the names the files share, and where the apps read imported files from.

### Properties and other tools

- [Properties DiaDraw reads](libraries-and-facts.md): the `drawio.` and `bpmn.` keys of `prop` that
  DiaDraw reads, and what each keeps.
- [Removed property keys](removed-property-keys.md): the `uml.` and `bpmn.` property keys that
  are clauses, kinds and facts now, and how a BPMN attribute is spelt.
- [Diagrams imported from draw.io](drawio-diagrams.md): the `drawio` theme, and what an import
  writes.
- [Gotchas for Structurizr users](gotchas-for-structurizr-users.md): what looks the same and
  means something else.

### Diagnostics and round trip

- [Diagnostics](diagnostics.md): how a mistake is reported, and the errors.
- [Warnings](warnings.md): the lines that would do nothing or something else than they say, and
  the notation check.
- [Round-trip rules](round-trip-rules.md): how an edit on the canvas changes the text.

The [grammar](../diadraw.grammar) is written out as a reference.
[DiaDraw's code](../guide/code.md#how-the-text-is-read) says how the text is read, for people who
work on it.

<!-- repository-only -->

_This reference was written with AI. Found a mistake?
[Tell us](https://github.com/nullptr-soft/diadraw/issues/new?template=feedback.yml)._

<!-- /repository-only -->
