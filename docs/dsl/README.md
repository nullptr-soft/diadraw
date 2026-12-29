# DiaDraw DSL

One grammar for every diagram type: a Structurizr-style `model` block that defines things once,
and `view` blocks that pick, arrange and constrain them. Files use the `.draw` extension and are
the source of truth, so diagrams diff and review cleanly in git.

The grammar is specified in [`diadraw.grammar`](../diadraw.grammar), written in Lezer notation as a
reference; nothing compiles it. The core's parser (`src/dsl/src/syntax.cpp`) is a hand-written,
error-tolerant recursive-descent parser that builds the tree that grammar describes, with the
same node names. `parse(source)` (`src/dsl/src/lower.cpp`) lowers the syntax tree into model
operations and returns the model, diagnostics with line and column, and a source map.
`print(model)` writes canonical text; every corpus file survives print → parse unchanged.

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

`->` draws a plain line and `<->` one with arrowheads at both ends. A relationship can also say
what kind it is, and the kind brings its drawing: `->>` is an **asynchronous** flow (short for
`-[async]->`, drawn dashed), and `book -[uml:inherits]-> item` an inheritance, drawn with the uml
library's hollow triangle (see [Relationship kinds](styles-and-themes.md#relationship-kinds)). In the model `-->` is
an error that names `->>` and `->`; inside a scenario, `-->` is a reply (see
[Scenarios](views-and-scenarios.md#scenarios)).

The words this reference uses:

- An **element** is a thing in the model (`web = container …`); the canvas draws it as a **box**.
- A **container** is any element with elements declared inside it, its **children**; where a
  view draws them, it draws as a boundary round them. It is not the C4 kind `container`. See
  Containers and nesting under [Chapters](#chapters).
- A **relationship** connects two elements (`web -> db`); the canvas draws it as a **line**.
- An element's **name** is the identifier before `=` (`web`); its **label** is the quoted text
  after the kind (`"Web app"`), which the canvas shows. Without a label, the name is shown, or
  the kind's own label for a library kind that draws it
  ([`kindLabel`](../libraries.md#element-kinds)). An empty label (`""`) is no label of the
  element's own, and the name is not shown either: it draws no text, or the kind's label, or for a
  `c4:instance` the label of what it is `of`. Its **id** is the dotted path of names
  (`shop.web`), which the inspector shows as Id. The model and JSON keep the label in the field
  `name`.
- A relationship's **label** is its quoted text (`"writes"`); its **name** is the optional
  identifier before `=` (`writes = web -> db`), which becomes its id.
- A **classifier** is a short line beside an element's label that says what the element is
  (`entity`) or what it is built with (`Postgres`): `classifier "…"`, as often as needed. This
  is not UML's classifier, which is the element type itself (a class, an interface); here it is
  the line UML calls a stereotype and C4 a technology. The kind's drawing shows it: a class or
  an object puts `«entity, Java»` above its name, every other kind `[React, TypeScript]` under
  it, a boundary `Shop [Kubernetes]` beside it, and a relationship `[HTTPS]` under its label, or
  in its place when it has none. C4's kinds (`person`, `system`, `container`, `component`,
  `database`, `queue` and the [c4 library](../libraries.md#built-in-libraries)'s) write their type
  first, as C4 does: `[Container: React, TypeScript]`, `Shop [Software System: Kubernetes]`, and
  `[Software System]` without a classifier. A library kind can write its label first in the same
  way (`kindLabel`): `gcp:cloudsql "Orders" classifier "PostgreSQL 15"` shows
  `[Cloud SQL: PostgreSQL 15]`. A style block's `kindText false` leaves the kind's text out
  ([freeform](freeform.md)). Every UML kind draws it in angle quotes, after the kind's own
  keyword when it has one: `uml:device "Phone" classifier "iOS"` shows `«device, iOS»` over its
  name, and `a -[uml:merges]-> b classifier "deep"` is a dashed arrow marked `«merge, deep»`. A
  keyword that UML gives a kind of its own is written as that kind, not as a classifier:
  `uml:enumeration`, not `uml:class … classifier "enumeration"`, and `-[uml:includes]->`, not
  `-[uml:depends]-> … classifier "include"`. A classifier that is any UML kind's keyword, in
  any case, gets a warning that shows the kind to write (`uml:node … classifier "device"` is a
  `uml:device`), and one that repeats its own kind's keyword (`uml:device … classifier "device"`)
  a warning that the kind draws it already. A kind declared on a UML kind is checked as that
  kind.

## Chapters

- [Freeform diagrams](freeform.md): diagrams drawn by hand or imported from draw.io, which keep
  their geometry and look in the text.
- [Styles and themes](styles-and-themes.md): style blocks, predefined styles, your own themes and
  kinds, and relationship kinds.
- [Views and scenarios](views-and-scenarios.md): views of a model and what they include, and
  scenarios drawn as sequence diagrams.
- [Notes, decorations and connectors](decorations-and-connectors.md): notes, legends and other
  decorations, and drawing a long line as a pair of connectors.
- [Lines and statements](lines.md): where a statement ends, continuing one over lines, blocks,
  lists, and the errors when a line is in the wrong place, with examples.
- [Lexical rules and grammar](syntax.md): lines and statements, whitespace, comments,
  identifiers, strings, numbers and keywords, and the informal grammar.
- [Semantics](semantics.md): what each statement means, and what happens when a clause is written
  twice.
- [Containers and nesting](containers.md): which elements can hold others, how a container is
  drawn, laid out and shown in a view, what is not one (ports and groups), and nesting on the
  canvas.
- [Compartments, ends and `on`](compartments-and-ends.md): compartments, `on`, lines on lines and a
  line's ends.
- [Ports and groups](ports-and-groups.md): ports, provided and required interfaces, and groups,
  category sets and exclusive arcs.
- [Properties, library kinds and kind facts](libraries-and-facts.md): the properties DiaDraw reads,
  models split over files with `import`, kinds from libraries, notations and kind facts.
- [References, diagnostics and round trip](references-and-diagnostics.md): how lines are referred
  to, the diagnostics, the round-trip rules, and gotchas for Structurizr users.

## Open points

Open work on the DSL and on editing it from the canvas is tracked in the
[backlog](../backlog.md#dsl).
