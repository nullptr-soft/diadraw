# Built-in libraries

DiaDraw comes with 21 libraries. A document imports one by its name
([Importing a library](importing.md)):

```
import "uml"
import "flowchart" as fc
```

| Library                   | What it has                                                                                              |
| ------------------------- | -------------------------------------------------------------------------------------------------------- |
| `c4`                      | The C4 model's kinds that are not built in: [The c4 library](c4.md)                                      |
| `uml`                     | UML's element kinds and relationship kinds: [The uml library](uml.md)                                    |
| `bpmn`                    | BPMN 2.0's elements, one kind each, with their markers as facts: [The bpmn library](bpmn.md)             |
| `dmn`                     | DMN's decision requirements diagrams: [The dmn library](dmn.md)                                          |
| `cmmn`                    | CMMN 1.1's case models: [The cmmn library](cmmn.md)                                                      |
| `er`                      | Entity-relationship kinds, drawn in crow's foot notation or one of three others: [The er library](er.md) |
| `flowchart`               | The flowchart symbols of Ecma-4, ISO 5807 and draw.io: [The flowchart library](flowchart.md)             |
| `aws`                     | AWS's services and resources as kinds, drawn with AWS's icons: [The aws library](aws.md)                 |
| `gcp`                     | Google Cloud's products as kinds, drawn with Google's icons: [The gcp library](gcp.md)                   |
| Twelve named `plantuml-…` | The icon sets of PlantUML's standard library, as names: [PlantUML's icon sets](#plantumls-icon-sets)     |

On the website, a library's page has a picture of every kind that a document can write.

draw.io's 204 stencil sets are libraries too, named `drawio-…`. They are restricted and not
shipped: DiaDraw reads them only from a copy that you point it at
([draw.io stencils](drawio-stencils.md)).

## PlantUML's icon sets

Twelve libraries carry the names of the icon sets in PlantUML's standard library:

| Library                 | Icon set                                                           |
| ----------------------- | ------------------------------------------------------------------ |
| `plantuml-azure`        | Azure (Azure-PlantUML)                                             |
| `plantuml-kubernetes`   | Kubernetes (kubernetes-PlantUML)                                   |
| `plantuml-tupadr3`      | Icon fonts: Font Awesome, Devicons, Govicons, Weather and Material |
| `plantuml-office`       | Office                                                             |
| `plantuml-cloudinsight` | Cloudinsight                                                       |
| `plantuml-logos`        | Gilbarbara logos                                                   |
| `plantuml-material`     | Material Design icons                                              |
| `plantuml-elastic`      | Elastic                                                            |
| `plantuml-osa`          | Open Security Architecture                                         |
| `plantuml-cloudogu`     | Cloudogu                                                           |
| `plantuml-ibm`          | IBM                                                                |
| `plantuml-archimate`    | ArchiMate                                                          |

Each is an open library, which takes any shape name
([Shapes and composites](shapes.md#an-open-library)). The icons themselves are not included,
since their licences vary, so such a shape draws as a box with no icon.

The PlantUML importer writes these libraries. An icon macro such as
`AzureFunction(fn, "Handler")` is imported as an element with a shape:

```
import "plantuml-azure" as azure

model {
  fn = component "Handler" prop "icon" "AzureFunction" prop "iconLibrary" "azure"
}

style fn {
  shape "azure:AzureFunction"
}
```

The importer knows a set by the library's mappings:

| Mapping            | What it matches                         | In                                  |
| ------------------ | --------------------------------------- | ----------------------------------- |
| `plantuml-include` | `!include <azure/…>` and the usual URLs | All twelve                          |
| `plantuml-local`   | A vendored copy, by its file names      | `azure`, `kubernetes` and `tupadr3` |

[DiaDraw's code](../guide/code.md#how-the-built-in-libraries-are-built) says how these
libraries are built, for someone who changes one.
