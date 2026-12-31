# Ein Diagramm exportieren

**File ▸ Export** speichert ein Diagramm als SVG, PNG, PDF, draw.io oder BPMN. Der Dialog zeigt die aktuelle Ansicht und fragt nach drei Dingen:

| Er fragt nach | Was du wissen solltest                                                                                              |
| ------------- | ------------------------------------------------------------------------------------------------------------------- |
| **File name** | Anfangs ist es der Name des Diagramms. Gib den Namen ohne Endung ein; das Format ergänzt seine eigene               |
| **Format**    | SVG und PNG enthalten eine Ansicht. PDF, draw.io und BPMN enthalten eine Seite für jede Ansicht, die du einschließt |
| **Include**   | Die aktuelle Ansicht oder alle Ansichten                                                                            |

Alle Ansichten als SVG oder PNG ergeben eine Datei pro Ansicht. Ihr Name besteht aus dem Dateinamen, einem Bindestrich und der Ansicht: `shop-Containers.svg`, `shop-Components.svg`.

## Wohin die Dateien kommen

| App         | Eine Datei                                                     | Mehrere Dateien                                                  |
| ----------- | -------------------------------------------------------------- | ---------------------------------------------------------------- |
| Web-App     | Der Browser lädt sie herunter                                  | Der Browser lädt jede einzeln herunter                           |
| Desktop-App | Ein Speicherdialog öffnet sich, der Name ist schon eingetragen | Du wählst einen Ordner; die App fragt, bevor sie Dateien ersetzt |

## PDF

Jede Seite hat die Größe ihrer Ansicht und bleibt bei jedem Zoom scharf. Der Text steht in der Schrift, die das Diagramm auf der Zeichenfläche hat, und du kannst ihn auswählen, durchsuchen und kopieren.

Einiges wird als Bild eingefügt, mit 288 Punkten pro Zoll, weil das PDF es nicht als Zeichnung oder Text enthalten kann:

- Namen auf Chinesisch, Japanisch, Koreanisch, Arabisch oder Hebräisch und Emojis
- Text in einer eigenen Schrift (`fontFamily`), außer Helvetica und Arial
- Formen aus Bibliotheken und importierte Bilder mit Verläufen, Schatten oder Fotos

Das sieht aus wie auf der Zeichenfläche, aber der Text darin lässt sich nicht auswählen.

## draw.io

Eine UML-Komponente, die ihre Schnittstellen auflistet, wird in draw.io zu einem Klassenkasten mit einer Zeile für jeden Namen. Ein Klassenkasten kann keine anderen Elemente enthalten, eine Komponente mit Elementen darin wird deshalb ohne ihre Listen exportiert. Die App sagt das nach dem Export.

Eine Ansicht, deren Notation die Elemente des Modells an anderen Stellen zeichnet, etwa `er:chen` oder `uml:interfacelists`, wird so exportiert, wie ihre Bibliothek sie ohne die Notation zeichnet. Auch das sagt die App.
