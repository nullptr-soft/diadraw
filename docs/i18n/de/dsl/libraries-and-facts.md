# Eigenschaften, die DiaDraw liest

`prop "key" "value"` speichert jeden Schlüssel. Die Schlüssel auf dieser Seite liest DiaDraw.

## Schlüssel aus draw.io

Der draw.io-Import schreibt die Schlüssel, die mit `drawio.` beginnen. Dazu gehören:

| Schlüssel                             | Was er behält                                                                              |
| ------------------------------------- | ------------------------------------------------------------------------------------------ |
| `drawio.id`                           | Die ID der draw.io-Zelle, aus der ein Element importiert wurde                             |
| `drawio.style`                        | Die unveränderte Stilzeichenkette von draw.io, für den Export                              |
| `drawio.key`                          | Den Text der Schlüsselspalte einer Tabellenzeile, wo er mehr sagt als die Fakten der Zeile |
| `drawio.keyWidth`, `drawio.nameWidth` | Die Breiten der Zellen für Schlüssel und Namen einer Tabellenzeile                         |
| `drawio.derived`                      | `"1"` bei einem Element, das der draw.io-Import selbst ergänzt hat                         |

Der draw.io-Export gibt dem Element `drawio.id` zurück. Der Schlüssel ändert nicht, wie das Element gezeichnet wird (das tut das Design `drawio`, siehe [Aus draw.io importierte Diagramme](drawio-diagrams.md#das-design-drawio)).

`drawio.key`, `drawio.keyWidth` und `drawio.nameWidth` stehen bei einer Zeile, die aus einer Tabelle Entity Relation von draw.io importiert wurde. Sie bewahren das Aussehen der Zeile in draw.io. Was die Zeile ist (`key true`, `alternate "AK1"`), steht in ihren Fakten.

Ein nummeriertes `FK1` ist ein Schlüssel, der mehr sagt als die Fakten der Zeile. Der draw.io-Export schreibt die Zellen der Zeile aus diesen Schlüsseln zurück:

| Zelle der Zeile                               | Was der Export schreibt                                                                                                                      |
| --------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| Der Schlüssel                                 | `drawio.key`, solange er dieselben Fakten nennt wie die Zeile, sonst die Kennzeichen der Fakten der Zeile, `PK,FK`                           |
| Ein Typ, der seit dem Import dazugekommen ist | Vom Rest der Zeile neben dem Schlüssel: die Hälfte, wenn die behaltene Namensbreite dem Typ keinen Platz lässt, sonst mindestens ein Viertel |

Bei einer importierten er-Form folgt ein behaltenes `drawio.style` beim Export dem Element: Unterstreichung, Striche, doppelte Ellipse und doppelte Raute sagen, was das Element angibt.

Der draw.io-Import ergänzt ein Element für etwas, das draw.io als Teil einer anderen Form zeichnet: das Startereignis eines Ereignis-Teilprozesses, das draw.io als Zeichen in dessen Ecke zeichnet. Der draw.io-Export lässt ein Element mit `drawio.derived "1"` weg, außer wenn eine Linie dorthin führt.

## Schlüssel aus BPMN

Schlüssel, die mit `bpmn.` beginnen, bewahren Einzelheiten von BPMN über Import und Export hinweg. Dazu gehören:

| Schlüssel                                    | Was er behält                                                                          |
| -------------------------------------------- | -------------------------------------------------------------------------------------- |
| `bpmn.triggers`                              | Was ein Ereignis mit `trigger multiple` verbindet, etwa `"message,timer"`              |
| `bpmn.definitionIds`                         | Die IDs der Ereignisdefinitionen des Ereignisses                                       |
| `bpmn.timer`, `bpmn.messageRef` und ähnliche | Was jede Ereignisdefinition nennt                                                      |
| `bpmn.element`                               | Welcher BPMN-Typ ein Element war, wenn seine Art für mehrere steht                     |
| `bpmn.multiplicity`                          | Die Grenzen eines Pools mit `multiple true` als `"min..max"`, wenn sie nicht 2..2 sind |
| `bpmn.attr.<name>`                           | Jedes andere Attribut, unverändert zurückgeschrieben                                   |

`bpmn.triggers`, `bpmn.definitionIds` sowie `bpmn.timer`, `bpmn.messageRef` und ähnliche enthalten die Einzelheiten eines Auslösers, bis diese Einzelheiten Fakten sind. Ein Nachrichtenfluss nennt die Nachricht, die er überträgt, mit seinem Fakt `message`, wenn das Diagramm die Nachricht zeichnet, und behält `bpmn.messageRef`, wenn nicht.

Die Grenzen eines Pools lauten `"0..10"`, oder `".."` für keine. Zum Namen in `bpmn.attr.<name>` siehe [wie ein BPMN-Attribut geschrieben wird](removed-property-keys.md#wie-ein-bpmn-attribut-geschrieben-wird).

`bpmn.element` nimmt Werte wie diese an:

| Wert                   | Bei                                                                                       |
| ---------------------- | ----------------------------------------------------------------------------------------- |
| `"implicitThrowEvent"` | Einem `bpmn:throw`                                                                        |
| `"dataStore"`          | Einem `bpmn:datastore`                                                                    |
| `"property"`           | Einem `bpmn:dataobject`, das die Eigenschaft eines Prozesses ist, die BPMN nicht zeichnet |

Ein Typ, der die Art nicht sein kann, führt zu einer Warnung, ebenso der Schlüssel bei einer Art, die nicht aus der Bibliothek bpmn ist. Geschrieben wird dann der eigene Typ der Art.

## Verwandte Kapitel

### Modelle in mehreren Dateien

`import "people.draw"` liest eine andere `.draw`-Datei und fügt dieser Datei hinzu, was jene deklariert. Siehe [Modelle in mehreren Dateien](models-in-several-files.md).

### Elementarten aus Bibliotheken

Eine Bibliothek kann Elementarten hinzufügen, die ein Dokument über den Alias der Bibliothek nennt, etwa `acme:topic`. Siehe [Elementarten aus Bibliotheken](library-element-kinds.md).

### Notationen

Eine Ansicht kann die Arten einer Bibliothek mit `notation` anders zeichnen, etwa `notation er:chen`. Siehe [Notationen](notations.md).

### Fakten einer Art

Eine Bibliotheksart kann Fakten deklarieren: Angaben, die ihre Elemente oder Linien über sich selbst machen, etwa `trigger timer`. Siehe [Fakten einer Art](kind-facts.md).
