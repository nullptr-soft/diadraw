# Ein Rundgang durch die App

Die Web-App und die Desktop-App haben dasselbe Fenster. Diese Seite benennt seine Teile und sagt, wo du findest, was man zuerst sucht.

![Das Fenster der App mit zwölf nummerierten Teilen: Menüs, der Umschalter Source, Split und Canvas, drei Schaltflächen, Text, Statuszeile, Rückgängig, Add shape, Ansichten, Zeichenfläche, Zoom, Raster und Properties](images/window.png)

## Die Teile des Fensters

| Teil                                        | Wirkung                                                                                                                                       |
| ------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------- |
| 1 · Die Menüs                               | Alle Befehle. In der Desktop-App stehen sie in der Menüleiste deines Systems oder oben im Fenster                                             |
| 2 · **Source**, **Split**, **Canvas**       | Zeigen den Text, beides oder nur die Zeichenfläche. Siehe [Text und Eigenschaften ausblenden](panels.md)                                      |
| 3 · **Present**, **Share link**, **Export** | Zeigen das Diagramm im Vollbild, kopieren einen Link, der es enthält, oder speichern es als Bild oder Datei                                   |
| 4 · Der Text                                | Das Diagramm als Text. Das ist es, was DiaDraw speichert                                                                                      |
| 5 · Die Statuszeile                         | Wie viele Probleme der Text hat und wo der Cursor steht. Klicke auf eine Anzahl, um zum ersten Problem zu springen                            |
| 6 · Rückgängig und Wiederholen              | Ein gemeinsamer Verlauf für Text und Zeichenfläche                                                                                            |
| 7 · **Add shape**                           | Alle Formen, wie sie aussehen, mit einer Suche. Siehe [Eine Form hinzufügen](#eine-form-hinzufügen)                                           |
| 8 · Die Ansicht                             | Welche Ansicht die Zeichenfläche zeichnet. In der Liste kannst du [Ansichten](what-a-view-shows.md) auch hinzufügen, umbenennen und entfernen |
| 9 · Die Zeichenfläche                       | Die gezeichnete Ansicht. Was du hier änderst, wird in den Text geschrieben                                                                    |
| 10 · Zoom                                   | Verkleinern, zurück auf 100 %, vergrößern und **Fit view**                                                                                    |
| 11 · Das Raster                             | Blendet [das Raster](grid.md) ein oder aus                                                                                                    |
| 12 · **Properties**                         | Name, Art und Aussehen dessen, was ausgewählt ist. Die Schaltfläche darüber öffnet und schließt den Bereich                                   |

Die dunkle Leiste neben dem ausgewählten Kasten enthält, was man mit einem Kasten am häufigsten tut: **Rename**, **Connect**, **Duplicate** und, unter den drei Punkten, mehr.

## Ein Diagramm, zwei Seiten

Ein Dokument hat ein `model`, das sagt, was es gibt, und eine oder mehrere Ansichten, je ein `view`. Die Zeichenfläche zeichnet immer eine Ansicht.

- Ändere den Text, und die Zeichenfläche folgt, während du schreibst.
- Ändere die Zeichenfläche, und im Text werden nur die Zeilen neu geschrieben, die sich ändern müssen.
- Wähle einen Kasten auf der Zeichenfläche aus, und der Text markiert die Zeile, die ihn deklariert.

Ein Fehler im Text wird unterstrichen, und eine Zeile über der Zeichenfläche sagt, was nicht stimmt. Der Rest des Diagramms wird weiter gezeichnet.

## Eine Form hinzufügen

Klicke auf **Add shape** oder drücke Umschalt+A. Zuerst kommen die gängigen Formen, dann die Bibliotheken: Flussdiagramme, UML, ER, BPMN, C4, die Clouds und mehr.

![Add shape mit der gewählten Bibliothek Flowchart: ihre Arten nach Gruppen, jede mit einem kleinen Bild](images/add-shape.png)

## Wo du was findest

| Ziel                                             | Verwende                                                                                                                     |
| ------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------- |
| Diagramme öffnen und speichern                   | Das Menü **File**: Dateien auf deinem Computer, in diesem Browser oder in [Google Drive oder OneDrive](cloud-storage.md)     |
| Mit einem Beispiel anfangen                      | **File ▸ Examples…**, wo [die Beispiele](examples.md) nach Notation geordnet sind                                            |
| Das Diagramm eines anderen Werkzeugs übernehmen  | **File ▸ Import…**: Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN und CMMN. Siehe [Import und Export](import-export.md) |
| Ein Bild speichern                               | **Export**: [SVG, PNG, PDF und mehr](exporting.md)                                                                           |
| Jemandem das Diagramm zeigen                     | **Share link**: Der Link selbst enthält das Dokument, es ist also kein Server dazwischen                                     |
| Einen Kasten oder eine Linie ändern              | Wähle das Objekt aus und verwende [den Bereich Properties](element-properties.md)                                            |
| Den Text an einem Kasten oder einer Linie ändern | Doppelklicke darauf                                                                                                          |
| Zwei Kästen verbinden                            | Wähle einen aus und ziehe den runden Griff an seiner Seite auf den anderen. Siehe [Beziehungen](relationships.md)            |
| Den Text aufräumen                               | **Edit ▸ Format source**. Die Einstellungen beschreibt [Den Text formatieren](formatting.md)                                 |
| Gesten und Tasten ansehen                        | **Help ▸ Mouse and keyboard** oder F1                                                                                        |

## Der Rundgang in der App

**Help ▸ Tutorials ▸ Take the tour** zeigt dasselbe Fenster zum Ausprobieren: vier Schritte, etwa zwei Minuten. Siehe [Die Tutorials der App](tutorials.md).
