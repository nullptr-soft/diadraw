# Eingebaute Bibliotheken

DiaDraw bringt 21 Bibliotheken mit. Ein Dokument importiert eine davon über ihren Namen ([Eine Bibliothek importieren](importing.md)):

```
import "uml"
import "flowchart" as fc
```

| Bibliothek                   | Was sie enthält                                                                                                               |
| ---------------------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| `c4`                         | Die Arten des C4-Modells, die nicht eingebaut sind: [Die Bibliothek c4](c4.md)                                                |
| `uml`                        | Die Elementarten und Beziehungsarten von UML: [Die Bibliothek uml](uml.md)                                                    |
| `bpmn`                       | Die Elemente von BPMN 2.0, je eine Art, mit ihren Markern als Fakten: [Die Bibliothek bpmn](bpmn.md)                          |
| `dmn`                        | Die Entscheidungsanforderungsdiagramme von DMN: [Die Bibliothek dmn](dmn.md)                                                  |
| `cmmn`                       | Die Fallmodelle von CMMN 1.1: [Die Bibliothek cmmn](cmmn.md)                                                                  |
| `er`                         | Entity-Relationship-Arten, gezeichnet in Krähenfuß-Notation oder in einer von drei anderen: [Die Bibliothek er](er.md)        |
| `flowchart`                  | Die Flussdiagramm-Symbole aus Ecma-4, ISO 5807 und draw.io: [Die Bibliothek flowchart](flowchart.md)                          |
| `aws`                        | Die Dienste und Ressourcen von AWS als Arten, gezeichnet mit den Symbolen von AWS: [Die Bibliothek aws](aws.md)               |
| `gcp`                        | Die Produkte von Google Cloud als Arten, gezeichnet mit den Symbolen von Google: [Die Bibliothek gcp](gcp.md)                 |
| Zwölf mit Namen `plantuml-…` | Die Symbolsätze der Standardbibliothek von PlantUML, als Namen: [Die Symbolsätze von PlantUML](#die-symbolsätze-von-plantuml) |

Auf der Website zeigt die Seite einer Bibliothek ein Bild jeder Art, die ein Dokument schreiben kann.

Auch die 204 Schablonensätze von draw.io sind Bibliotheken, mit Namen `drawio-…`. Ihre Lizenz enthält Einschränkungen, und sie werden nicht mitgeliefert: DiaDraw liest sie nur aus einer Kopie, auf die du es verweist ([draw.io-Schablonen](drawio-stencils.md)).

## Die Symbolsätze von PlantUML

Zwölf Bibliotheken enthalten die Namen der Symbolsätze aus der Standardbibliothek von PlantUML:

| Bibliothek              | Symbolsatz                                                              |
| ----------------------- | ----------------------------------------------------------------------- |
| `plantuml-azure`        | Azure (Azure-PlantUML)                                                  |
| `plantuml-kubernetes`   | Kubernetes (kubernetes-PlantUML)                                        |
| `plantuml-tupadr3`      | Symbolschriften: Font Awesome, Devicons, Govicons, Weather und Material |
| `plantuml-office`       | Office                                                                  |
| `plantuml-cloudinsight` | Cloudinsight                                                            |
| `plantuml-logos`        | Logos von Gilbarbara                                                    |
| `plantuml-material`     | Symbole von Material Design                                             |
| `plantuml-elastic`      | Elastic                                                                 |
| `plantuml-osa`          | Open Security Architecture                                              |
| `plantuml-cloudogu`     | Cloudogu                                                                |
| `plantuml-ibm`          | IBM                                                                     |
| `plantuml-archimate`    | ArchiMate                                                               |

Jede ist eine offene Bibliothek, die jeden Formnamen annimmt ([Formen und zusammengesetzte Formen](shapes.md#eine-offene-bibliothek)). Die Symbole selbst sind nicht enthalten, weil ihre Lizenzen unterschiedlich sind. Eine solche Form wird deshalb als Kasten ohne Symbol gezeichnet.

Der PlantUML-Import schreibt diese Bibliotheken. Ein Symbol-Makro wie `AzureFunction(fn, "Handler")` wird als Element mit einer Form importiert:

```
import "plantuml-azure" as azure

model {
  fn = component "Handler" prop "icon" "AzureFunction" prop "iconLibrary" "azure"
}

style fn {
  shape "azure:AzureFunction"
}
```

Der Import erkennt einen Satz an den Zuordnungen der Bibliothek:

| Zuordnung          | Was sie erkennt                                         | In                                  |
| ------------------ | ------------------------------------------------------- | ----------------------------------- |
| `plantuml-include` | `!include <azure/…>` und die üblichen URLs              | Allen zwölf                         |
| `plantuml-local`   | Eine ins Projekt übernommene Kopie, an ihren Dateinamen | `azure`, `kubernetes` und `tupadr3` |

[Der Code von DiaDraw](../guide/code.md#wie-die-eingebauten-bibliotheken-gebaut-werden) sagt, wie diese Bibliotheken gebaut werden, für alle, die eine ändern.
