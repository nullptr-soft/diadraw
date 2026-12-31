# Text und Eigenschaften ausblenden

Die Web-App und die Desktop-App zeigen links den Text, in der Mitte die Zeichenfläche und rechts den Bereich Properties. Blende eine der Seiten aus, um der Zeichenfläche das ganze Fenster zu geben, etwa um ein Diagramm zu präsentieren oder auf einem kleinen Bildschirm zu zeichnen.

Drücke auf dem Mac ⌘, wo auf dieser Seite Ctrl steht, und ⌥, wo Alt steht.

## Text und Zeichenfläche

Der Umschalter in der Mitte der oberen Leiste wählt, was das Fenster zeigt. **View ▸ Workspace** bietet dieselben drei Möglichkeiten.

| Arbeitsbereich | Das Fenster zeigt                |
| -------------- | -------------------------------- |
| **Source**     | Nur den Text                     |
| **Split**      | Den Text neben der Zeichenfläche |
| **Canvas**     | Nur die Zeichenfläche            |

Ctrl+B blendet den Text aus und wieder ein: Von **Split** oder **Source** geht es zu **Canvas** und von **Canvas** zu **Split**.

Zieh in **Split** die Grenze zwischen Text und Zeichenfläche, um die Breite des Textes zu ändern. Nach dem Ausblenden kommt der Text in dieser Breite zurück.

Ein ausgeblendeter Textbereich arbeitet weiter. Das Diagramm wird nach wie vor aus dem Text gezeichnet, eine Änderung auf der Zeichenfläche landet also darin, und Undo nimmt sie zurück. War die Schreibmarke beim Ausblenden im Text, gehen die Tasten an die Zeichenfläche.

## Der Bereich Properties

Der Bereich zeigt die Eigenschaften dessen, was auf der Zeichenfläche ausgewählt ist. Ist nichts ausgewählt, zeigt er die des Diagramms und der Ansicht. Etwas auszuwählen öffnet den Bereich nicht.

| Ziel                             | So geht es                                                                                                                             |
| -------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------- |
| Den Bereich ein- oder ausblenden | Wähle **View ▸ Properties**, drücke Ctrl+Alt+B oder nimm die Schaltfläche Properties am rechten Ende der Leiste über der Zeichenfläche |
| Ihn schließen                    | Klicke auf das × in seiner Kopfzeile                                                                                                   |
| Seine Breite ändern              | Zieh seine Grenze zur Zeichenfläche                                                                                                    |
| Ihn offen halten                 | Klicke auf die Nadel in seiner Kopfzeile oder wähle **View ▸ Pin Properties**                                                          |

Die Nadel entscheidet, was Escape auf der Zeichenfläche oder ein Klick auf freie Fläche mit dem Bereich macht:

| Nadel | Der Bereich                                                            |
| ----- | ---------------------------------------------------------------------- |
| Aus   | Schließt sich                                                          |
| An    | Bleibt offen und zeigt die Eigenschaften des Diagramms und der Ansicht |

- Ein mindestens 1400 Pixel breites Fenster öffnet sich mit eingeblendetem und angeheftetem Bereich. Ein schmaleres öffnet sich mit geschlossenem Bereich.
- Ein angehefteter Bereich, den du schließt, ist immer noch angeheftet, wenn du ihn wieder öffnest.
- **View ▸ Pin Properties** ist verfügbar, solange der Bereich eingeblendet ist.

## Was ein Fenster behält

Jedes Fenster hat seinen eigenen Arbeitsbereich, eigene Breiten und eine eigene Nadel. Nichts davon steht im Text des Diagramms. Ein geöffnetes oder neu geladenes Fenster beginnt wieder in **Split**, mit den anfänglichen Breiten.

Ein Fenster, das schmaler als 980 Pixel ist, ist für einen kleinen Bildschirm eingerichtet:

- **Split** setzt die Zeichenfläche über den Text.
- Der Bereich Properties öffnet sich über der Zeichenfläche und hat keine Nadel.
- Die Menüs liegen hinter der Schaltfläche ☰ oben links.

## Präsentieren

Wähle **View ▸ Present**, klicke oben rechts auf die Schaltfläche Present oder drücke Ctrl+Eingabe. Die Ansicht füllt den Bildschirm, passend vergrößert oder verkleinert, mit einer kleinen Leiste darunter. Die Leiste nennt die Ansicht und ihren Platz unter den Ansichten, etwa `2 / 3`.

| Ziel                                          | So geht es                                                                                          |
| --------------------------------------------- | --------------------------------------------------------------------------------------------------- |
| Zur nächsten Ansicht gehen                    | Drücke →, Bild ab oder die Leertaste, oder klicke in der Leiste auf den Pfeil nach rechts           |
| Zur vorherigen Ansicht gehen                  | Drücke ← oder Bild auf, oder klicke in der Leiste auf den Pfeil nach links                          |
| Vergrößern oder verkleinern                   | Drücke + oder -, oder klicke in der Leiste auf **+** oder **−**                                     |
| Am Zeiger zoomen                              | Halte Ctrl gedrückt und scrolle, oder zieh auf einem Trackpad zwei Finger zusammen oder auseinander |
| Eine vergrößerte Ansicht verschieben          | Zieh sie, oder scrolle                                                                              |
| Die Ansicht wieder an den Bildschirm anpassen | Drücke 0, oder klicke in der Leiste auf die Zoomstufe                                               |
| Die Präsentation beenden                      | Drücke Escape, oder klicke in der Leiste auf **Exit**                                               |

Auf die letzte Ansicht folgt die erste, und jede Ansicht beginnt an den Bildschirm angepasst. Auch die Zoomtasten des Editors funktionieren. Am Ende bearbeitest du die Ansicht weiter, die auf dem Bildschirm war, und das Präsentieren ändert nichts am Text.

## Wo das Diagramm liegt

Öffnet die App ein Diagramm oder wählst du eine andere Ansicht, ist die ganze Ansicht zu sehen:

- Ein Diagramm, das größer als die Zeichenfläche ist, wird passend verkleinert.
- Ein kleineres wird mit 100 % gezeichnet.
- Beide bleiben in der Mitte der Zeichenfläche, wenn sich die Größe des Fensters oder der Bereiche ändert.

Der Zoom wird unten links auf der Zeichenfläche eingestellt, und das Menü **View** hat dieselben Befehle.

| Bedienelement   | Wirkung                                                                                     | Tasten            |
| --------------- | ------------------------------------------------------------------------------------------- | ----------------- |
| **−** und **+** | Verkleinern und vergrößern                                                                  | Ctrl+- und Ctrl+= |
| Die Prozentzahl | Geht zurück zu 100 %                                                                        | Ctrl+0            |
| **Fit view**    | Passt die Ansicht ein und hält sie eingepasst, wenn sich die Größe der Zeichenfläche ändert | Ctrl+Umschalt+H   |

Zoomst du von Hand, schaltet das **Fit view** aus, und die Ansicht behält dann ihren Zoom. Scrollen mit gedrückter Taste Ctrl oder das Zusammen- und Auseinanderziehen zweier Finger auf einem Trackpad zoomt am Zeiger.

## Die Statuszeile unter dem Text

| Teil                    | Was er zeigt                                                         |
| ----------------------- | -------------------------------------------------------------------- |
| Links die Anzahl        | **No problems** oder die Fehler und Warnungen: `1 error, 2 warnings` |
| Rechts die Schreibmarke | Ihre Zeile und Spalte: `Ln 3, Col 19`                                |

Klicke auf die Anzahl, um den ersten Fehler im Text auszuwählen oder die erste Warnung, wenn es keine Fehler gibt.

## Vom Text zur Zeichenfläche

Klicke mit der rechten Maustaste in den Text und wähle **Reveal on canvas**:

| Rechtsklick auf                                 | Reveal on canvas                                               |
| ----------------------------------------------- | -------------------------------------------------------------- |
| Die Deklaration eines Elements                  | Wählt das Element auf der Zeichenfläche aus und scrollt zu ihm |
| Die Anweisung einer Linie                       | Wählt die Linie aus                                            |
| Die Deklaration einer Ansicht, etwa `view ci {` | Zeigt diese Ansicht                                            |

Zeichnet die Ansicht auf dem Bildschirm das Element oder die Linie nicht, sagt die App das und wählt nichts aus.

## Text und Zeichenfläche verweisen aufeinander

Jede Seite zeigt, wo du auf der anderen bist:

| Wenn du                                                                                 | Die andere Seite                                                             |
| --------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------- |
| Formen oder Linien auf der Zeichenfläche auswählst                                      | Der Text markiert jede Deklaration mit einer Tönung und einem Balken daneben |
| Eine einzelne Form auf der Zeichenfläche auswählst                                      | Die Schreibmarke springt außerdem zum Namen der Form im Text                 |
| Die Schreibmarke in die Deklaration eines Elements oder die Anweisung einer Linie setzt | Die Zeichenfläche umrandet diese Form oder Linie                             |
| Irgendwo im Text auf den Namen eines Elements zeigst                                    | Die Zeichenfläche tönt diese Form leicht                                     |
| Etwas auf der Zeichenfläche änderst                                                     | Die geschriebenen Zeilen leuchten im Text kurz auf                           |

Die Umrandung ist keine Auswahl: Die Tasten der Zeichenfläche wirken weiterhin auf das, was dort ausgewählt ist. Nichts davon schreibt etwas in deinen Text.
