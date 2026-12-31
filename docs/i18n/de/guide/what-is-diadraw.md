# Was ist DiaDraw?

DiaDraw ist ein kostenloses Programm, mit dem du Diagramme als Text und auf einer Zeichenfläche zeichnest. Beide zeigen ein Modell: Schreibst du eine Zeile, erscheint ein Kasten; ziehst du den Kasten, folgt der Text.

```diadraw example title="Ein Onlineshop"
model {
  customer = person "Customer"
  shop = container "Web shop"
  orders = database "Orders"
  bank = system "Bank"

  customer -> shop "buys"
  shop -> orders "stores"
  shop -> bank "charges the card"
}

view overview {
  include *
  layout direction right
}
```

## Text und Zeichenfläche

| Wo du arbeitest       | Du                                                                                  | DiaDraw                                                                           |
| --------------------- | ----------------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| Im Text               | Du sagst, was es gibt und was verbunden ist                                         | Ordnet die Kästen an und führt die Linien                                         |
| Auf der Zeichenfläche | Du fügst Formen mit der Maus hinzu, verbindest, ziehst, beschriftest und färbst sie | Schreibt das, was du getan hast, in wenigen Zeilen und lässt den Rest, wie er ist |

Du kannst nur das eine verwenden und das andere nie öffnen. Gespeichert wird der Text, eine kleine `.draw`-Datei. Ein Kasten hat darin keine Koordinaten, bis du ihn an einen eigenen Platz ziehst. Deshalb liest sich eine Änderung am Diagramm gut in einem Git-Diff.

## Ein Modell, viele Diagramme

Die meisten Zeichenprogramme speichern eine Seite voller Formen. DiaDraw speichert ein **Modell**, also was es gibt und wie es verbunden ist, und zeichnet **Ansichten** davon. Ändere die Beschriftung eines Dienstes einmal, und jede Ansicht zeigt sie.

[DiaDraw in neun Konzepten](https://nullptr-soft.github.io/diadraw/de/learn/concepts/) erklärt den Rest.

## Was du zeichnen kannst

- [Softwarearchitektur in C4](c4-diagrams.md)
- [Flussdiagramme](flowcharts.md)
- [Sequenzdiagramme](sequence-diagrams.md)
- [UML](uml.md)
- [ER-Diagramme einer Datenbank](er-diagrams.md)
- [Geschäftsprozesse in BPMN](bpmn-diagrams.md)
- [Systeme auf AWS und Google Cloud](cloud-diagrams.md)

Alles andere [zeichnest du frei](freeform-diagrams.md): Du platzierst jede Form selbst.

## Wenn du ein anderes Werkzeug verwendest

| Du zeichnest mit                            | Was sich ändert                                                                                                                                      | Deine Diagramme                                          |
| ------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------- |
| draw.io oder einer ähnlichen Zeichenfläche  | Das Layout entsteht von selbst, und du kannst trotzdem alles verschieben. Die Datei ist lesbarer Text. Eine importierte Seite behält ihre Positionen | [Importiere `.drawio`](import-export.md#drawio)          |
| Mermaid oder PlantUML                       | Eine Sprache für alle Diagrammtypen, die sie zeichnet, und eine Zeichenfläche für das, was sich leichter ziehen als schreiben lässt                  | [Importiere beide](import-export.md)                     |
| Structurizr                                 | Dieselbe Idee eines Modells mit Ansichten, mehr Diagrammtypen und die Zeichenfläche                                                                  | [Importiere es](import-export.md#structurizr)            |
| einem Modellierungswerkzeug, das BPMN liest | Der Prozess ist Text neben deinem Code                                                                                                               | [Importiere `.bpmn`](import-export.md#bpmn-dmn-und-cmmn) |

## Wann ein anderes Werkzeug besser passt

| Du brauchst                          | In DiaDraw                                                                                               |
| ------------------------------------ | -------------------------------------------------------------------------------------------------------- |
| Mehrere Personen in einem Diagramm   | Zwei Personen können es nicht gleichzeitig bearbeiten. Sie können Dateien, Links und Git-Branches teilen |
| Freihandskizzen                      | Es gibt keinen Stift                                                                                     |
| Diagramme von Zahlen oder Zeitplänen | Es gibt keine Kreis-, Balken- oder Gantt-Diagramme                                                       |

## Wo es läuft und wo deine Diagramme bleiben

Die [Web-App](https://nullptr-soft.github.io/diadraw/app/) braucht weder Installation noch Konto. Es gibt auch eine Desktop-App, eine Befehlszeile, eine Erweiterung für VS Code und mehr: [DiaDraw installieren](install.md) zählt sie auf.

Ein Diagramm bleibt dort, wo du es speicherst: auf deiner Festplatte, im Browser oder in [deinem eigenen Google Drive oder OneDrive](cloud-storage.md). DiaDraw hat keinen Server, der Diagramme aufbewahrt.

DiaDraw ist Open Source unter der MIT-Lizenz. Für die Symbole von AWS und Google Cloud gelten die Bedingungen ihrer Eigentümer: [Credits](../credits.md) nennt sie.

## Weiter

[Zeichne dein erstes Diagramm](https://nullptr-soft.github.io/diadraw/de/start/first-diagram/). Es dauert ein paar Minuten, und du musst nichts installieren.
