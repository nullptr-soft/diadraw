# Shape libraries

A library is a named, versioned set of **shapes** (drawings), **composites** (shapes drawn from
other shapes), **kinds** (element kinds the DSL does not build in), and **fragments** (pieces of
DiaDraw source to insert), plus **mappings** from the names other tools use. Libraries are how
DiaDraw is extended: a plugin is a library. Documents name the libraries they use; hosts resolve them. Rendering and
importing never touch the network.

```
import "c4"
import "cloud-icons@^2.1" as icons

style user { shape c4:person }
style fn { shape icons:function }

model {
  user = person "User"
  fn = component "Handler" classifier "Node"
  user -> fn
}
```

- `import "<name>[@<range>]" [as <alias>]` goes before the model. The same `import` reads
  another file (`import "people.draw"`, see
  [Models in several files](dsl/libraries-and-facts.md#models-in-several-files)): a string that
  ends in `.draw` names a file, and any other names a library. The old `use` line is an error
  that shows the `import` to write. Without `as`, the alias is the
  last segment of the name with other characters turned into `_` (`@acme/cloud-shapes` →
  `cloud_shapes`). Aliases must be unique in a document, and an alias cannot be `tag` or
  `relationship`, the keywords of a selector, or no rule could name the library's kinds.
- `shape <alias>:<shape>`, in a style block, refers to a shape or composite of the library. A reference the host
  cannot resolve draws as the element kind's usual shape, with a warning in `diadraw check`,
  `diadraw render` and the editor.
- `<id> = <alias>:<kind>` declares an element of a kind the library adds (see
  [Element kinds](#element-kinds)). An unknown kind draws as a box, with the same warning.
- Ranges are semver: `^1`, `~1.2`, `1.x`, `>=1.2 <2`, `1.2 - 1.6`, `^1 || ^2`, exact versions.
  Without one, any version will do. A built-in library comes with the app, so the apps,
  completion and the importers write it without a range (`import "uml"`); a library on disk is
  pinned by the lockfile that `diadraw lib add` writes, or by a range written by hand.

## Resolution

A library `import` resolves, in order, to

1. the version `diadraw-lock.json` pins for that exact `name@range` (the nearest lockfile at or
   above the document), if that version is in the cache;
2. the highest version in the cache that satisfies the range;
3. the highest built-in version that satisfies the range.

The cache is `$DIADRAW_CACHE`, else `$XDG_CACHE_HOME/diadraw/libraries`, else
`~/.cache/diadraw/libraries`, holding one JSON bundle per version. Nothing here fetches: a
library that is in none of these places is reported as not installed. The web app has the
built-in libraries only.

## Commands

```bash
diadraw lib init shapes --name team-shapes   # manifest, an example shape and fragment, README
diadraw lib build shapes                     # check and build → shapes/dist/library.json
diadraw lib pack shapes                      # → shapes/dist/team-shapes-0.1.0.ddlib and its integrity
diadraw lib add shapes/dist/team-shapes-0.1.0.ddlib   # install into the cache, pin in diadraw-lock.json
diadraw lib add https://example.com/libs/aws-icons-2.1.0.ddlib
diadraw lib add c4@^1                        # pin a built-in (or cached) library
diadraw lib install                          # make the cache hold everything the lockfile pins
diadraw lib list                             # built-in and installed libraries
diadraw lib build --drawio stencils.min.js --set aws4,flowchart -o libs
```

`add` accepts a library folder, a `.ddlib` or bundle `.json`, an `http(s)` URL, or
`name[@range]` of a built-in or cached library. It prints the `import` to paste. `add` and
`install` are the only commands that use the network, and only for URLs given to `add` or
written in the lockfile. `install` checks each bundle against the lockfile's `integrity`
(`sha256-…` of the canonical bundle JSON) and pinned version.

The lockfile, `diadraw-lock.json`, is meant to be committed:

```json
{
  "lockfileVersion": 1,
  "libraries": {
    "c4@^1": { "version": "1.0.0", "resolved": "builtin", "integrity": "sha256-…" },
    "team-shapes@^0.1.0": {
      "version": "0.1.0",
      "resolved": "libs/team-shapes-0.1.0.ddlib",
      "integrity": "sha256-…"
    }
  }
}
```

`resolved` is a path relative to the lockfile, a URL, `builtin`, or `cache:<name>@<version>` for
a library that was only ever in the local cache (which `install` cannot restore elsewhere).

## The manifest

A library's source folder holds `diadraw-library.json`:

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
    "gateway_with_store": {
      "width": 120,
      "height": 48,
      "parts": [
        { "shape": "gateway", "x": 0, "y": 0, "width": 48, "height": 48 },
        { "shape": "store", "x": 72, "y": 0, "width": 48, "height": 48 }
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

| Field               | Meaning                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      |
| ------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `name`, `version`   | npm-style name (lowercase, `-._`, optional `@scope/`), semver version                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        |
| `license`           | SPDX expression for the drawings; `licenseNotes` for terms beyond it                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         |
| `source`            | where the drawings come from: `original`, `drawio-stencils`, `plantuml-stdlib`, `svg`, `other`, with `url`, `commit`, `sets`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 |
| `shapes`            | id (an identifier) → `svg` (file path or inline markup) or `base` (a renderer base shape), `label`, `category`, `kind` for new elements, size, `keywords`, `style`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           |
| `composites`        | a shape drawn from `parts`, each a shape of this library (or `dep:shape` of a dependency) placed in the composite's box                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      |
| `kinds`             | id (an identifier) → element kind: `shape` (a shape or composite of this library, or `dep:shape`) or `base`, `kind` (the kind it is built on), `fill`, `stroke`, `fontColor`, `stereotype`, `style` (element style keys, its drawing), `width` and `height` (its default size), `hideName`, `kindLabel`, `owns`, `closed`, `canContain`, `compartments`, `marks` and `factStyles` (below), `facts` (each fact its elements may state, [below](#facts)), `label`, `description`, `category`, `keywords`, `abstract` (only built on), `drawing` and `on` ([below](#kinds))                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     |
| `parts`             | id → `svg`: the drawings a kind's `drawing` is put together from                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             |
| `fragments`         | DiaDraw source (a `.draw` file or inline) that goes inside `model { … }`; `${param}` takes a parameter, `${alias}` the alias the library is used under                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                       |
| `open`              | accept any shape name, drawn as `base` (for icon sets whose names are not listed)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            |
| `mappings`          | per format (`plantuml`, `plantuml-include`, `plantuml-local`, `structurizr`, `drawio`, `bpmn`), foreign name → shape id                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      |
| `themes`            | id → a theme as in `theme … { … }` ([DSL reference](dsl/styles-and-themes.md#your-own-themes)): `extends` (a theme of this library, a built-in, or `dep:theme`; this library's theme wins over a built-in of the same name, except when a theme extends its own name), theme keys, `rules` (objects of `target`, `kind`, `tag` and `style`, as in model JSON: a kind is built in, this library's own, read under its alias, or `dep:kind`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   |
| `relationships`     | id → a relationship kind (`-[alias:id]->`, [DSL reference](dsl/styles-and-themes.md#relationship-kinds)): `style` (relationship style keys, its drawing), `label`, `description`, and `ends`: the facts it presets at its `source` and `target` ends (`role`, `multiplicity`, `navigable`, `aggregation` `shared` or `composite`, `owned`, `qualifiers`), which a line's own `source …` and `target …` go over ([DSL reference](dsl/compartments-and-ends.md#a-lines-ends)); `facts` ([below](#facts)); `twoWay`: for a kind whose direction is a fact, the fact clause a line to both ends is written with (bpmn's `towards both`, which `lib build` checks is one of the kind's facts with a `values` list and one of them; `<-[kind]->` then warns); `endArrows`: what each multiplicity draws at both ends, an object `{ "arrow", "fill", "text" }` (`"1..*": { "arrow": "ERoneToMany" }`, a crow's foot, under an end's own diamond or arrowhead, in place of the multiplicity's text): `fill: false` draws the arrowhead hollow, and `text` is written in place of the multiplicity (`""` writes nothing); `sourceArrows`: the same at the source end, over `endArrows` there; `targetFacts`: a fact the line gives its target, while drawing, when it states another (`{ "identifying": "weak" }`: an identifying line's target is weak), which a notation's `factStyles` then draw and `lib build` counts as a fact of every kind; `factStyles`: relationship style keys a fact adds when the line states it and it is not `false` (`"identifying": { "dashed": "0" }`); `participationEnd`: `source` or `target`, the end that counts the relationship an entity takes part in (er's `participates` names its relationship end, `target`); on a line kept from a draw.io import, the draw.io export writes its multiplicity as Chen's `(min,max)` pair and keeps the line double only while its lower bound is 1 or more; `connects`: the pairs of kinds a line drawn on the canvas between them becomes this kind for (a name is this library's kind when it has one of that name, else a built-in kind such as `port`), each with a `source`, a `target` or both (a side left out takes any element): `[{ "source": ["entity"], "target": ["relationship"] }]` (the first pair in library and manifest order that takes the two ends wins; one that takes them only the other way round turns the line round); the inspector's end fields offer the multiplicities of `endArrows` |
| `plainRelationship` | `facts` of a plain line (`->`) whose source element's kind is from this library ([below](#facts))                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            |
| `notations`         | id → another way to draw the library's own kinds, which a view picks with `notation alias:id` ([Notations](#notations)): `label`, `description`, `kinds` (kind id → the drawing keys of a kind: `shape`, `base`, `fill`, `stroke`, `fontColor`, `style`, `width` and `height`, `hideName`, `kindLabel`, `marks`, `factStyles`, `keyArea`, `attached`, `hidden`), `relationships` (relationship kind id → `style`, `endArrows`, `sourceArrows`, `factStyles`, `participation`, `node`, `nest`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                |
| `renamed`           | `kinds` and `relationships`, each old id → what to write now (`${alias}` stands for the alias, as in `fragments`), for kinds a version renamed                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                               |
| `dependencies`      | libraries composites build on, `name` → range                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                |

A shape's or composite's `kind` (the kind of the element the palette adds for it) names one of
the library's own kinds when it has one by that name, else a built-in kind.

## Element kinds

The DSL builds in twelve element kinds (`person`, `system`, `container`, `component`,
`database`, `queue`, `process`, `decision`, `start`, `end`, `group` and `port`), and the base
`note`, which no element is but a kind drawn as a note (a comment) is built on. A library
adds more under `kinds`, and documents use them through the alias; UML's, BPMN's, ER's and the
flowchart's are the built-in `uml`, `bpmn`, `er` and `flowchart` libraries' kinds:

```
import "team-shapes@^0.1" as team

model {
  lb = team:edge "Load balancer"
  orders = team:topic "Orders"
  lb -> orders
}
```

A kind gives its elements their look; everything else (labels, classifiers, children, ports,
relationships, views) works as for any element.

- **Shape.** `shape` draws them with a drawing of the library (sized and labelled like a `shape`
  reference); `base` with a renderer base shape (`hexagon`, `cylinder`, …). With both, `base` is
  the outline layout clips edges to and the exporters draw. A style block's `shape` wins.
- **Colours.** `fill`, `stroke` and `fontColor` are the kind's own look, as a declared kind's
  are: they draw over the theme's rules (its rule for the kind or for `tag "external"` too), and
  the document's style blocks draw over them.
- **Drawing.** `style` holds element style keys the kind draws with, under the document's style
  blocks: the `uml` library's interface has `fontStyle 0` for its plain name, its final node
  `strokeWidth 4` for its ring, and the `bpmn` library's pool and lane `horizontal 0` for their
  name down the side. The renderer and the exporters draw the rest of UML's and BPMN's
  notation (solid activity nodes, the BPMN types), and the flowchart link's zig-zag, by the
  kind's name in its library, so it does not matter which alias a document gives the library.
- **Built on.** `kind` names another kind of the library this one is built on: its facts and
  its look reach this one, and style rules and `include` for that kind reach its elements
  (`style bpmn:event { … }` reaches every BPMN event). An `abstract` kind is only built on: an
  element of it is an error that lists the kinds to write.
- **Facts.** `facts` are what its elements state about themselves (`trigger timer`), as in
  [DSL reference](dsl/README.md); a kind built on another has its facts too.
- **Drawing.** `drawing` puts the kind's notation together from the library's `parts`, by its
  elements' facts: `width` and `height` (the box the parts are drawn in), `labelPosition`
  (`inside`; else the name goes underneath), `row` (`x`, `y` and `step`: where markers along an
  edge are centred and how far apart) and `layers`, drawn in order. A layer's `part` names a part,
  or with `{fact}` in it the part for the fact's value (`marker_{trigger}` is `marker_timer` for
  `trigger timer`; a value with no part of its own draws nothing, and since a part's name says
  its value up to the next `_`, `marker_timer_filled` is no `marker_{trigger}`); `if` draws it
  only for those values (`{"interrupting": "false"}`, a value or a list), `unlessStyle` not when
  the element's style has that value (`{"gatewayMarker": "0"}`; an on/off key takes `"1"` or
  `"0"`, as in a kind's style), and `row: true` puts it in the row. `lib build` checks that the facts a layer
  names are the kind's own or those of a kind it is built on. An element of the kind that has
  children is drawn as a boundary around them with the drawing, 24 × 24, in its top left corner
  and its name after it (an `aws:region`'s flag, a `gcp:gke`'s icon), unless the drawing's
  `labelPosition` is `inside` or a style block gives the element a `shape`. Such a frame has
  square corners unless its style says `rounded`.
- **Sitting on another element.** `on: true` says its elements sit on another element's edge
  (`bpmn:boundary … on review`): one without `on` gets a warning, and so does an element with `on`
  of another kind built on the same kind, which says to write this one.
- **Size.** `width` and `height`, given together, are the size its elements are drawn at when a
  view sets none (`size a 40, 40` wins): the `uml` library's lollipop is 24 × 24. A kind built on
  `port` (`"kind": "port"`) with a size is a symbol on its owner's edge with its name beside it, as
  the `uml` library's pins are; without one, a shape other than `port` holds its name.
- **No name.** `hideName: true` draws its elements without a name unless one is written: a `uml`
  initial node is `begin = uml:initial`, and `begin = uml:initial "Start"` shows Start.
- **The kind under the name.** `kindLabel: true` draws the kind's `label` in the classifier line
  under its elements' names, before their classifiers:
  `db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"` draws Orders over
  `[Cloud SQL: PostgreSQL 15]`. An element whose name is not written (`db = gcp:cloudsql`), or is
  the label, draws the label once, as its name. The library's kinds built on it draw their own
  label unless they set `kindLabel: false`; a document's kind built on it draws the library
  kind's. A notation can turn it on or off for its drawing, and a document's style blocks for
  its elements, with all the kind's text (`style gcp:cloudsql { kindText false }`, see
  [freeform](dsl/freeform.md)). The label takes the place of the
  kind's `stereotype` beside a boundary's written name, and a box with compartment lines, which
  says its classifiers as a class does, draws no label. `lib build` warns about a kind that
  draws its label and has a stereotype (its own or its direct base's) or compartments (its own
  or those it is built on), and about one without a `label` of its own, whose id would be drawn,
  capitalised; so it does for a kind that draws its label only in a notation, which turns it on
  for the kind or for one it is built on.
- **Compartments.** `compartments` lists the compartments its elements draw, in order: each is a
  name (`"slot"`) or `{ "name", "title", "keepEmpty", "placement" }`. A line is written with
  the compartment's name (`slot "id = 42"`), and a word the kind has no compartment for is an
  error. `title` heads the compartment in italics (`"extension points"`), `keepEmpty: true` draws
  it even without lines (a class's attributes), and `placement: "corner"` draws it in a dashed
  box in the top right corner (a class's template parameters; one compartment at most). A name
  cannot be another clause's (`classifier`, `tag`, `on`, …), an end's fact (`composite`, …) or a
  style key (`fill`, …). See [Compartments](dsl/compartments-and-ends.md#compartments).
- **Closed.** `closed: true` makes an element's children its definition: a view of everything
  (`*`, and a kind or tag there) leaves them out and draws the element as itself, and a
  `view … of` the element draws them. A view that names one of them shows it. The `flowchart`
  library's predefined process is closed: the main chart draws the call, and a view of it the
  subroutine.
- **Containing others.** `canContain: false` says that its elements can't contain other
  elements, as an actor or a decision can't: declaring one inside is an error, the importers
  write a shape drawn inside one beside it, and the canvas drops nothing into one. Left out, the
  kind it is built on decides, and `true` lets a kind contain others though its base can't (not
  a kind of port, which holds nothing). The built-in `person`, `decision`, `start`, `end` and
  `port` can't. A port sits on an element's edge and is not contained in it, so an element that
  can't contain others can have ports. In the libraries that come with DiaDraw these can't:
  `uml`'s `actor`, `usecase`, `interface`, `action`, `sendsignal`, `acceptevent`, `accepttime`,
  `callbehavior`, `association`, `collaborationuse`, `objectnode`, `parameternode`,
  `expansionnode`, `generalizationset`, `comment`, `constraint` and the symbols that control a
  flow or a state (`initial`, `final`, `fork`, `decision`, `shallowhistory`, …); `bpmn`'s
  events, gateways, tasks, `callactivity`, data, `message`, `annotation`, `choreographytask`,
  `callchoreography`, `conversation` and `callconversation`; `flowchart`'s kinds but `loop` and
  `predefined`; `cmmn`'s tasks, `milestone`, event listeners, criteria and `annotation`; `er`'s
  `category` and `arc`; and `dmn`'s kinds but `decisionservice` and `group`. The services of
  `aws` and `gcp` can, since a VPC holds subnets and a deployment runs in a service.
- **Tables and rows.** A kind on the base shape `table` draws its elements, when all their
  children are drawn as `row`s, as a table: the name in a header and each child under it as a
  row, which the layout does not place as a box of its own (a port on the table does not count;
  a table with any other child, or with a port on a row, is an ordinary container). A kind on
  `row` is such a row: its name on one line, its classifiers on the right, and a column for its `marks`: what the row shows for a fact it states
  (`"marks": { "key": { "text": "PK" } }` shows `PK` for a row that states `key`; a mark
  without a `text`, `"alternate": {}`, shows the fact's value, `AK1` for `alternate "AK1"`). A
  row's own children are rows of the same table, set in. A line written to a row leaves the table
  from that row's side, also when the line is drawn as connectors. Neither takes compartment
  lines: a table's rows, and the rows set in under a row, are elements inside it, so a
  compartment on such a kind is a warning and a line in one an error. The `er` library's entity and attribute are drawn this
  way. A notation can put a table's key rows first, above a line (`keyArea`, [Notations](#notations)).
- **Category sets and exclusive arcs.** A kind on the base shape `category` is drawn from the
  lines `in` its elements, as a circle between the element they share and their other ends (see
  [the DSL reference](dsl/ports-and-groups.md#category-sets-and-exclusive-arcs)). Its circle takes its marks from
  the facts the kind declares, written or their defaults: `o` when `overlap` is `overlapping`
  (else `d`), and a double stem when `complete` is `true`; a kind that declares neither draws `d`
  and a single stem. A kind on `arc` is drawn across its lines near the element they share and
  takes no room in the layout. The `er` library's `category` and `arc` are drawn this way.
- **Fact looks.** `factStyles` gives the element style keys a fact adds to the kind's look when
  an element states it and it is not `false`, under the style blocks:
  `"factStyles": { "key": { "fontStyle": "4" } }` underlines a key attribute's name.
- **Facts.** `facts` declares what an element of the kind may state
  (`"key": { "type": "bool", "default": false }`), which a document writes as clauses
  (`key true`, `alternate "AK1"`): see [Facts](#facts) below.
- **Stereotype.** An element of the kind that has children draws as a boundary labelled
  `Name [stereotype]`. A `uml` kind draws it as its keyword, `«device»` over the name, with or
  without children.
- **What it owns.** `owns`, a list of the library's kinds, is all an element of the kind may have
  inside it (a kind built on one of them counts too); anything else declared inside one is an
  error that shows the `in` to write instead. The `bpmn` library's lane has `"owns": ["lane"]`:
  a lane owns its child lanes, and its flow nodes stay in the pool and say `in` the lane. An
  element `in` such a group gets a warning when it is not declared directly in the group's owner,
  is in two groups of one owner, or is in a group and the group that holds it. The language checks
  `owns` for the built-in libraries only.
- **Where they show up.** The language server completes `alias:` kinds after `=` and warns
  about kinds the library does not have (at the kind); `diadraw check` and `render` warn the same
  way; the web palette lists them under _Kinds_, and adding one declares an element of that
  kind.

Kinds stay qualified in the model (`team:topic`), so a document keeps them when it is printed.

A shape whose manifest entry has a `kind` is a kind as well, drawn with that shape:
`db = team:store "Orders"` is a database. A kind or relationship kind the library lists under
`renamed` is an error that shows what to write now (`"bpmn:user_task" was renamed: write
bpmn:usertask`). A kind's `kind` says the kind it is built on, a built-in kind or another of the
library's (`"merge": { "kind": "process", "base": "merge" }`, `"tape": { "kind": "data", … }`):
a style block or a selector for that kind reaches it, as for a declared kind, and without a `base`
or `shape` of its own it draws like that kind: the nearest `shape` up the kinds it is built on,
and the nearest outline for layout and the exports. It also takes, as a declared kind does, the
compartments of the library's kinds it is built on (before its own; one it repeats keeps the
base's place, and `lib build` warns about it), and their nearest `width` and `height`,
`hideName` and `kindLabel` when it gives none. A document can also declare kinds of its own, on a
library's or a built-in base ([DSL reference](dsl/styles-and-themes.md#your-own-kinds)).

### Facts

A kind, a shape that draws a kind, a relationship kind and `plainRelationship` can declare
`facts`: clauses its elements or lines state (`trigger message`, [DSL reference](dsl/libraries-and-facts.md#kind-facts)).
Each fact is a name and either the `values` it takes or a `type`, with an optional `default` and
`description`:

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

- `type` is `bool` (`true` or `false`), `text` (a text in quotes), `element` or `elements` (one
  element per clause, the clause repeated). `values` are words; a fact has `values` or a `type`.
- `default` is one of the `values`, `true` or `false` for a bool, a string for a text; an element
  fact has none.
- A fact's name is an identifier, not a clause of the language (`on`, `tag`, `shape`, `style`,
  `classifier`, `in`, `source`, `compartment`, …), not an end's fact (`navigable`, `not`,
  `composite`, `shared`, `owned`, `qualifier`), not `attribute` or `method` (reserved for
  compatibility), and not a style key, an element's or a line's (`fill`, `dashed`,
  `participant`, …), which is a look. An `elements` fact has a singular name, as it is written
  once per element.
- A kind built on another (a shape's `kind`, a document's declared kind) has the facts of every
  kind in its line, the nearest first.
- A text fact and a compartment's line are both written `name "text"`, so no kind has a fact and
  a compartment of one name, counting the kinds it is built on. Which one a clause is comes from
  the kind: its fact if it declares one of that name, otherwise its compartment.
- `lib build` and `lib add` report a fact without `values` or `type`, an unknown type, a value
  listed twice, a default the fact does not take, a clause's name and a style key's, and a fact
  and a compartment of one name in a kind's line.

`lib build` reads the SVG files, sanitises them, inlines everything into one bundle
(`format: "diadraw-library"`, `formatVersion: 1`), and checks that every fragment parses. A
`.ddlib` is that bundle, gzipped.

Sanitising reads each drawing into an allowlist of SVG elements and attributes (shapes, groups,
gradients, patterns, clip paths, masks, markers, text and filter primitives) and writes it back in
one escaped form. Everything else goes: scripts, event handlers, styles (the `style` attribute
keeps presentation properties only), `foreignObject`, animation, and every URL but same-document
references (`#id`, `url(#id)`) and PNG, JPEG, GIF or WebP images embedded in an `<image>`; quoted
CSS strings only in font families. Ids are prefixed per shape so icons on one page do not clash. A
bundle may come from anyone, so DiaDraw sanitises each drawing again when it draws it, on every
platform, with its ids prefixed again (`lib-<alias>-<shape>-`), and keeps only plain colours
(`#rgb` to `#rrggbbaa`, or a name) in a library's `colors`.

## Notations

Some diagrams are drawn several ways from the same model: an ER model with crow's feet, the Chen
way or in IDEF1X. A library draws its kinds its own way (its `kinds` and `relationships`), and can declare
other ways under `notations`, which a view picks with `notation alias:id`
([DSL reference](dsl/libraries-and-facts.md#notations)):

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

- A notation's entry for a kind is laid over the kind's own: the keys it gives win, and its
  `style` keys win one by one, so a notation writes only what it draws differently. A kind it
  does not list keeps its own drawing in that notation, and a kind built on one it draws (`kind`)
  takes that drawing as it takes the kind's own.
- A relationship kind's entry takes `style` (laid over key by key), `endArrows`, `sourceArrows`,
  `factStyles`, `participation`, `node` and `nest` (each replaced whole): `"endArrows": {}` draws
  no crow's feet, so each end's multiplicity is written as text. The ends a relationship kind
  presets, its `targetFacts` and its `participationEnd` stay its own.
- Some drawings change which boxes and lines a view draws, not only how they look. They are a
  notation's only, as the library's own drawing is the model's, so `lib build` reports them on a
  kind. A kind's entry takes:
  - `attached: true`: an element of the kind is drawn outside its parent and joined to it by a
    plain line (Chen's attribute ovals round their entity; an attribute's own parts round the
    attribute, beside it);
  - `hidden: true`: the kind is not drawn and its children go to its parent (Barker draws no
    category set), unless something the view draws needs it: a line or connector that ends on
    it or is in it, or an element in it or on it. Then it is drawn as usual, so nothing the view
    shows is lost;
  - `keyArea`, on a table: the rows stating that fact come first, above a line across the table
    (IDEF1X's primary key area); `lib build` warns when no kind of the library declares the fact.
- A relationship kind's entry takes:
  - `node`: a kind of the library (`"node": "relationship"`), whose drawing in the notation the
    line takes: it is drawn as an element of that kind between its ends, labelled with the line's
    label and stating its facts (an identifying line's diamond is double, as Chen's relationship
    kind draws `identifying`), with a line to each end that keeps the end's multiplicity and role.
    A line to the line goes to the node, and a note `on` it is attached to the half towards its
    source;
  - `nest: true`: its source is drawn inside its target, and the line is not drawn, where both
    have the same parent, the target has no children of its own (a supertype with attributes
    keeps its table) and the line shows nothing of its own (no label, classifier, tag, style,
    end clause, style block naming it, note `on` it or line to it) and is in no set something
    else needs (a note `on` it, or another of its lines kept drawn). Otherwise the line is drawn,
    and so is its category set, with all its lines;
  - `participation: true`: the relationship's end (`participationEnd`) shows Chen's
    participation, a double line for `1..*`, nothing for `0..*` and a `(min,max)` pair for the
    rest.
- The model is not changed: the document, the outline and the inspector keep its elements and
  lines, and the canvas does not move what only the notation draws (their ids start with `~`,
  which no document can write). The view's layout is that of the drawing, so a view is laid out
  again when another notation is picked.
- The draw.io export writes a view drawn in a notation that uses any of these, or styles a fact a
  `targetFacts` gives, in the library's own drawing (as if the view had no `notation`), since
  draw.io's cells are the model's elements and lines and their facts; `diadraw render` says so
  in a note. A view whose notation only changes looks keeps them.
- A notation draws the library's own kinds and relationship kinds only, and changes nothing about
  what a kind is: a kind's label, description, category, keywords and stereotype, what it is built
  on (`kind`), its facts, its compartments, `closed` and `canContain`, and a relationship kind's label,
  description, ends and facts, stay theirs (in a notation they are an error), and style rules and
  `include` pick its elements as before.
- `lib build` and the core check the entries: each must name a kind or relationship kind of the
  library, with the same keys and types a kind takes, checked with the kind it is laid over (a
  mark or a fact's look names a fact of the kind, and marks need a kind drawn as a row).
- `LibrarySet::notations()` lists them for pickers, `notation_problem()` says why a view's
  `notation` cannot be drawn, and the renderer's `LibraryArt::notations` gives a view's art
  (`notation_art`).

## Licences

Every library carries a licence, and `lib build`, `lib add` and the built-in generator check it:

| Status       | When                                                                                                                                                                                    | Effect                                   |
| ------------ | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------- |
| `allowed`    | every term of one alternative is on the allow-list (MIT, MIT-0, Apache-2.0, BSD-2/3-Clause, ISC, 0BSD, CC0-1.0, CC-BY-4.0, Unlicense), no extra terms; or original work of this project | can ship with DiaDraw                    |
| `restricted` | allowed licences with `licenseNotes`                                                                                                                                                    | warning; fine for local use, not shipped |
| `disallowed` | non-commercial, no-derivatives, copyleft (CC-BY-NC/ND, GPL, AGPL, LGPL, SSPL, BUSL) in every alternative                                                                                | `lib build` fails                        |
| `unknown`    | anything else                                                                                                                                                                           | warning                                  |

There are two vendor exceptions, each allowed for one built-in library only (its name, the
vendor's page as its source, no extra terms): `LicenseRef-AWS-Architecture-Icons` for `aws` and
`LicenseRef-Google-Cloud-Icons` for `gcp`. AWS and Google publish their icons for diagrams with no
licence of their own, and the libraries ship them as published (see the [`aws` and `gcp`
libraries](#built-in-libraries)). In any other library they are `unknown`. Only `allowed` libraries are built from
`assets/builtin/` into the built-ins. draw.io's stencil
sets are `restricted` and are not shipped at all (see [draw.io stencils](#drawio-stencils) and
[docs/decisions/drawio-stencils-are-not-shipped.md](decisions/drawio-stencils-are-not-shipped.md)).

## Built-in libraries

Sources are in `assets/builtin/`; `node tools/gen/builtin_libraries.mjs` (after
`npm run build -w @diadraw/wasm`) builds them with the core and writes one
`src/library/src/builtin/<name>.inc` per library, its JSON one value per line, and
`src/library/src/builtin_libraries.inc`, which includes them and lists each with its name,
version and description, and its kinds with their labels and categories; the core compiles them in. Changes to different libraries, or to
different kinds of one library, then merge without conflicts. The core reads a built-in library
only when a document or a host first asks for it, so a document that uses none pays nothing for
them, and listing them, or the kinds the apps' Add offers, reads only that list.

- **`c4`**: the C4 model's kinds that are not built in. C4's abstractions are: `person`,
  `system`, `container` and `component`, with `database` and `queue`, the level coming from
  nesting and an external element being `tag "external"`. The library adds:
  - `c4:browserapp` and `c4:mobileapp`, containers that run on the user's device (built on
    `container`, so `style container` and `include container` reach them), drawn with the
    library's browser and phone artwork;
  - `c4:environment`, a deployment environment, drawn as a boundary round its nodes;
  - `c4:node`, a deployment node, nested freely, its technology its classifier, with the fact
    `instances` (text: `"3"`, `"1..N"`), drawn `x3` in its bottom right corner;
  - `c4:infrastructure`, a DNS service, load balancer or firewall;
  - `c4:instance`, a running copy of a system, container, database or queue, with the fact `of` (the
    element it is an instance of). It is drawn as that element (its kind, shape and colours, name,
    classifiers, description, and its tags before the instance's own), except where the instance
    says its own; written without a name, it takes the element's. A selector picks it as written, by
    `c4:instance`, a kind declared on it and its own tags, so `include container` brings in the
    containers and not their instances. It is styled as that element is, then by the look of a kind
    declared on it and the blocks for its own kinds, tags and name over that, in their usual order;
    a block's kind and tag must both be the instance's own (`style c4:instance tag "hot"`). A
    draw.io export keeps an instance as written, for now, but labelled with the name it is drawn
    with. An instance with no `of`, or of something else, is a warning; written without a name, one
    of no element (or of another instance) is drawn with none (its kind's `hideName`). A view draws
    a line between two instances in one environment for each line between what they are instances of
    (or the first between elements inside those), with its label, classifiers, kind, tags and look:
    the lines between instances are drawn, not written. A line written between instances, or from an
    infrastructure node, is drawn as written.

  ```
  import "c4"

  model {
    bank = system "Internet banking" {
      api = container "API" classifier "Java"
    }
    live = c4:environment "Live" {
      web1 = c4:node "bigbank-web" classifier "Ubuntu 22.04" instances "4" {
        api = c4:instance of bank.api
      }
      lb = c4:infrastructure "Load balancer" classifier "F5"
    }
    live.lb -> live.web1 "forwards to" classifier "HTTPS"
  }
  ```

  C4's kinds write their type with their technology, `[Deployment Node: Ubuntu 22.04]` (see
  classifiers in [DSL reference](dsl/README.md#example)). Its shapes (person, software system, container,
  component, database, queue, web browser and mobile app, each also external where C4 has one)
  are looks, `style db { shape c4:database }`, not kinds: `c4:person_ext` and the others are
  errors that show what to write (`person … tag "external"`, `database`, `c4:browserapp`). A
  "service with database" composite; "system context" and "web, API and database" fragments.
  Mappings: the C4-PlantUML macros (`Person`, `System_Ext`, `ContainerDb`, `ComponentQueue`,
  `Deployment_Node`, `Node`, …) and the Structurizr shapes (`WebBrowser`, `Cylinder`, `Pipe`, …).
  The Structurizr importer writes a workspace's deployment model as these kinds, and the
  C4-PlantUML importer a `Deployment_Node` or `Node` as a `c4:node` with its type as its
  technology.
  Original artwork.

- **`aws`**: AWS's services and resources as kinds, drawn with AWS's architecture icons (the
  icon package of 31 July 2026): `db = aws:dynamodb "Orders"`. A kind's id is AWS's name in lower
  case without spaces or punctuation and without a leading "Amazon" or "AWS" (`aws:lambda`,
  `aws:apigateway`, `aws:cloudfront`, `aws:stepfunctions`), and where AWS's own short name is what
  everyone writes, that name: `aws:s3`, `aws:s3glacier`, `aws:sqs`, `aws:sns`, `aws:ses`,
  `aws:ecs`, `aws:eks`, `aws:ecr`, `aws:iam`, `aws:kms`, `aws:vpc`, `aws:elb`, `aws:ebs`,
  `aws:efs`, `aws:msk`, `aws:mwaa`, `aws:dms`, `aws:cli`, `aws:cdk`, `aws:evs`, `aws:flink`,
  `aws:prometheus` and `aws:grafana`. Each is built on a built-in kind, so `include database` and
  `style container` reach it: data stores on `database` (RDS, Aurora, DynamoDB, S3, EBS, EFS, …),
  messaging on `queue` (SQS, SNS, MQ, EventBridge, Kinesis, MSK, …), what runs your code on
  `container` (EC2, Lambda, ECS, EKS, Fargate, App Runner, Step Functions, …), and the rest on
  `component`. The classifier stays yours (`classifier "MySQL 8"`).
  - **Services.** There are 302, one for each service icon, with AWS's 26 categories as their
    categories. A service is drawn with its icon, a glyph on a tile in its category's colour, its
    name underneath and the service under that (`kindLabel`): Orders over `[Amazon RDS: MySQL 8]`.
    A resource draws its own label the same way.
  - **Resources.** There are 445, one for each resource icon that is a thing of its own. A
    resource's id is its service's id and the resource's name run together (`aws:ec2instance`,
    `aws:s3bucket`, `aws:lambdafunction`, `aws:iamrole`, `aws:auroramysqlinstance`,
    `aws:iotthingfreertosdevice`, `aws:iotgreengrasscomponent`, `aws:route53hostedzone`), and it
    is built on its service's kind, so a bucket is a database as S3 is. AWS's general icons are
    resources of no service (`aws:client`, `aws:internet`, `aws:officebuilding`, `aws:server`, …).
    Where an id would be a service's, it ends in `resource`: `aws:cloudmapresource` is Cloud Map's
    resource called Resource.
  - **Other looks are shapes.** An icon that draws something that is a kind already is a shape a
    style block picks, not a kind: AWS's alternate icons (`aws:aurorainstancealternate`,
    `aws:internetalt1`, …), the resource icons that draw a service again
    (`aws:ec2autoscalingresource`, `aws:s3onoutpostsresource`, `aws:cloud9resource`,
    `aws:managementconsoleresource`, `aws:iotlambdafunction`), the general Database and Shield
    icons (`aws:database`, `aws:shieldresource`), and AWS's person icons (`aws:user`, `aws:users`,
    `aws:authenticateduser`): `style db { shape aws:aurorainstancealternate }`,
    `style customers { shape aws:users }` for a `person`. Writing one as a kind gets a note that
    says so.
  - `aws:service` is a service the library does not list: its fact `category` (one of the 26
    category ids, such as `compute` or `databases`) picks the icon, and its classifier names it.
    Its default, `other`, draws a plain tile of DiaDraw's own.
  - **Groups.** AWS's groups are kinds built on `group`, drawn as AWS draws them: an outline in
    the group's colour, dashed where AWS dashes it, square corners, and the group's icon in the
    top left corner where AWS gives it one: `aws:cloud`, `aws:region`, `aws:availabilityzone`,
    `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`,
    `aws:autoscalinggroup`, `aws:ec2instancecontents`, `aws:servercontents`,
    `aws:corporatedatacenter`, `aws:spotfleet` and `aws:iotgreengrassdeployment`. They hold what
    is written inside them, or what names them with `in` (a subnet is in an Availability Zone and
    a VPC). A VPC, an Elastic Beanstalk environment, a Step Functions workflow or an IoT
    Greengrass core is its service with children, drawn in AWS's group colour with the service's
    icon in the corner and the service after its name unless it has a classifier:
    `Shop [Amazon Virtual Private Cloud]`. Any other grouping is a plain `group`.
  - The theme `aws:amazon` draws lines and their labels in AWS's Squid Ink, any other frame (a
    plain `group`, a system with children) in AWS's generic group's grey, and a plain `group`
    dashed with square corners, as AWS draws its generic group.
  - **draw.io.** The draw.io import reads draw.io's AWS icons, resource shapes and groups (its
    aws4 palette, and the legacy aws3 one) as these kinds, and its Availability Zone and security
    group boxes as those groups, holding the boxes drawn inside them; the export writes the kinds
    back as draw.io's AWS shapes. See [draw.io's AWS shapes are read as the aws
    kinds](decisions/drawios-aws-shapes-are-read-as-the-aws-kinds.md).

  ```
  import "aws"

  model {
    cloud = aws:cloud "AWS Cloud" {
      eu = aws:region "eu-west-1" {
        vpc = aws:vpc "Shop" {
          az = aws:availabilityzone "eu-west-1a" {
            web = aws:ec2instance "Storefront"
            db = aws:rds "Orders" classifier "MySQL 8"
          }
        }
        orders = aws:sqs "orders"
        fn = aws:lambda "Fulfilment"
      }
    }
    users = person "Customers"
    users -> cloud.eu.vpc.az.web
    cloud.eu.vpc.az.web -> cloud.eu.vpc.az.db
    cloud.eu.vpc.az.web -> cloud.eu.orders "order placed"
    cloud.eu.orders -> cloud.eu.fn
  }

  style users { shape aws:users }

  view shop {
    include **
    theme aws:amazon
  }
  ```

  The icons are AWS's, as AWS publishes them for diagrams; they carry no licence of their own, so
  the library's licence is `LicenseRef-AWS-Architecture-Icons`, which the licence check allows for
  this library only (`assets/builtin/aws/NOTICE`). `node tools/gen/aws_library.mjs` writes the
  library from AWS's icon package and `tools/gen/aws_catalog.json`.

  Imports write these kinds. The PlantUML importer reads the macros of the standard library's
  `awslib10` and `awslib14` sets (`awslib` is `awslib14`) and of aws-icons-for-plantuml by its
  `AWSPuml` URL or a local copy: `Lambda(fn, "Handler")` is `fn = aws:lambda "Handler"`, a
  group macro holds what is written inside it (`VPCGroup(vpc, "Shop") {` is an `aws:vpc` with
  children, `AWSCloudGroup(cloud)` without a label is titled AWS Cloud), and AWS's generic groups
  are the built-in `group`. A third argument that only repeats the service's name is dropped, any
  other is the classifier. Another look of a kind is that kind with the shape: `Users(u, "Customers")`
  is a `person` with `style u { shape aws:users }`, an alternate icon its kind with the alternate
  shape. A service AWS has renamed is today's (`KinesisFirehose` is `aws:datafirehose`); one it
  has retired (`OpsWorks`) and a category icon (`Analytics`) import as `aws:service` with its
  category, the retired service's name its classifier; an EC2 instance type is an
  `aws:ec2instance` whose classifier is the type (`EC2C5Instance` is `classifier "C5"`). The
  Structurizr importer reads an element tagged by Structurizr's AWS themes
  (`Amazon Web Services - Lambda`) as its kind, and drops the tag; a tag for a person icon gives
  the element AWS's shape and keeps its kind (a person's too), an instance stays an
  instance of what it was, and a deployment node that says how many `instances` it has stays a
  `c4:node`. `node tools/gen/aws_import_names.mjs` writes the names from
  `tools/gen/aws_import_names.json`, which places every macro and tag of those sets. The
  macros of the standard library's older `aws` set, written in capitals, are read the same way:
  `LAMBDAFUNCTION(fn, "Handler")` is `fn = aws:lambdafunction "Handler"`, its large icon
  (`LAMBDAFUNCTION_LARGE`) and its name with the category (`MESSAGING_AMAZONPINPOINT`) too; what
  the macro takes after the label is PlantUML's element type, which is dropped. An RDS engine's
  icon is `aws:rds` with the engine as its classifier (`MYSQLDBINSTANCE` is `classifier "MySQL"`).
  A macro that two of the set's files define is the one the diagram includes before it (`TOPIC`
  is `aws:snstopic` after `!include <aws/Messaging/AmazonSNS/topic/topic>`, `aws:iottopic` after
  IoT's), the later if it includes both; with neither included, `TOPIC` is SNS's topic, `RULE`
  CloudWatch's, `STACK` CloudFormation's, `INSTANCES` EC2's, `PERMISSIONS` IAM's and
  `LAMBDAFUNCTION` Lambda's. AWS's generic groups keep the colour
  aws-icons-for-plantuml gives them: a `group` with that `stroke` (`GenericBlueGroup` is
  `#C925D1`), drawn solid, but for the plain `GenericGroup`, which keeps the group's dashes.

  `plantuml-aws`, which drew PlantUML's AWS names as icon boxes, was retired for this library:
  `import "plantuml-aws@…"` is reported as a missing library, with a warning that names `aws`.

- **`drawio-*`**: draw.io's 204 stencil sets. They are restricted and not shipped, only read from a
  copy you point at; see [draw.io stencils](#drawio-stencils).
- **`gcp`**: Google Cloud's products as kinds, one for each of the 205 products in Google's
  guide "Google Cloud product icons" (May 2026), with the guide's 26 categories as their
  categories: `db = gcp:cloudsql "Orders"`. A kind's id is the product's name in lower case
  without spaces or punctuation and without a leading "Google" or "Google Cloud"
  (`gcp:cloudrun`, `gcp:bigquery`, `gcp:pubsub`, `gcp:spanner`), and seven long names are
  shortened, six as Google abbreviates them: `gcp:gke`, `gcp:iam`, `gcp:kms`, `gcp:vpc`,
  `gcp:secops`, `gcp:managedad` and `gcp:fleetrouting` (Cloud Optimization AI Fleet Routing API). Each is built on a built-in kind, so `include database` and `style container`
  reach it: data stores on `database` (Cloud SQL, Spanner, BigQuery, Cloud Storage, …), Pub/Sub
  and Cloud Tasks on `queue`, what runs your code on `container` (Compute Engine, Cloud Run,
  Cloud Functions, App Engine, GKE, Dataflow, …), and the rest on `component`. The classifier
  stays yours (`classifier "PostgreSQL 15"`).
  - A product is drawn with Google's icon, its name underneath: the 19 core products with their
    own four-colour icons, every other product with its category's two-colour icon, as Google's
    icon system has it. Under the name it draws the product (`kindLabel`), before the
    classifiers: Orders over `[Cloud SQL: PostgreSQL 15]`. An unnamed one, `db = gcp:cloudsql`,
    draws Cloud SQL once.
  - `gcp:product` is a product the library does not list: its fact `category` (one of the 26
    category ids, such as `networking` or `databases`) picks the icon, and its classifier names
    it. Its default, `other`, draws a plain tile of DiaDraw's own.
  - Google Cloud's boundaries are kinds built on `group`, filled as Google's zone palette fills
    them: `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`,
    `gcp:instancegroup` and `gcp:pod`. They hold what is written inside them, or what names them
    with `in`. A VPC network or a GKE cluster is its product with children, drawn as a boundary
    as any element with children is, with its icon in the corner and the product (and its
    classifiers) after its name: `Prod [Google Kubernetes Engine]`. The frame is sized to what it
    holds, not to its title, so a long title can run past it. A user is a `person`, an outside
    system `system tag "external"`, a data centre `group tag "on-premises"`.
  - The theme `gcp:google` draws Google's colours: lines blue, grey with `tag "secondary"`,
    green with `tag "success"`, red with `tag "failure"` and dotted with `tag "optional"`, and
    an external system's fill.

  ```
  import "gcp"

  model {
    shop = gcp:project "shop-prod" {
      eu = gcp:region "europe-west1" {
        web = gcp:cloudrun "Storefront"
        db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"
        orders = gcp:pubsub "orders"
      }
      bq = gcp:bigquery "Analytics"
    }
    shop.eu.web -> shop.eu.db
    shop.eu.web -> shop.eu.orders "order placed"
    shop.eu.orders -> shop.bq tag "secondary"
  }

  view shop {
    include **
    theme gcp:google
  }
  ```

  The icons are Google's, as Google publishes them for diagrams; they carry no licence of their
  own, so the library's licence is `LicenseRef-Google-Cloud-Icons`, which the licence check allows for
  this library only (`assets/builtin/gcp/NOTICE`). `node tools/gen/gcp_library.mjs` writes the
  library from Google's two ZIPs and `tools/gen/gcp_catalog.json`.

  Imports write these kinds. The PlantUML importer reads the macros of the standard library's
  `gcp1` and `gcp2026` sets and of the older gcp-icons set (`CloudRun(api, "API")`,
  `Cloud_SQL(db, "Orders", "PostgreSQL")`) as their products, `gcp:cloudrun` and `gcp:cloudsql`;
  a third argument that only repeats the product's name is dropped, any other is the classifier.
  A product Google has retired (`CloudTestLab`) and a category icon (`Networking`) import as
  `gcp:product` with its category, the retired product's name its classifier. The Structurizr
  importer reads an element tagged by Structurizr's Google Cloud themes
  (`Google Cloud Platform - Cloud Run`, `Google Cloud - Cloud Run`) as its kind, and drops the
  tag; an instance stays an instance of what it was, and a deployment node that says how many
  `instances` it has stays a `c4:node`. `node tools/gen/gcp_import_names.mjs` writes the names
  from `tools/gen/gcp_import_names.json`, which places every icon file of those sets.

  `plantuml-gcp`, which drew PlantUML's Google Cloud names as icon boxes, was retired for this
  library: `import "plantuml-gcp@…"` is reported as a missing library, with a warning that names
  `gcp`.

- **`plantuml-azure`, `plantuml-kubernetes`, `plantuml-tupadr3`, `plantuml-office`,
  `plantuml-cloudinsight`, `plantuml-logos`, `plantuml-material`, `plantuml-elastic`,
  `plantuml-osa`, `plantuml-cloudogu`, `plantuml-ibm`, `plantuml-archimate`**: the PlantUML
  standard library's icon sets as open libraries. Their `plantuml-include` and `plantuml-local`
  mappings are how the PlantUML importer recognises `!include <azure/…>`, the usual URLs and
  vendored copies; an icon macro such as `AzureFunction(fn, "Handler")` imports as
  `style fn { shape azure:AzureFunction }` with `import "plantuml-azure" as azure`.
  The icons themselves are not included (their licences vary), so these shapes draw as icon
  boxes.

- **`uml`**: UML's element kinds, about 55 of them, for classifiers (`class`, `datatype`,
  `enumeration`, `component`, …), packages and profiles, comments and constraints, deployment
  (`node`, `device`, `artifact`, …), state machines (`state`, `region`, the pseudostates) and
  activities (`action`, `acceptevent`, `inputpin`, `partition`, …) and use cases
  (`book = uml:class "Book"`); and its 25 relationship kinds with their drawing, from
  `associates`, `inherits` and `composes` to the keyword dependencies (`imports` draws
  «import»), `extends`, `includes`, `transition` and `controlflow`
  (`book -[uml:inherits]-> item`). [The DSL reference](dsl/semantics.md) lists them all.
  The PlantUML and draw.io importers write them, with the `import`.
- **`flowchart`**: the flowchart symbols of Ecma-4, ISO 5807 and draw.io's palette, as 27 element
  kinds (`import "flowchart" as fc`, `read = fc:data "Read record"`). The operations
  `predefined`, `preparation`, `manual`, `auxiliary`, `merge`, `extract`, `collate`, `sort` and
  `delay` are built on the built-in `process`; the media `document`, `documents`, `manualinput`,
  `card`, `carddeck`, `cardfile`, `papertape`, `tape`, `drum`, `disk`, `internal`, `stored`,
  `offline` and `display` are built on the library's `data`; and `parallel`, `loop` and
  `comment`. `process`, `decision`, `start` and `end` stay built in. Its line kinds are
  `transport` (a double arrowhead), `link` (a zig-zag), `deferred` (dotted), `jump` (an arrow
  with a bar) and `annotates` (a comment's dashed line). Each draws its symbol, and exports as
  draw.io's flowchart stencil. A `loop` is drawn round the steps it repeats, its children, with
  its begin and end limits; a `predefined` process is `closed`, its children its definition: the
  main chart draws it closed, a view of it the subroutine. The draw.io importer reads
  draw.io's plain shapes (a parallelogram, a hexagon) as these kinds only on a flowchart page, and
  a UML, entity relation or BPMN page is never read as a flowchart.
- **`er`**: entity-relationship kinds, `entity`, `attribute`, `relationship`, `associative`,
  `category` and `arc`, and relationship kinds `relates`, `participates` and `subtype`, with their
  facts (an attribute's `key`, `partial`, `alternate`, `foreign`, `multivalued`, `derived` and
  `optional`; `identifying` on a relationship and on `relates`; a category's `complete` and
  `overlap`; a union is read from its lines). Drawn in crow's foot notation: an entity is a table of
  its attributes with `PK`, `FK` and `AK` marks and its keys and partial keys underlined (its
  `factStyles` also give a partial key a dotted underline and a derived attribute dashes, which the
  canvas does not draw; the draw.io export writes the looks back only on cells imported from
  draw.io: underlines and dashes on a Chen ellipse and on a text cell, a List item or a one-line
  Entity cell, and underlines on a table row), a `relates` line is dashed (solid when `identifying`)
  and each end's multiplicity is a crow's foot (`"1"`, `"0..1"`, `"1..*"`, `"0..*"`, and `"*"` with
  Chen's `"N"` and `"M"`, which mean many with the optionality unstated; other multiplicities stay
  text). The target of an identifying `relates` line is a weak (dependent) entity. A line written to
  an attribute leaves its table from that row, square. The kinds declare no compartments, so an
  `attribute "…"` line on an entity is an error: an entity's attributes are elements inside it.
  A `category` is drawn as a category set and an `arc` as an exclusive arc, from the lines `in`
  them (see [the DSL reference](dsl/ports-and-groups.md#category-sets-and-exclusive-arcs)). The draw.io
  importer reads draw.io's Entity Relation palette as these kinds, keeping each cell's draw.io look.
  It does so only on an entity relation page: one with a crow's foot, a weak or associative entity,
  an identifying relationship, a key or multivalued attribute, the stacked Entity, or a table whose
  rows mark a key (`PK`, `FK`, `AK`); a table alone is not enough, as kanban boards and T-charts are
  tables too. A page with UML's marks (its shapes, a class box with members, a «keyword») is read as
  UML even so, and the import says so; an entity relation page is never read as a flowchart (a
  double diamond beside a symbol only flowcharts draw is a decision, unless another mark only ER
  draws is there too). On an entity relation page, a table with a header is an entity and each row
  an attribute named by its name cell, its key column read as facts (`PK` key, `FK1` foreign, `AK1`
  alternate; an underlined name is a key, with a dotted underline too a partial key) and any further
  cell as its classifier; the stacked Entity's `+Attribute` lines, a List's items and a text cell
  nested in a table are attributes (underlined a key, with a dotted underline too a partial key,
  dashed `derived`; a text cell with no stroke keeps its dashes for the fact, though draw.io does
  not show them, and the lines of a multi-line Entity cell keep no look). A labelled box with lines
  is an entity, a diamond a `relationship` (`identifying` when double), and a tree of ellipses tied
  by one plain line to an entity or a relationship are its attributes and their parts (underlined a
  `key`, with a dotted underline `partial`, dashed `derived`, double `multivalued`); the ties are
  the nesting, not lines. A diamond stays an element even when only two entities take part in it:
  the importer does not guess which diamonds are only a line, so it never drops a relationship's
  name or attributes. A line with a crow's foot, or between entities and attributes, is `relates`
  with each end's multiplicity (solid or dashed as drawn; `identifying` is never guessed, as
  draw.io's lines are solid by default). A line between an entity and a relationship is
  `participates`, from the entity (the source) to the relationship (the target). Each end's
  multiplicity is how many of that end's element take part for one of the other end, so Chen's
  labels go to the end they count, wherever they are drawn: a ratio (`1`, `N`, `M`) is the entity's
  end, kept as written; a `(min,max)` pair says how many relationship instances one entity takes
  part in, so it is the relationship's end, as a range (`(1,1)` is `1`, `(4,N)` is `4..*`); and a
  double line is total participation, the relationship end's lower bound of 1 (`1..*`) unless a pair
  says it. A single line says nothing of the relationship's end. A range such as `1..N` (read as
  `1..*`) is the end it is written at. The facts print (`key true`, `alternate "AK1"`) and the kind
  draws their marks and looks (a key's underline on the canvas; on cells imported from draw.io, the
  export writes back the underlines and dashes of a Chen ellipse or a text cell and a table row's
  underlines); a table row keeps its key column's text as `prop "drawio.key"` only where it says
  more than the facts' marks (`FK1`). The draw.io export writes that text while it says the row's
  facts, else their marks (`PK,FK`, numbered foreign keys kept), and a key row's name bold and
  underlined, as draw.io's palette draws it; an imported Chen shape's kept look follows the element
  on export (its underline and dashes, its own style's or its facts', its double ellipse and double
  rhombus its facts'). Editing an end's multiplicity redraws its crow's foot on the canvas and in
  the draw.io export, where a multiplicity no crow's foot draws is written as a label at its end: a
  relationship's end (the kind's `participationEnd`) as a `(min,max)` pair, so that it comes back at
  that end (a many alone, `*` or `N`, as `(0,N)`, which comes back as `0..*`), and a double line
  becomes single once that end's lower bound is not 1 or more. A label at a relationship's end that
  is no multiplicity is read as the entity end's role, or joins the line's label, and the import
  says how many. A Chen attribute comes back from the export inside its owner, without its tie line.
  An underlined or double ellipse says a page is an entity relation page only when it is tied as an
  attribute (plain lines, one to a labelled box or a diamond), as flowcharts draw double ellipses
  too. EER's specialization circle (an ellipse marked `d`, `o`, `U` or `∪`, with plain or double
  lines to one labelled box above it and others below, or for a union several above and one below)
  is a `category` (`o` is `overlap overlapping`, a double line to the supertype `complete true`),
  its line to the supertype the set's stem and that line's label (or the labels along it) its name,
  and each line to a subtype the subtype's `subtype` line to the supertype, `in` the set (named for
  the stem's entity, `EMPLOYEESet`), keeping its labels; a subset mark (`⊂`, `⊃`) on a subtype line
  is read as the line's kind, not kept, and the import says so, and a stem's other labels become the
  set's description. Barker's supertype with its subtypes inside it (an unlabelled box holding a
  labelled `mxgraph.er.anchor` and boxes) is an entity named by the anchor, and each subtype an
  entity beside it with a `subtype` line to it. Other shapes on the page keep their kinds; IDEF1X's
  composed dots, a page of IDEF1X tables and arcs are not read. The page's view gets
  `notation er:chen` when it has Chen's diamonds, tied ellipses or EER's circles and no table,
  crow's foot or line straight between two entities, and `notation er:barker` when it has Barker's
  nested subtypes and no table or Chen shape; on a page in Chen's notation, an attribute keeps its
  draw.io position as a `pin`, where the notation draws it.
  A view draws the model in another notation with `notation er:chen`, `er:idef1x` or `er:barker`.
  Chen's draws an entity as a box (double when weak: the target of an identifying `relates` line),
  attributes as ovals round their owner (a key underlined, a partial key dashed under, a
  multivalued one double, a derived one dashed), a relationship as a diamond (double when
  identifying), a `relates` line as a diamond between its entities with each end's ratio (`1` or
  `N`), and a `participates` line with its ratio at the entity and its participation at the
  relationship: a double line for total, a `(min,max)` pair when it says more. IDEF1X's draws an
  entity's key attributes above a line in its box, a weak entity with rounded corners, an
  attribute's marks `FK` and `AK`, and each `relates` end as a dot (with `P` for one or more, `Z`
  for zero or one) and a hollow diamond at an optional parent. Barker's draws an entity as a
  rounded box, attributes with `#` and `o` marks, a subtype inside a supertype with no attributes
  of its own (with no category set; a supertype with attributes keeps its table and its subtypes'
  lines and category set),
  and many ends as crow's feet with no bars or circles. The draw.io export writes all three in
  crow's foot notation, as their boxes, rows and facts are not the model's ([Notations](#notations)).
- **`bpmn`**: BPMN 2.0's elements, one kind each: the activities `task`, `usertask`,
  `servicetask`, `sendtask`, `receivetask`, `manualtask`, `businessruletask`, `scripttask`,
  `subprocess`, `transaction`, `adhocsubprocess`, `eventsubprocess` and `callactivity`; the events
  `start`, `catch`, `throw`, `boundary` and `end`; the gateways `exclusive`, `inclusive`,
  `parallel`, `complex` and `eventbased`; `dataobject`, `datainput`, `dataoutput`, `datastore` and
  `message`; `annotation` and `group`; `pool` and `lane`; `choreographytask`, `subchoreography`
  and `callchoreography`; `conversation`, `subconversation` and `callconversation`. Events,
  gateways and data are built on the abstract `event`, `gateway` and `data`, and the typed tasks
  on `task`. What BPMN draws as a marker is a fact: `trigger` (an event's), `interrupting`, `loop`
  and `compensation` (an activity's), `calls` (a call activity's: `process`, `task` or a task kind, `usertask`, …), `instantiate` and `parallel`
  (an event-based gateway's), `collection` and `state` (data's), `multiple` (a pool's),
  `party` and `initiator` (a choreography's); the notation is drawn from them, in original
  artwork. Its relationship kinds `messageflow` (with a `message` fact), `association` (with
  `towards none|target|both`), `dataassociation` and `conversationlink`, and the `condition "…"`
  and `default true` facts of a plain `->` (a sequence flow). "Approval loop" and "task with a
  timeout" fragments. Its `bpmn` mapping gives the kind for each BPMN element type, and the BPMN
  importer and export go by the kinds and facts, and the draw.io importer reads draw.io's BPMN
  palette as them (its markers as the facts, its lanes as `in` groups). The names of its version before 1.1 (the shapes
  `user_task`, `start_event_message`, …, and `-[bpmn:message]->`) are listed under `renamed`.
  Generated by `tools/gen/bpmn_library.mjs`.
- **`dmn`**: DMN's decision requirements diagrams: `decision` (with the facts `question`,
  `answers` and, in a decision service, `encapsulated`), `businessknowledgemodel`,
  `decisionservice` (drawn round the decisions that are `in` it), `inputdata`,
  `knowledgesource`, `annotation` and `group`, and the requirements `information` (solid, filled
  arrowhead), `knowledge` (dashed, open arrowhead), `authority` (dashed, filled dot) and
  `association` (dotted). The DMN importer writes them; decision logic is not drawn. A
  "requirements" fragment. Generated by `tools/gen/dmn_library.mjs`.
- **`cmmn`**: CMMN 1.1's case models: `caseplan` (the folder with the case's name in its tab),
  `stage` (cut corners), `planfragment`, `task` and its `humantask`, `processtask`,
  `casetask` and `decisiontask`, `milestone`, `eventlistener` and its `timereventlistener` and
  `usereventlistener`, `casefileitem`, `entrycriterion` and `exitcriterion` (the sentries'
  diamonds, `on` a plan item, with a `condition` fact) and `annotation`. What CMMN draws as a
  decorator is a fact: `discretionary` (a dashed outline), `required`, `repetition`, `manual`
  and `autocomplete`, and a human task's `blocking` (`false` draws the hand). Tasks and
  milestones draw their decorators; a stage and the case plan do not draw theirs yet. The lines
  `onpart` (with the standard `event` it listens for, `complete`, `occur`, …), `planning` and
  `association`. A "sentry" fragment. Generated by `tools/gen/cmmn_library.mjs`.

## draw.io stencils

draw.io's stencil sets convert to libraries named `drawio-<set>` (`drawio-aws4`, `drawio-azure`,
`drawio-cisco19`, `drawio-flowchart`, …): 204 sets, 9,088 shapes, from draw.io 32.6.9. Once a copy
is pointed at (below), use them like any library:

```
import "drawio-aws4@^32" as aws4

style fn { shape aws4:lambda_function }

model {
  fn = component "Handler"
}
```

**They are restricted, and DiaDraw does not ship them.** draw.io is Apache-2.0, but its
stencils may not be used in, distributed for use with, or incorporated into Atlassian products or
the Atlassian marketplace without written permission, and vendor sets (AWS, Azure, GCP, Cisco,
IBM, …) are subject to the vendors' trademark terms. See `assets/NOTICE`. So no app, package or
binding includes them. They are kept gzipped in the repository's `assets/drawio/` for building
and testing only.

To use them, point DiaDraw at a folder of converted sets (`index.json.gz` and `sets/`): your own
conversion, or `assets/drawio/` in a checkout. The CLI, the VS Code extension and the Python
package read `$DIADRAW_DRAWIO`, and WebAssembly hosts take
`setFileSystem(fs, { drawio })`. A set is then read only when a document uses it, and
`diadraw lib list` marks every set as restricted. Without them, draw.io imports draw stencil
shapes as icon boxes.

With the sets pointed at, the draw.io importer draws stencil shapes with these libraries, in the cell's fill and stroke
colours (resource-icon tiles included). The conversion follows mxStencil: paths, rectangles,
rounded rectangles and ellipses with fill, stroke, colours, dashes, alpha and save/restore; text,
images and nested stencils are not drawn, and shapes draw.io draws in code are not stencils.

Regenerating, from the pinned version (`DRAWIO` in the script):

```bash
npm run build -w @diadraw/wasm
node tools/gen/drawio_stencils.mjs                   # downloads the pinned files
node tools/gen/drawio_stencils.mjs --from ../drawio  # or a local checkout
```

`diadraw lib build --drawio <stencils.min.js|set.xml> -o <dir>` still converts other versions
or single sets into separate libraries.

## Where libraries show up

- **CLI**: `render` and `check` resolve the document's libraries; `render` draws library shapes.
- **Language server**: completes library names in `import "…"`, shapes after `shape` (all of them
  when there are at most 400, else the aliases first) and `alias:` prefixes, library kinds after
  `=`, and offers fragments as snippets inside `model { … }` with their parameters as
  placeholders. Missing libraries, unknown shapes and unknown kinds are warnings.
- **Web editor**: the **Add** button opens a panel of the built-in kinds and the built-in
  libraries' shapes, composites, kinds and fragments, searchable by name and keyword. Clicking a
  shape adds an element
  and a style block giving it that shape (and the library's `import` if the document has none) as
  one undoable edit;
  clicking a fragment inserts its text at the end of the model.
- **Add's order**: the gallery lists a library's kinds by category, the categories in the order
  they first come in the manifest's `kinds` and the kinds in the manifest's order inside each,
  when every shape of the library is in a category that holds kinds; otherwise it keeps the core's
  order, shapes first.
- **Notations**: `notation alias:name` in a view draws the library's kinds that way. The
  language server completes the notations after `notation` and warns about one the library does
  not have, as `diadraw check` and `render` do; every app offers them in the theme and styles
  panel ("This view's notation").
- **Themes**: `theme alias:name` picks a library theme; `RenderOptions.themes`
  (`LibrarySet::theme_resolver()`) resolves it, and the CLI and language server warn about a
  theme the library does not have.
- **Renderer**: `RenderOptions.shapes` resolves references to drawings, which are drawn with the
  label underneath; `RenderOptions.kinds` resolves library kinds to a shape and colours;
  `create_measure(theme, shapes, kinds)` sizes them to match; `RenderOptions.relationships`
  resolves library relationship kinds to their drawing. `LibrarySet::renderer()` gives them
  all.
