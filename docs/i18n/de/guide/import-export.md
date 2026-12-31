# Import und Export

DiaDraw liest die Dateien von sieben anderen Werkzeugen und Formaten und schreibt fünf Formate.

| Format                             | Import                                          | Export                 |
| ---------------------------------- | ----------------------------------------------- | ---------------------- |
| [Mermaid](#mermaid)                | `.mmd`, `.mermaid`                              |                        |
| [PlantUML](#plantuml)              | `.puml`, `.plantuml`                            |                        |
| [Structurizr](#structurizr)        | `.dsl`, `.json`                                 |                        |
| [draw.io](#drawio)                 | `.drawio`, `.xml`, `.drawio.svg`, `.drawio.png` | `.drawio`              |
| [BPMN](#bpmn-dmn-und-cmmn)         | `.bpmn`, `.xml`                                 | `.bpmn`                |
| [DMN und CMMN](#bpmn-dmn-und-cmmn) | `.dmn`, `.cmmn`, `.xml`                         |                        |
| Bilder                             |                                                 | `.svg`, `.png`, `.pdf` |

## So importierst du

| Wo                      | Wie                                                            |
| ----------------------- | -------------------------------------------------------------- |
| Web-App und Desktop-App | **File ▸ Import…**, wähle das Format und dann **Choose file…** |
| VS Code                 | **DiaDraw: Import Diagram…**                                   |
| Die Befehlszeile        | `diadraw import diagram.mmd -o diagram.draw`                   |

Das Ergebnis ist ein neues Dokument. Die importierte Datei ändert sich nicht.

Was in DiaDraw keinen Platz hat, wird weggelassen, und du bekommst eine Liste davon mit der Zeile in der Datei. Die App zeigt sie über der Zeichenfläche, VS Code im Bereich Problems, und die Befehlszeile gibt sie aus.

## So exportierst du

| Wo                      | Wie                                                     |
| ----------------------- | ------------------------------------------------------- |
| Web-App und Desktop-App | **File ▸ Export…** oder **Export** in der oberen Leiste |
| VS Code                 | **DiaDraw: Export Diagram…**                            |
| Die Befehlszeile        | `diadraw render diagram.draw -o diagram.svg`            |

[Ein Diagramm exportieren](exporting.md) beschreibt den Dialog, die Dateinamen und den Inhalt eines PDF.

## Mermaid

| Wird importiert                                        | Wird nicht importiert                         |
| ------------------------------------------------------ | --------------------------------------------- |
| Fluss-, Sequenz-, Klassen-, Zustands- und ER-Diagramme | Gantt-, Kreis- und Quadrantendiagramme        |
| C4, Mindmaps, Anforderungs- und Architekturdiagramme   | User Journeys, Zeitachsen und Git-Graphen     |
|                                                        | Kanban-Boards, Blockdiagramme und einige mehr |

Stile, Symbole und Links werden weggelassen. Das Layout macht DiaDraw selbst.

## PlantUML

| Wird importiert                                                           | Wird nicht importiert               |
| ------------------------------------------------------------------------- | ----------------------------------- |
| Klassen-, Objekt-, Komponenten-, Verteilungs- und Anwendungsfalldiagramme | Gantt-Diagramme                     |
| Zustands-, Aktivitäts- und Sequenzdiagramme                               | Zeitverlaufs- und Netzwerkdiagramme |
| C4-PlantUML, Mindmaps und WBS                                             | JSON, YAML und einige mehr          |

`!include` von C4-PlantUML funktioniert ohne Internetverbindung: DiaDraw hat eine Kopie.

## Structurizr

Sowohl die DSL als auch das JSON eines Workspaces werden gelesen, mit jeder Art von Ansicht außer Bildansichten. Eine dynamische Ansicht wird zu einem [Szenario](../dsl/scenarios.md), gezeichnet als nummerierte Linien zwischen den Kästen.

Das JSON enthält Positionen, seine Kästen bleiben also, wo sie waren. Bei der DSL macht DiaDraw das Layout der Ansichten.

[Stolperfallen für Structurizr-Nutzer](../dsl/gotchas-for-structurizr-users.md) nennt die Wörter, die hier etwas anderes bedeuten.

## draw.io

Die Kästen behalten Position und Größe, die Linien ihren Verlauf. Jede Seite wird zu einer Ansicht.

| Du willst                                   | So geht es                                                                           |
| ------------------------------------------- | ------------------------------------------------------------------------------------ |
| Das Diagramm später zurück an draw.io geben | Lass **Keep draw.io properties** angehakt                                            |
| Sauberen Text bekommen                      | Entferne das Häkchen, oder [entferne die Eigenschaften](import-properties.md) später |
| Das Layout DiaDraw überlassen               | Importiere das Diagramm in der Befehlszeile mit `--geometry drop`                    |

Ein Bild, in dem draw.io das Diagramm mitgespeichert hat, wird gelesen, wenn sein Name auf `.drawio.svg` oder `.drawio.png` endet. Benenne es sonst um.

Ein Export schreibt jede Ansicht als Seite. Wie der Text aussieht, sagt [Aus draw.io importierte Diagramme](../dsl/drawio-diagrams.md).

## BPMN, DMN und CMMN

Die Formen behalten ihre Positionen, und jedes Diagramm in der Datei wird zu einer Ansicht. Aus den Formen werden die Arten der Bibliotheken [bpmn](../libraries/bpmn.md#import-und-export), [dmn](../libraries/dmn.md) und [cmmn](../libraries/cmmn.md).

BPMN kann auch zurück: Der Export schreibt BPMN 2.0 mit seinen Diagrammen.
