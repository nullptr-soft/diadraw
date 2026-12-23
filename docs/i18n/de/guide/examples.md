# Beispiele

Jede App enthält Beispieldiagramme zum Öffnen, Lesen und Ändern. Unter macOS, Linux und Windows findest du sie unter **File › Examples**, in der Web-App unter **Examples** auf der Registerkarte **Help** des Menübands. Das gewählte Beispiel öffnet sich als neues, unbenanntes Dokument. Änderungen berühren das Original nicht; speichere das Dokument unter einem eigenen Namen, um es zu behalten.

| Beispiel                      | Was es zeigt                                                                                                                                                                                        |
| ----------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `bpmn-01-order-process`       | BPMN-Prozess in einem Pool mit zwei Lanes: Nachrichten-Startereignis, Benutzer-, Sende-, manuelle und Serviceaufgaben, exklusive und parallele Gateways, angeheftetes Zeitereignis und Datenausgabe |
| `bpmn-02-claim-collaboration` | BPMN-Kollaboration zweier Pools mit Nachrichtenflüssen, ereignisbasiertem Gateway, Geschäftsregelaufgabe, Datenspeicher und Textanmerkung                                                           |
| `c4-01` … `c4-04`             | C4-System- und Containerdiagramme, Gruppen und eine frei platzierte Notiz                                                                                                                           |
| `er-01-company`               | Das ER-Modell einer Firma, viermal gezeichnet: Krähenfuß, Chen (`notation er:chen`), IDEF1X und Barker                                                                                              |
| `flow-01` … `flow-04`         | Flussdiagramme mit Entscheidungen und Schleifen                                                                                                                                                     |
| `uml-01-class-library`        | UML-Klassendiagramm: Attribute und Operationen, Schnittstelle, abstrakte Klasse, Vererbung, Realisierung, Komposition, Aggregation und Multiplizitäten                                              |
| `uml-02-sequence-checkout`    | UML-Sequenzdiagramm: Aktivierungen, je ein `loop`- und `alt`-Rahmen, Antworten, eine asynchrone Nachricht und eine Notiz                                                                            |
| `uml-03-activity-order`       | UML-Aktivitätsdiagramm: Start- und Endknoten, Entscheidung und Zusammenführung, Parallelisierung und Synchronisation                                                                                |
| `uml-04-state-order`          | UML-Zustandsautomat: Übergänge mit Ereignissen, Bedingungen und Aktionen sowie ein zusammengesetzter Zustand                                                                                        |
| `uml-05-use-case-shop`        | UML-Anwendungsfalldiagramm: Akteure, Systemgrenze, «include» und «extend», Generalisierung von Akteuren                                                                                             |
| `uml-06-component-shop`       | UML-Komponentendiagramm: Komponenten, angebotene Schnittstellen als Lollipops und benötigte Schnittstellen                                                                                          |

Die Beispiele sind die `.draw`-Dateien im Ordner `corpus/` des Repositorys. Sie dienen auch als Test- und Benchmarkdokumente: Jede Datei muss sich ohne Warnung parsen lassen, und jede Ansicht muss unter Beachtung sämtlicher Hinweise angeordnet werden können.

## Wie die UML- und BPMN-Beispiele gezeichnet werden

DiaDraw kennt keine eigenen UML- oder BPMN-Diagrammtypen. Die Beispiele verwenden die normale DSL:

- **Klassendiagramme** verwenden die Art `uml:class` der Bibliothek uml (`use "uml@^1"`) mit einer Zeile `attribute "…"` oder `method "…"` in ihren Bereichen für jedes Mitglied sowie `classifier "…"` für den Stereotyp. Die Enden einer Assoziation sind Klauseln unter der Linie, `source "owner" multiplicity "1"` und `target multiplicity "0..*" navigable`. Die Linienarten sind die Beziehungsarten der Bibliothek, etwa `-[uml:inherits]->`, `-[uml:associates]->` und `-[uml:composes]->`, die ihre Notation mitbringen.
- **Sequenzdiagramme** sind Szenarien im Modell, jedes von einer Ansicht `of` ihm gezeichnet (siehe [DSL-Referenz](../dsl/views-and-scenarios.md#szenarien)).
- **Aktivitäts- und Zustandsdiagramme** verwenden die Knoten `uml:initial` und `uml:final`, die Balken `uml:fork` und `uml:join` und die Kästen `uml:state` der Bibliothek uml, dazu `decision` für Entscheidungen und Zusammenführungen.
- **Anwendungsfalldiagramme** verwenden `uml:actor` und `uml:usecase` innerhalb eines `system`-Elements, das als Systemgrenze gezeichnet wird.
- **BPMN** verwendet die eingebaute Bibliothek `bpmn` (`use "bpmn@^1" as bpmn`): eine Art je BPMN-Element (`bpmn:usertask "Prüfen"`), mit dem, was BPMN als Markierung zeichnet, als Fakt (`bpmn:start "Bestellung" trigger message`), und ihre Arten `bpmn:pool` und `bpmn:lane` werden als Swimlanes gezeichnet, in einer [festen Ansicht](fixed-views.md), wie BPMN-Werkzeuge einen Prozess anordnen. Ein angeheftetes Ereignis (`bpmn:boundary`) wird am Rand der Aufgabe fixiert und `on` seiner Aufgabe geschrieben, damit es beim BPMN-Export angeheftet bleibt. Die Flussknoten gehören zum Pool und sagen nach ihren Fakten, welche Lane sie aufführt (`check = bpmn:usertask "Bestellung prüfen" in sales`).
