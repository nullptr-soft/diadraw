# The manifest

A library's source folder holds `diadraw-library.json`, the manifest. It names the library and
lists what the library holds. `diadraw lib init` writes a first one, and `diadraw lib build`
checks it and builds the library from it ([The diadraw lib commands](commands.md)).

```json
{
  "name": "team-shapes",
  "version": "0.1.0",
  "description": "Shapes for our services",
  "license": "MIT",
  "source": { "kind": "original" },
  "shapes": {
    "gateway": {
      "label": "API gateway",
      "category": "Edge",
      "kind": "component",
      "svg": "shapes/gateway.svg",
      "width": 48,
      "height": 48,
      "keywords": ["api", "ingress"]
    },
    "queue": { "label": "Queue", "svg": "shapes/queue.svg", "kind": "queue" },
    "store": { "label": "Store", "base": "cylinder", "kind": "database" }
  },
  "kinds": {
    "edge": {
      "label": "Edge service",
      "description": "Anything that terminates client traffic",
      "shape": "gateway",
      "stereotype": "edge"
    },
    "topic": { "label": "Topic", "base": "hexagon", "fill": "#fde68a", "stroke": "#b45309" }
  },
  "composites": {
    "gateway_with_queue": {
      "width": 120,
      "height": 48,
      "parts": [
        { "shape": "gateway", "x": 0, "y": 0, "width": 48, "height": 48 },
        { "shape": "queue", "x": 72, "y": 0, "width": 48, "height": 48 }
      ]
    }
  },
  "fragments": {
    "edge": {
      "label": "Gateway in front of a service",
      "params": [{ "name": "service", "default": "api" }],
      "text": "fragments/edge.draw"
    }
  },
  "mappings": { "drawio": { "mxgraph.team.gateway": "gateway" } },
  "themes": {
    "corporate": {
      "extends": "default",
      "background": "#fafafa",
      "rules": [
        {
          "kind": "system",
          "style": { "fill": "#aa0000", "stroke": "#7a0000", "fontColor": "#ffffff" }
        },
        { "tag": "external", "style": { "fill": "#e5e5e5" } },
        { "target": "relationships", "style": { "stroke": "#4a4a4a" } }
      ]
    }
  },
  "dependencies": { "c4": "^1" }
}
```

## The fields

| Field                                | What it holds                                                                                                                |
| ------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------- |
| `name`, `version`, `description`     | The library's name, its version and a line about it: [Name and version](#name-and-version)                                   |
| `license`, `licenseNotes`, `source`  | The licence of the drawings and where they come from: [Licence and source](#licence-and-source)                              |
| `shapes`                             | Drawings that a style block's `shape` names: [Shapes and composites](shapes.md)                                              |
| `open`                               | That any shape name is taken: [An open library](shapes.md#an-open-library)                                                   |
| `colors`                             | The colours in the drawings that stand for an element's own: [Bundles and sanitising](bundles.md#sanitised-again-when-drawn) |
| `composites`                         | Shapes drawn from other shapes: [Composites](shapes.md#composites)                                                           |
| `kinds`                              | Element kinds: [Kinds in the manifest](kinds.md)                                                                             |
| `parts`                              | The drawings that a kind's `drawing` is put together from: [A drawing from parts](kind-looks.md#a-drawing-from-parts)        |
| `relationships`, `plainRelationship` | Kinds of line, and the facts of a plain line: [Relationship kinds in the manifest](relationships.md)                         |
| `notations`                          | Other ways to draw the library's kinds: [Notations in the manifest](notations.md)                                            |
| `themes`                             | Themes that a document can pick: [Themes](#themes)                                                                           |
| `fragments`                          | Pieces of DiaDraw source to insert: [Fragments](#fragments)                                                                  |
| `mappings`                           | The names that other formats use for what the library holds: [Mappings](#mappings)                                           |
| `renamed`                            | The kinds that a version renamed, and what to write now: [Renamed kinds](#renamed-kinds)                                     |
| `dependencies`                       | The libraries whose names this one uses: [Dependencies](#dependencies)                                                       |

The id of a shape, a composite, a kind, a relationship kind, a part, a theme, a notation or a
fragment is an identifier: a letter or `_`, then letters, digits and `_`.

`lib build` copies any other key into the bundle as it is. The libraries that come with DiaDraw
name their `author` that way.

## Name and version

| Field         | What it takes                                                                                              |
| ------------- | ---------------------------------------------------------------------------------------------------------- |
| `name`        | Lowercase letters, digits, `-`, `.` and `_`, as an npm package's name. A scope may come first: `@acme/kit` |
| `version`     | A semver version, such as `1.0.0`                                                                          |
| `description` | A line that says what the library is                                                                       |

A name starts with a letter or a digit, and so does its scope. It is at most 214 characters long.

## Licence and source

`license` is an SPDX expression for the drawings, and `licenseNotes` holds terms that go beyond it.
A manifest without a `license` is an error. [Licences](licences.md) says which licences `lib build`
takes.

`source` records where the drawings come from:

| Key    | What it says                                                                                    |
| ------ | ----------------------------------------------------------------------------------------------- |
| `kind` | `original` for the library's own work. The built-in libraries also write `other`                |
| `url`  | The page or the repository that the drawings were taken from                                    |
| `sets` | The stencil files, in a library that `lib build --drawio` made. Its `kind` is `drawio-stencils` |

The licence check reads `kind` and `url`. Nothing else reads `source`.

## Themes

A document picks a library's theme with `theme team:corporate`, and builds on it with
`theme mine extends team:corporate { … }` ([Your own themes](../dsl/your-own-themes.md)). The
manifest writes a theme as JSON:

| Key                    | What it says                                                                              |
| ---------------------- | ----------------------------------------------------------------------------------------- |
| `extends`              | The theme it starts from: a built-in theme, another theme of this library, or `dep:theme` |
| `label`, `description` | A name for the theme and a line about it                                                  |
| `background` and such  | The [theme keys](../dsl/your-own-themes.md#theme-keys), as a document's theme sets them   |
| `rules`                | A list of rules, each the look of the elements or the lines that it reaches               |

In `extends`, a name that both the library and DiaDraw have means the library's theme. A theme
that extends its own name extends the built-in one.

### A theme's rules

| Key      | What it says                                                                |
| -------- | --------------------------------------------------------------------------- |
| `target` | `elements` or `relationships`. Without it the rule is for elements          |
| `kind`   | The kind it reaches: a built-in kind, a kind of this library, or `dep:kind` |
| `tag`    | The tag it reaches                                                          |
| `style`  | The style keys it sets, an element's or a line's. A style value is a string |

A rule with neither `kind` nor `tag` reaches every element, or every line. A rule for lines names
a relationship kind of the library, or `async`.

| In a theme                                      | What `lib build` says                           |
| ----------------------------------------------- | ----------------------------------------------- |
| `shape` in a rule's `style`                     | An error: a theme colours what a document draws |
| A `target` that is not one of the two           | An error                                        |
| A kind that neither the library nor DiaDraw has | A warning that names the closest kind           |
| A key that a theme or a rule does not have      | A warning                                       |
| The old keys `nodes`, `edge` and `edgeText`     | An error that shows the rule to write           |

## Fragments

A fragment is a piece of DiaDraw source that an editor inserts into a model.

| Key                                | What it says                                                                                       |
| ---------------------------------- | -------------------------------------------------------------------------------------------------- |
| `text`                             | The source itself, or the path of a `.draw` file in the library's folder                           |
| `params`                           | A list of parameters, each a `name` and a `default`                                                |
| `label`, `description`, `category` | Its name, a line about it and its group in a list. Without a `category` the group is **Fragments** |

The text goes inside `model { … }`. It can hold two kinds of placeholder:

| Placeholder | What is written in its place                                         |
| ----------- | -------------------------------------------------------------------- |
| `${alias}`  | The alias under which the document imports the library               |
| `${name}`   | The parameter's value, else its `default`, else the parameter's name |

The example's `fragments/edge.draw` could hold:

```
gw = ${alias}:edge "Gateway"
${service} = system "Service"
gw -> ${service}
```

`lib build` fills in the defaults and parses the result. A fragment that does not parse is an
error:

```text
team-shapes: error: fragments.edge: Fragment does not parse: Expected an element kind after =, such as container, found "=" (line 1)
```

[Where libraries show up](where-libraries-show-up.md) says where an editor offers a fragment.

## Mappings

`mappings` records the names that other formats use for what the library holds. Under each
format, a name of that format goes to the id of a shape or a kind:

| Format                               | Its names                                                        |
| ------------------------------------ | ---------------------------------------------------------------- |
| `drawio`                             | A draw.io shape's style name, such as `mxgraph.team.gateway`     |
| `plantuml`                           | A PlantUML macro, such as `Person_Ext`                           |
| `plantuml-include`, `plantuml-local` | A pattern for the path of an `!include`, each written with `"*"` |
| `structurizr`                        | A Structurizr shape, such as `WebBrowser`                        |
| `bpmn`                               | A BPMN element type, such as `startEvent`                        |

The importers know the libraries that come with DiaDraw, and draw.io's stencil sets
([draw.io stencils](drawio-stencils.md)). They do not read the `mappings` of a library that you
add. So a draw.io cell with the example's `mxgraph.team.gateway` still imports as a plain icon
box.

## Renamed kinds

`renamed` keeps the old ids of kinds and of relationship kinds that a version renamed:

```json
"renamed": {
  "kinds": { "lb": "${alias}:edge" },
  "relationships": { "called": "${alias}:calls" }
}
```

A document that still writes an old id gets an error with what to write now:

```text
"team:lb" was renamed: write team:edge
```

For a library that you add, three places do not get that error:

| Where the old id is written                                  | What it gets                                             |
| ------------------------------------------------------------ | -------------------------------------------------------- |
| A `style relationship` block                                 | A warning that the library has no such relationship kind |
| A kind built on a relationship kind: `kind r = team:invokes` | A warning that the library has no such kind              |
| A view's `include` or `exclude`                              | Nothing                                                  |

For a built-in library these are errors as well, the second once a line uses the kind.

`${alias}` stands for the document's alias, as in a fragment. The text can say more than a kind,
as bpmn's `"${alias}:start trigger timer"` does. Where only a kind fits, such as a style rule, the
message gives the kind: the text up to the first space.

## Dependencies

`dependencies` names the libraries whose names this one uses, each with a version range:

```json
"dependencies": { "c4": "^1" }
```

A name of a dependency is written `dep:id`: `c4:person` is the `person` shape of `c4`. `dep` is
the alias that the dependency has when it is imported without `as`
([Importing a library](importing.md)), so `team-shapes` is `team_shapes`.

| Where                 | What `dep:id` names there |
| --------------------- | ------------------------- |
| A composite's part    | A shape                   |
| A kind's `shape`      | A shape or a composite    |
| A theme's `extends`   | A theme                   |
| A theme rule's `kind` | A kind                    |

A document that imports the library must import the dependency too. DiaDraw then reads `c4:person`
under the alias that the document gives `c4`. Without that import the part, the shape or the
theme is left out, and nothing reports it.

`lib build` warns at a part or a kind's `shape` whose library is not among the dependencies. It
checks that a range is written as a range. Nothing checks the version that the document imports
against it.

## What lib build reports

`lib build` checks the whole manifest before it builds. An error stops it and a warning does not.
Each message starts with the library's folder, as it was typed, and the place in the manifest:

```text
team-shapes: error: version: version must be a semver version such as 1.0.0
team-shapes: warning: shapes.empty: Shape has neither svg nor base; it draws as a box
```

[Facts in the manifest](facts.md#what-lib-build-and-lib-add-report) says what `lib add` reports
for a library that is already built.
