# Beispiele

Die Web-App, die Desktop-App und VS Code bringen diese siebzehn Diagramme mit, zum Öffnen, Lesen und Ändern. Auf der Website ist jedes hier gezeichnet, mit einem Link, der es in der Web-App öffnet.

So öffnest du eines in deiner App:

| Wo                      | Wie                                                         |
| ----------------------- | ----------------------------------------------------------- |
| Web-App und Desktop-App | Wähle **File ▸ Examples…** und dann ein Beispiel            |
| VS Code                 | Führe **DiaDraw: Open Example…** aus der Befehlspalette aus |

Ein Beispiel öffnet sich als neues Dokument, deine Änderungen berühren das Beispiel selbst also nicht. In der Web-App und der Desktop-App nimmt es den Platz des geöffneten Diagramms ein, und die App fragt vorher, wenn dieses ungespeicherte Änderungen hat. Rückgängig bringt das alte nicht zurück.

## BPMN

### Bestellprozess (Order process)

Ein Pool mit zwei Bahnen, exklusive und parallele Gateways und ein Timer am Rand einer Aufgabe.

[Bestellprozess](../../corpus/bpmn-01-order-process.draw)

### Schadensbearbeitung (Claim collaboration)

Zwei Pools, die Nachrichten austauschen, ein Gateway, das auf ein Ereignis wartet, ein Datenspeicher und eine Textanmerkung.

[Schadensbearbeitung](../../corpus/bpmn-02-claim-collaboration.draw)

## C4

### Kasse im Shop (Shop checkout)

Eine Ladenoberfläche und ihre Dienste, jeder Kasten von Hand platziert. Eine zweite Ansicht zeigt das Innere der Kassen-API.

[Kasse im Shop](../../src/apps/web/src/checkout.draw)

### Bank (Banking)

Der Systemkontext einer Internetbank. Eine zweite Ansicht zeigt ihre Container.

[Bank](../../corpus/c4-02-banking.draw)

### Ereignisplattform (Event platform)

Dienste rund um einen Ereignisbus. Eine zweite Ansicht fügt das Berichtswesen hinzu.

[Ereignisplattform](../../corpus/c4-03-event-platform.draw)

### Freie Notizen (Freeform notes)

Eine Notiz an einem eigenen Platz und eine Linie mit Pfeilen an beiden Enden.

[Freie Notizen](../../corpus/c4-04-freeform-notes.draw)

## ER

### Firma (Company)

Ein Modell in vier Notationen, jede in einer eigenen Ansicht: Krähenfuß, wie hier, Chen, IDEF1X und Barker.

[Firma](../../corpus/er-01-company.draw)

## Flussdiagramm

### Anmeldung (Login)

Eine Entscheidung und eine Schleife für einen weiteren Versuch.

[Anmeldung](../../corpus/flow-01-login.draw)

### Auftragsabwicklung (Order fulfilment)

Zweige, die parallel laufen, und ihre Zusammenführung.

[Auftragsabwicklung](../../corpus/flow-02-order-fulfilment.draw)

### CI-Pipeline (CI pipeline)

Gruppen für die Stufen einer Pipeline. Die Web-App öffnet beim ersten Mal dieses Beispiel, als **Welcome**, und danach dein letztes Diagramm.

[CI-Pipeline](../../corpus/flow-03-ci-pipeline.draw)

### Supportanfrage (Support ticket)

Mehrere Entscheidungen, eine Schleife zurück in die Warteschlange und zwei Arten, die in der Datei deklariert sind.

[Supportanfrage](../../corpus/flow-04-support-ticket.draw)

## UML

### Bibliothek als Klassendiagramm (Class library)

Attribute und Operationen, eine Schnittstelle, eine abstrakte Klasse und die Linien zwischen Klassen mit ihren Multiplizitäten.

[Bibliothek als Klassendiagramm](../../corpus/uml-01-class-library.draw)

### Ablauf an der Kasse (Sequence checkout)

Nachrichten und Antworten, ein `loop`- und ein `alt`-Rahmen, eine asynchrone Nachricht und eine Notiz.

[Ablauf an der Kasse](../../corpus/uml-02-sequence-checkout.draw)

### Aktivität: eine Bestellung (Activity order)

Eine Entscheidung und ihre Zusammenführung, eine Gabelung und eine Vereinigung.

[Aktivität: eine Bestellung](../../corpus/uml-03-activity-order.draw)

### Zustände einer Bestellung (State order)

Übergänge mit Ereignissen, Bedingungen und Aktionen und ein Zustand mit Zuständen darin.

[Zustände einer Bestellung](../../corpus/uml-04-state-order.draw)

### Anwendungsfälle eines Shops (Use case shop)

Akteure, ein `system` als Grenze um die Anwendungsfälle, «include» und «extend» und ein Akteur, der ein Sonderfall eines anderen ist.

[Anwendungsfälle eines Shops](../../corpus/uml-05-use-case-shop.draw)

### Komponenten eines Shops (Component shop)

Komponenten mit Schnittstellen: Bereitgestellte sind als Kugeln, benötigte als Buchsen gezeichnet.

[Komponenten eines Shops](../../corpus/uml-06-component-shop.draw)

## Zeichne dein eigenes

[C4](c4-diagrams.md), [Flussdiagramme](flowcharts.md), [Sequenzdiagramme](sequence-diagrams.md), [UML](uml.md), [ER](er-diagrams.md) und [BPMN](bpmn-diagrams.md) haben je eine Seite, die sagt, wie ein solches Diagramm gezeichnet wird. Die Beispiele sind `.draw`-Dateien im Ordner `corpus/` des Repositorys, außer **Shop checkout**, von dem die Apps eine eigene Fassung haben.
