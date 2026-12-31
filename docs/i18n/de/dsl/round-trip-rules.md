# Regeln für das Zurückschreiben

Fünf Regeln sagen, wie der Text eine Bearbeitung auf der Zeichenfläche oder einen Import übersteht:

| Regel                                                                    | Was sie sagt                                                                                                                                                                                                                                   |
| ------------------------------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **1. Verlustfreies Lesen**                                               | Der Baum behält Kommentare und Leerraum                                                                                                                                                                                                        |
| **2. Inhaltliche Änderungen werden zu Korrekturen am Text**              | Ein Hinzufügen, Umbenennen oder Neuverbinden auf der Zeichenfläche ändert die kleinste Textstelle am richtigen Ort                                                                                                                             |
| **3. Geometrische Änderungen werden zu Hinweisen, nicht zu Koordinaten** | Ein Ziehen schreibt `pin`, `align` oder `order` (in einer geschichteten Ansicht, über die erste oder letzte Ebene hinaus, `pin … first` oder `last`), außer in einen Container hinein oder aus ihm heraus, wo das Layout das Element platziert |
| **4. Freie Elemente stehen trotzdem im Text**                            | Notizen, Texte, Rahmen, Legenden und die Pfeile zwischen ihnen gehören zur Ansicht: `note`, `text`, `box`, `legend` und `memo -> api`                                                                                                          |
| **5. Importe statt Kompatibilität**                                      | PlantUML, Mermaid, Structurizr und draw.io werden ins Modell importiert. Ihre Syntax liest DiaDraw nicht direkt                                                                                                                                |

Der Rest dieses Kapitels sagt, was die zweite und die dritte Regel für jede Art von Bearbeitung bedeuten. Die freien Elemente stehen unter [Notizen und Dekorationen](decorations-and-connectors.md).

## Eine Linie neu verbinden

Beim Neuverbinden ändert sich nur das verschobene Ende. Es wird als der kürzeste Verweis geschrieben, der von der Stelle, an der die Beziehung deklariert ist, zum neuen Element führt, oder von der obersten Ebene aus (`.db`), wenn kein anderer es tut.

Ein `route` über die Enden der Linie wird mit ihren neuen Enden geschrieben, und eine benannte Beziehung behält ihre ID und ihr `route name`. Abgeleitete IDs werden neu gebildet, parallele Beziehungen können also neue Nummern bekommen. `from` oder `to` einer Route für das verschobene Ende fällt weg und mit ihm eine Route, die sonst nichts sagt.

[Eine Linie neu verbinden](../guide/relationships.md#eine-linie-neu-verbinden) im Handbuch beschreibt die Schritte.

## Eigenschaften bearbeiten

### Die Eigenschaften eines Elements

Wenn du die Eigenschaften eines Elements im Bereich Properties bearbeitest (Art, Beschriftung, `classifier`, `tag`, `description`, `prop`), werden nur die Angaben neu geschrieben, die sich geändert haben. Das Feld **Shape** und die Einstellungen unter **Appearance** bearbeiten den Block, der das Element nennt.

| Ein Wert, der so ist | Was damit passiert                                        |
| -------------------- | --------------------------------------------------------- |
| Geändert             | Er wird dort ersetzt, wo er steht                         |
| Geleert              | Er wird gelöscht                                          |
| Neu                  | Er wird nach der letzten Angabe der Deklaration angehängt |

Kommentare, die Reihenfolge der Angaben und der Rumpf des Elements bleiben also, wie sie waren (siehe [Eigenschaften auf der Zeichenfläche bearbeiten](../guide/element-properties.md)).

### Die Eigenschaften einer Beziehung

Die Beschriftung einer Beziehung, `classifier`, `->` und ihre Art, `tag` und `prop` werden genauso bearbeitet. Ihr Stil ist der Block, der sie nennt, und eine Linie ohne Namen bekommt zuerst einen (siehe [Eine Linie, die für dich benannt wird](references-and-diagnostics.md#eine-linie-die-für-dich-benannt-wird)).

Ein neuer Name wird als `name = ` vor die Linie geschrieben (und verschwindet dort, wenn du den Namen leerst). Jedes `route` der Linie folgt:

- Ein neuer Name wird auch in der Route geschrieben.
- Eine Route über einen Namen, der wegfällt, wird über die Enden der Linie geschrieben.

### Stilblöcke und Designs

Stilblöcke und Designs, die du auf der Zeichenfläche bearbeitest, verhalten sich genauso, Eintrag für Eintrag:

| Was bearbeitet wird                             | Was im Text geschieht                     |
| ----------------------------------------------- | ----------------------------------------- |
| Ein geänderter Wert                             | Er wird an Ort und Stelle neu geschrieben |
| Ein weggelassener Schlüssel                     | Sein Eintrag wird gelöscht                |
| Ein neuer Schlüssel                             | Er wird an seinen Block angehängt         |
| Ein neuer Block oder eine neue Design-Anweisung | Kommt neben die anderen derselben Sorte   |

Zwei Bearbeitungen betreffen ein deklariertes Design als Ganzes:

- Ein neuer Name ändert nur dieses eine Wort: in der Deklaration, in jeder Anweisung `theme` und in jedem `extends`, das es nennt. Ein Name, den ein `theme` oder ein `extends` schon verwendet, obwohl ihn nichts deklariert, wird abgelehnt.
- Das Entfernen des Designs löscht seine Deklaration samt den Kommentaren darin und am Ende ihrer Zeile. Kommentare darüber bleiben. Jedes `theme` und `extends`, das es nennt, nennt dann das Design, das es erweitert. Erweitert es keines, fällt die Anweisung oder Angabe weg, und eine Ansicht, die dann das Design des Dokuments übernähme, bekommt `theme default`. Wo danach kein bekanntes Design mehr gilt, fallen auch die Anweisungen weg, die die entfernte überschrieben hat. Ein Design, dem sein `}` fehlt, wird nicht entfernt.

Siehe [Stile und Designs auf der Zeichenfläche](../guide/styles-and-themes.md).

### Arten

Auch eine [Art, die das Dokument deklariert](your-own-kinds.md), wird von der Zeichenfläche aus Eintrag für Eintrag bearbeitet: Eine geänderte Grundlage oder Form, ein geänderter Schlüssel oder Abschnitt wird an Ort und Stelle neu geschrieben, auch ein Abschnitt mit neuem Namen, ein entfernter Eintrag wird gelöscht, und ein neuer kommt ans Ende des Blocks der Art. Eine neue Art kommt nach den anderen.

- Ein neuer Name ändert nur dieses eine Wort: in der Deklaration, in den Elementen und Linien der Art, in den Arten, die auf ihr aufbauen, in den Stilblöcken für sie und in den Anweisungen der Ansichten, die Elemente nach ihr auswählen. Ein Name, den etwas im Text schon als Art angibt, obwohl ihn nichts deklariert, wird abgelehnt.
- Das Entfernen der Art löscht ihre Deklaration samt den Kommentaren darin und am Ende ihrer Zeile sowie die Stilblöcke für sie, auch die eines Designs. Kommentare darüber bleiben. Elemente, Linien und Arten, die sie nennen, nennen dann ihre Grundlage, und eine Linie einer Art, die auf `relationship` aufbaut, wird als gewöhnliche Linie geschrieben.
- Eine Art wird nicht entfernt, wenn eine Ansicht Elemente nach ihr auswählt (die Ansicht würde dann andere zeigen), wenn Elemente Zeilen in einem Abschnitt haben, den nur sie deklariert, oder wenn Elemente sie haben und sie auf nichts oder auf `note` aufbaut (das können sie nicht werden).
- Abschnitte in einer neuen Reihenfolge werden nicht verschoben: Der Text wird neu ausgegeben, ohne seine Kommentare.

Siehe [Eigene Arten in den Eigenschaften](../guide/styles-and-themes.md#eigene-arten).

## Die Schritte eines Szenarios bearbeiten

Schritte eines Szenarios, die du im Bereich **Steps** oder auf der Zeichenfläche einer Sequenzansicht bearbeitest, ändern nur die Zeilen der Schritte, um die es geht:

- Ein geänderter Schritt wird in seiner Zeile neu geschrieben und behält Einrückung und Kommentar am Zeilenende.
- Ein neuer Schritt ist eine eigene Zeile.
- Ein verschobener Schritt nimmt die Kommentare über ihm mit.

Wenn im Block nicht jeder Schritt in einer eigenen Zeile steht (zum Beispiel bei einem Rahmen in einer Zeile oder einem Blockkommentar), wird er stattdessen ganz neu geschrieben, ohne die Kommentare darin, und die App sagt das. Siehe [Die Schritte eines Sequenzdiagramms bearbeiten](../guide/scenario-steps.md).

Zwei Bearbeitungen betreffen das Szenario als Ganzes:

- Ein geänderter Titel ändert nur den Text in Anführungszeichen nach `scenario`. Ein Titel, der leer ist oder dem Namen des Szenarios gleicht, wird nicht geschrieben.
- Das Entfernen des Szenarios löscht seine Deklaration und jede Ansicht davon, samt den Kommentaren darin und am Ende ihrer Zeilen. Kommentare darüber bleiben. Es wird abgelehnt, solange die Deklaration einen Fehler hat oder einer der Ansichten ein `}` fehlt, denn dann können darin Zeilen stehen, die das Modell nicht hat.

## Ein Element in einen anderen Container verschieben

Verschiebst du ein Element auf der Zeichenfläche in einen anderen Container, wird seine Deklaration ausgeschnitten und als letzte in den Rumpf des neuen Containers oder in den Modellblock geschrieben. Der Kommentar am Ende ihrer Zeile geht mit, ebenso die Kommentarzeilen oder der Blockkommentar direkt darüber.

### Die Verweise

| Ein Verweis                                                                                 | Was damit passiert                                                                                                                                     |
| ------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Nennt das Element oder etwas darin, steht in ihm oder würde jetzt von seinem Namen verdeckt | Er wird neu geschrieben, als der kürzeste Verweis, der von seiner Stelle aus zum Ziel führt, oder von der obersten Ebene aus, wenn kein anderer es tut |
| Führt weiterhin zum Ziel                                                                    | Er bleibt, wie er ist                                                                                                                                  |

Ein Umbenennen und ein neues Element schreiben die Verweise, die ihr Name verdecken würde, genauso um.

Wenn sich der Text so nicht an Ort und Stelle ändern lässt (eine Ansicht nennt ein Szenario im Element), wird das Verschieben abgelehnt, statt die ganze Datei neu zu schreiben. Siehe [Einen Kasten in einen Container verschieben](../guide/moving.md#einen-kasten-in-einen-container-verschieben).

### Die Hinweise

Im neuen Container platziert das Layout das Element. Deshalb fallen in jeder Ansicht, die es am alten Ort gezeichnet hat, die Hinweise weg, die es dort platziert haben:

- Sein `pin`.
- Jedes `pin` zwischen ihm oder seinem Inhalt und dem, was zurückgeblieben ist.
- Ihre Namen in einem `align` oder `order`, das auch etwas Zurückgebliebenes nennt.

Die Zeilen `pin … at` für seinen Inhalt bleiben, denn sie zählen von seiner Ecke aus. Nur die Zeilen über das Element selbst ändern sich. Sequenzansichten behalten ihre.

| Eine Ansicht mit `layout fixed`       | Was sie tut                                                                                                                                                              |
| ------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Die, in der das Element abgelegt wird | Heftet das Element an                                                                                                                                                    |
| Eine andere                           | Schreibt die Größe aus dem `pin` des Elements als `size` und verliert die Knickpunkte der Linien zwischen seinen Inhalten, die um den alten Platz herum gezeichnet waren |

## Eine Zeile mit einem Fehler

Eine Zeile mit einem Fehler behält ihren Fehler.

- Sie fällt ganz weg, zusammen mit dem Block, in dem sie steht (ein Szenario mit einer solchen Zeile wird nicht entfernt), oder wenn es in ihrer Anweisung nur um das geht, was eine Bearbeitung löscht oder verdeckt.
- Sonst ändern sich darin nur Namen: die von dem, was eine Bearbeitung umbenennt, verschiebt, löscht oder verdeckt.

## Bearbeitungen, die abgelehnt werden

Ein Verschieben, das sich nicht an Ort und Stelle schreiben lässt, wird wie oben gesagt abgelehnt. Ebenso diese:

- Jede andere Bearbeitung, nach der der Text nicht sagen würde, was sie tut, etwa ein Element, das den Namen einer Linie verdeckt, für die eine Ansicht eine Route hat.
- In einem Text mit einem Fehler eine Bearbeitung, die nur durch Neuschreiben der ganzen Datei möglich ist. Die Meldung nennt die Zeile und den Fehler, den du beheben musst.
- In jedem Text eine Bearbeitung, die einen Fehler hinzufügen würde.
- Eine Bearbeitung, die etwas Importiertes ändern würde, denn das steht nicht in dieser Datei. Die Meldung nennt die Datei, die es deklariert (siehe [Modelle in mehreren Dateien](models-in-several-files.md)).

## Ziehen

Ziehst du einen Kasten entlang seiner eigenen Ebene, schreibt das `order` mit den Kästen, an denen er vorbeikam, und dem, neben dem er jetzt liegt:

- Es behält die Pins entlang der Laufrichtung und die Ausrichtungen entlang der Ebene.
- Es nimmt den Kasten aus den anderen Zeilen `order` und aus einem `align` quer zur Ebene heraus.
- Der Kasten kommt in das letzte `order`, das ihn nannte, wenn dort Platz für ihn ist.

Siehe [Nach den Nachbarn ausrichten](../guide/moving.md#nach-den-nachbarn-ausrichten).

Die Ausnahme ist eine Notiz, ein Text, eine Legende oder ein Rahmen, der an einem Punkt platziert ist. Sie werden nach dem Layout platziert. Ein Ziehen heftet sie deshalb mit eigenem `at X, Y` an oder hängt eine Notiz, einen Text oder eine Legende, die auf einem Element abgelegt wird, an dieses an (siehe [Notizen und Dekorationen](decorations-and-connectors.md#auf-der-zeichenfläche)).
