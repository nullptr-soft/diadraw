# Biblioteki wbudowane

DiaDraw ma 21 bibliotek. Dokument importuje bibliotekę przez jej nazwę ([Importowanie biblioteki](importing.md)):

```
import "uml"
import "flowchart" as fc
```

| Biblioteka                       | Co zawiera                                                                                                    |
| -------------------------------- | ------------------------------------------------------------------------------------------------------------- |
| `c4`                             | Rodzaje modelu C4, które nie są wbudowane: [Biblioteka c4](c4.md)                                             |
| `uml`                            | Rodzaje elementów i rodzaje relacji UML: [Biblioteka uml](uml.md)                                             |
| `bpmn`                           | Elementy BPMN 2.0, po jednym rodzaju na każdy, z oznaczeniami jako faktami: [Biblioteka bpmn](bpmn.md)        |
| `dmn`                            | Diagramy wymagań decyzyjnych DMN: [Biblioteka dmn](dmn.md)                                                    |
| `cmmn`                           | Modele spraw CMMN 1.1: [Biblioteka cmmn](cmmn.md)                                                             |
| `er`                             | Rodzaje encja-związek, rysowane w notacji kurzej stopki lub jednej z trzech innych: [Biblioteka er](er.md)    |
| `flowchart`                      | Symbole schematów blokowych z Ecma-4, ISO 5807 i draw.io: [Biblioteka flowchart](flowchart.md)                |
| `aws`                            | Usługi i zasoby AWS jako rodzaje, rysowane ikonami AWS: [Biblioteka aws](aws.md)                              |
| `gcp`                            | Produkty Google Cloud jako rodzaje, rysowane ikonami Google: [Biblioteka gcp](gcp.md)                         |
| Dwanaście o nazwach `plantuml-…` | Zestawy ikon ze standardowej biblioteki PlantUML, jako nazwy: [Zestawy ikon PlantUML](#zestawy-ikon-plantuml) |

W witrynie strona biblioteki pokazuje obrazek każdego rodzaju, który może zapisać dokument.

204 zestawy szablonów draw.io też są bibliotekami, o nazwach `drawio-…`. Mają ograniczenia licencyjne i nie są dostarczane: DiaDraw czyta je tylko z kopii, którą mu wskażesz ([Szablony draw.io](drawio-stencils.md)).

## Zestawy ikon PlantUML

Dwanaście bibliotek przechowuje nazwy zestawów ikon ze standardowej biblioteki PlantUML:

| Biblioteka              | Zestaw ikon                                                      |
| ----------------------- | ---------------------------------------------------------------- |
| `plantuml-azure`        | Azure (Azure-PlantUML)                                           |
| `plantuml-kubernetes`   | Kubernetes (kubernetes-PlantUML)                                 |
| `plantuml-tupadr3`      | Fonty ikon: Font Awesome, Devicons, Govicons, Weather i Material |
| `plantuml-office`       | Office                                                           |
| `plantuml-cloudinsight` | Cloudinsight                                                     |
| `plantuml-logos`        | Logo Gilbarbara                                                  |
| `plantuml-material`     | Ikony Material Design                                            |
| `plantuml-elastic`      | Elastic                                                          |
| `plantuml-osa`          | Open Security Architecture                                       |
| `plantuml-cloudogu`     | Cloudogu                                                         |
| `plantuml-ibm`          | IBM                                                              |
| `plantuml-archimate`    | ArchiMate                                                        |

Każda jest biblioteką otwartą, która przyjmuje dowolną nazwę kształtu ([Kształty i kształty złożone](shapes.md#biblioteka-otwarta)). Samych ikon nie ma, bo ich licencje są różne, więc taki kształt jest rysowany jako prostokąt bez ikony.

Te biblioteki zapisuje import z PlantUML. Makro ikony, na przykład `AzureFunction(fn, "Handler")`, jest importowane jako element z kształtem:

```
import "plantuml-azure" as azure

model {
  fn = component "Handler" prop "icon" "AzureFunction" prop "iconLibrary" "azure"
}

style fn {
  shape "azure:AzureFunction"
}
```

Import rozpoznaje zestaw po odwzorowaniach biblioteki:

| Odwzorowanie       | Do czego pasuje                                             | Gdzie                             |
| ------------------ | ----------------------------------------------------------- | --------------------------------- |
| `plantuml-include` | `!include <azure/…>` i typowe adresy URL                    | We wszystkich dwunastu            |
| `plantuml-local`   | Kopia dołączona do projektu, rozpoznawana po nazwach plików | `azure`, `kubernetes` i `tupadr3` |

[Kod DiaDraw](../guide/code.md#jak-budowane-są-biblioteki-wbudowane) mówi tym, którzy zmieniają którąś z tych bibliotek, jak się je buduje.
