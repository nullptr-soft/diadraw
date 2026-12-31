# Shape libraries

A library is a named, versioned set of things a document can draw with. Libraries are how DiaDraw
is extended: a plugin is a library.

| A library holds        | What they are                                                |
| ---------------------- | ------------------------------------------------------------ |
| **Shapes**             | Drawings                                                     |
| **Composites**         | Shapes drawn from other shapes                               |
| **Kinds**              | Element kinds the DSL does not build in                      |
| **Relationship kinds** | Kinds of line, each with its drawing                         |
| **Fragments**          | Pieces of DiaDraw source to insert                           |
| **Themes**             | Themes a document can pick                                   |
| **Notations**          | Other ways to draw the library's kinds                       |
| **Mappings**           | The names other tools use for its shapes, which imports read |

A document names the libraries it uses, and the host resolves them. Rendering and importing never
touch the network.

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

The two style blocks give an element a shape of each library.
[Importing a library](libraries/importing.md) explains the `import` line and how a document
writes a library's names.

## Chapters

### Using libraries

- [Importing a library](libraries/importing.md): the `import` line, its alias and its version
  range, and how a document writes the names a library adds.
- [Resolving a library](libraries/resolution.md): where an `import` finds its library: the version
  the lockfile pins, the cache, then the built-in libraries.
- [The diadraw lib commands](libraries/commands.md): making, building, packing, adding, installing
  and listing libraries from the command line, and the lockfile that `lib add` writes.
- [Where libraries show up](libraries/where-libraries-show-up.md): what the CLI, the language
  server, the web editor and the renderer do with a document's libraries.

### Built-in libraries

- [Built-in libraries](libraries/built-in-libraries.md): the 21 libraries that come with DiaDraw,
  PlantUML's icon sets among them, and how they are built into the core.
- [The c4 library](libraries/c4.md): the C4 kinds that are not built in, for browser and mobile
  apps, deployment environments, nodes and infrastructure, and instances.
- [The uml library](libraries/uml.md): UML's element kinds by group, its 25 relationship kinds
  with their drawing, and its notation for interface lists.
- [The er library](libraries/er.md): entity-relationship kinds and their facts, crow's foot lines,
  the three notations a view can pick, and what the Mermaid import writes.
- [ER diagrams and draw.io](libraries/er-drawio.md): which draw.io pages are read as ER diagrams,
  what each shape and line is read as, and what the export writes back.
- [The flowchart library](libraries/flowchart.md): the flowchart's symbols and line kinds, the
  kinds that hold steps, and what the draw.io export and import do with them.

### Processes, decisions and cases

- [The bpmn library](libraries/bpmn.md): BPMN's kinds, the facts that draw its markers, its lines
  and fragments, the import and export, and the names of earlier versions.
- [The dmn library](libraries/dmn.md): the kinds and requirements of DMN's decision requirements
  diagrams, a decision's facts, and what the import writes.
- [The cmmn library](libraries/cmmn.md): the kinds of CMMN's case models, the facts that draw
  its decorators, its lines, and what the import writes.

### Cloud icons and draw.io's stencils

- [The aws library](libraries/aws.md): AWS's services, resources and groups as kinds, its theme,
  and how the imports from PlantUML, Structurizr and draw.io write them.
- [The gcp library](libraries/gcp.md): Google Cloud's products and boundaries as kinds, its theme,
  and how the imports from PlantUML, Structurizr and draw.io write them.
- [draw.io stencils](libraries/drawio-stencils.md): the stencil sets of draw.io as libraries, what
  their licence allows, and two ways to use a copy of your own.

### Writing a library

- [The manifest](libraries/manifest.md): `diadraw-library.json`, with an example, a table of its
  fields, and its themes, fragments, mappings, renamed kinds and dependencies.
- [Shapes and composites](libraries/shapes.md): a shape's keys, the three ways to give its SVG,
  a library that takes any shape name, and shapes drawn from other shapes.
- [Bundles and sanitising](libraries/bundles.md): what `lib build` puts in a bundle, and how a
  drawing is sanitised, then and each time it is drawn.
- [Licences](libraries/licences.md): the licence every library carries, the four results of the
  check, and the two vendor exceptions.

### Kinds

- [Kinds in the manifest](libraries/kinds.md): what a library's kind is, the keys of a kind and
  where each is explained, and a kind built on another.
- [How a kind is drawn](libraries/kind-looks.md): a kind's shape, colours, style keys and size,
  and a drawing put together from parts by an element's facts.
- [A kind's name, label and compartments](libraries/kind-text.md): kinds that hide the name or
  draw their label under it, stereotypes, and the compartments a kind declares.
- [What a kind's elements can hold](libraries/kind-contents.md): kinds that cannot contain others,
  what a kind owns, closed kinds, and kinds that sit on another element.
- [Tables, rows, category sets and arcs](libraries/kind-tables.md): the four base shapes that draw
  an element from its children or its lines, and a row's marks.

### Relationship kinds, facts and notations

- [Relationship kinds in the manifest](libraries/relationships.md): a kind of line's drawing, facts
  and preset ends, what a multiplicity draws, and which elements it joins on the canvas.
- [Facts in the manifest](libraries/facts.md): the facts a kind or a relationship kind declares,
  their types, values and defaults, and what `lib build` reports.
- [Notations in the manifest](libraries/notations.md): other ways to draw a library's kinds, which
  a view picks, and what a notation may and may not change.
- [What only a notation draws](libraries/notation-drawings.md): the seven keys that only a
  notation takes, with Chen's ovals and diamonds, Barker's subtypes, IDEF1X's key area and
  interface lists.
