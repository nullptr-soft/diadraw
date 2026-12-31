# The uml library

`import "uml"` gives UML's element kinds and relationship kinds, with their notation. Version
1.1.0 has 55 element kinds, 25 relationship kinds and one notation.

```diadraw example
import "uml"

model {
  item = uml:class "Item"
  book = uml:class "Book"
  library = uml:class "Library"
  loans = uml:interface "Loans"
  desk = uml:component "Desk"
  book -[uml:inherits]-> item
  library -[uml:composes]-> item "catalogue"
  library -[uml:provides]-> loans
  desk -[uml:requires]-> loans
  desk -[uml:imports]-> library
}

view classes {
  include *
}
```

## Every kind

[Every kind of the uml library](../../assets/builtin/uml/diadraw-library.json)

### Every kind of line

[Every kind of line of the uml library](../../assets/builtin/uml/diadraw-library.json#relationships)

## Element kinds

The kinds are in eight groups, under which the apps list them:

| Group         | Kinds | Such as                                          |
| ------------- | ----- | ------------------------------------------------ |
| Classifiers   | 11    | `class`, `interface`, `enumeration`, `component` |
| Use cases     | 2     | `usecase`, `actor`                               |
| States        | 8     | `state`, `region`, `deephistory`, `junction`     |
| Control nodes | 7     | `initial`, `final`, `fork`, `decision`           |
| Packages      | 4     | `package`, `model`, `profile`, `stereotype`      |
| Annotation    | 3     | `comment`, `constraint`, `generalizationset`     |
| Deployment    | 5     | `node`, `device`, `artifact`                     |
| Activities    | 15    | `action`, `acceptevent`, `inputpin`, `partition` |

The language reference lists every name, with the control nodes among the state machines and
the activities ([Kinds of the built-in libraries](../dsl/built-in-library-kinds.md#uml)). It also
says how each is drawn ([What the built-in libraries draw](../dsl/library-drawings.md#uml)).

## What the kinds state

No kind of the library has a fact. Beside its look, a kind's entry states these:

| Key            | Kinds | What it gives                                                              |
| -------------- | ----- | -------------------------------------------------------------------------- |
| `compartments` | 10    | The rows of a class, an object, an enumeration, a component and six others |
| `stereotype`   | 10    | The keyword above the name: «enumeration», «device», «artifact»            |
| `hideName`     | 12    | No name on a small symbol, such as `initial`, `fork` and `junction`        |
| `kind`         | 4     | `entrypoint`, `exitpoint`, `inputpin` and `outputpin` are built on `port`  |
| `canContain`   | 27    | `false`: an action, a comment or a use case holds no other element         |

Three chapters describe these keys:

- [Kinds in the manifest](kinds.md) has `kind`.
- [A kind's name, label and compartments](kind-text.md) has `compartments`, `stereotype` and
  `hideName`.
- [What a kind's elements can hold](kind-contents.md) has `canContain`.

## Relationship kinds

A line names its kind in brackets: `book -[uml:inherits]-> item`. The structural ones:

| Kind         | Drawn as                                                               |
| ------------ | ---------------------------------------------------------------------- |
| `inherits`   | A hollow triangle at the target                                        |
| `realizes`   | Dashed, with a hollow triangle                                         |
| `associates` | A plain line. Each end can say its role, multiplicity and navigability |
| `composes`   | An association with a filled diamond at the source, the whole          |
| `aggregates` | An association with a hollow diamond at the source                     |
| `connects`   | A plain line between two parts or ports                                |
| `provides`   | A plain line to the interface's ball                                   |
| `requires`   | A plain line to the interface's socket                                 |
| `extension`  | A filled triangle at the target, from a stereotype to its metaclass    |

To an interface that is drawn as a box, `provides` is dashed with a hollow triangle, and
`requires` is dashed with an open arrowhead.

The dependencies are dashed, with an open arrowhead. All but `depends` draw a keyword:

| Kind          | Keyword      | From and to                               |
| ------------- | ------------ | ----------------------------------------- |
| `depends`     | None         | An element and one that it uses           |
| `substitutes` | «substitute» | A classifier and one it can stand in for  |
| `binds`       | «bind»       | An element and the template that it fills |
| `imports`     | «import»     | A namespace and one whose names it takes  |
| `merges`      | «merge»      | A package and one whose contents it takes |
| `applies`     | «apply»      | A package and a profile                   |
| `deploys`     | «deploy»     | An artifact and its node                  |
| `manifests`   | «manifest»   | An artifact and what it is the form of    |
| `flows`       | «flow»       | The source and the target of information  |
| `extends`     | «extend»     | A use case and the one it adds to         |
| `includes`    | «include»    | A use case and the one it always runs     |

The rest belong to behaviour and comments:

| Kind          | Drawn as                                                   |
| ------------- | ---------------------------------------------------------- |
| `transition`  | An open arrowhead, between states                          |
| `controlflow` | An open arrowhead, between actions                         |
| `objectflow`  | An open arrowhead, for objects that pass between actions   |
| `interrupts`  | An open arrowhead with a lightning bolt across the line    |
| `annotates`   | Dashed, without arrowheads, from a comment or a constraint |

### What the manifest says for them

| Kind                     | Key        | What it gives                                              |
| ------------------------ | ---------- | ---------------------------------------------------------- |
| `composes`, `aggregates` | `ends`     | The source's aggregation, `composite` or `shared`          |
| `provides`, `requires`   | `row`      | The row of a component that the line stands for            |
| `provides`               | `connects` | A line drawn on the canvas to an interface is a `provides` |

The `connects` of `provides` takes a line that starts from a class, a component, a part, a port,
a node, a device, an execution environment or an artifact.
[Relationship kinds in the manifest](relationships.md) describes these keys.

## The notation

`uml:interfacelists` draws the interfaces of a component as two lists of names in its box, in
place of balls and sockets. A view takes it with `notation uml:interfacelists`, as
[Provided and required interfaces](../dsl/provided-and-required-interfaces.md#interfaces-as-lists)
describes.

In the manifest the notation says `listed: true` for `interface`
([What only a notation draws](notation-drawings.md#interfaces-as-lists)).

## Importers

The PlantUML, Mermaid and draw.io importers write these kinds, with the `import "uml"` line.
