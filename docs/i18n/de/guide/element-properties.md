# Eigenschaften auf der Zeichenfläche bearbeiten

Ein Element ist mehr als ein Kasten mit einem Namen. Seine Art entscheidet, wie es gezeichnet wird, `classifier` und `description` ergänzen Einzelheiten, `shape` wählt einen Umriss, Tags fassen es zum Gestalten zusammen, `style` ändert sein Aussehen, und `prop` speichert alles andere, was du bei ihm aufheben willst:

```diadraw example
model {
  web = container "Web app" classifier "React"
  db = database "Orders DB" classifier "Postgres" tag "pii" prop "owner" "Ann" description "Orders and their lines."
  web -> db "writes"
}
```

All das kannst du im Text schreiben, aber du musst nicht. Wähle auf der Zeichenfläche ein Element aus, und der [Bereich Properties](panels.md#der-bereich-properties) neben der Zeichenfläche zeigt seine Felder.

## Was der Bereich zeigt

| Ausgewählt     | Der Bereich zeigt                                                                                                                                                                               |
| -------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Nichts         | Das Dokument: seine [Ansicht, sein Design und seine Stile](styles-and-themes.md#design-und-stile-des-dokuments) sowie [Titel und Beschreibung](#titel-und-beschreibung-des-modells) des Modells |
| Ein Element    | [Die Felder des Elements](#die-felder-eines-elements), unter seiner Beschriftung, seiner Art und seiner ID                                                                                      |
| Eine Linie     | [Die Felder der Beziehung](relationship-properties.md)                                                                                                                                          |
| Eine Anmerkung | [Ihre eigenen Felder](annotating-a-view.md#eine-bearbeiten)                                                                                                                                     |
| Mehreres       | Wie viele ausgewählt sind, und nichts zum Bearbeiten                                                                                                                                            |

Der Bereich bleibt neben der Zeichenfläche, egal was ausgewählt ist. Etwas auszuwählen verschiebt das Diagramm also nie.

## Die Felder eines Elements

Die Felder stehen in vier Rubriken. **General** und **Appearance** sind anfangs offen, **Layout** und **Advanced** eingeklappt.

Klicke auf den Titel einer Rubrik, um sie zu öffnen oder einzuklappen. Die App merkt sich in diesem Browser für jedes Dokument, welche Rubriken du geöffnet hast. Zeig auf den Titel eines Feldes, um zu sehen, wie der Text es nennt.

### Die Rubrik General

| Feld      | Was es schreibt                       | Wie du es ausfüllst                                                                                                                           |
| --------- | ------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------- |
| **Label** | Die Beschriftung in Anführungszeichen | Beliebiger Text. Bleibt es leer, ist die Beschriftung `""`, und der Kasten hat keinen eigenen Text; tippe die ID ein, um sie wieder zu zeigen |
| **Kind**  | Die Art nach `=`                      | `container`, `database`, `person`, … oder `alias:kind` aus einer Bibliothek                                                                   |
| **Shape** | `shape …` in `style ID { … }`         | Eine Grundform wie `cylinder` oder `hexagon` oder die Form einer Bibliothek. Siehe [sein eigenes Aussehen](element-look.md)                   |

**Kind** ist eine Auswahlliste, die auch einen getippten Wert annimmt. Sie enthält die eingebauten Arten und die aus den Bibliotheken des Dokuments.

### Die Rubrik Appearance

**Appearance** ist das eigene Aussehen des Elements: seine Farben, seine Linie, sein Text und bei einem Port seine Seite. [Das Aussehen eines Elements](element-look.md) beschreibt die Einstellungen und den Farbwähler.

### Die Rubrik Layout

| Feld                               | Was es schreibt                          | Wie du es ausfüllst                                                                                    |
| ---------------------------------- | ---------------------------------------- | ------------------------------------------------------------------------------------------------------ |
| **Direction**, bei einem Container | `layout of … direction …` in der Ansicht | In welche Richtung sein Inhalt läuft; siehe [Container](layouts.md#container)                          |
| **Attached to**                    | `on …`                                   | Die vollständige ID des Elements, an dem dieses hängt, etwa die Aufgabe eines angehefteten Ereignisses |
| **In groups**                      | `in …`                                   | Die vollständigen IDs der Gruppen, zu denen es gehört, durch Kommas getrennt: `finance, europe`        |

### Die Rubrik Advanced

**Advanced** beginnt mit den Farbfeldern der [vordefinierten Stile](styles-and-themes.md#vordefinierte-stile) und endet mit [Shared styles](styles-and-themes.md#gemeinsame-stile-eines-elements), den Stilblöcken, die für das Element gelten.

| Feld             | Was es schreibt                      | Wie du es ausfüllst                                                                                    |
| ---------------- | ------------------------------------ | ------------------------------------------------------------------------------------------------------ |
| **Id**           | Die ID vor `=`                       | Ein Name wie `orders`. Alle Verweise folgen ihm: siehe [Ein Element umbenennen](renaming.md)           |
| **Classifiers**  | Je Eintrag ein `classifier "…"`      | [Chips](#chips-und-zeilen), etwa `entity` und `Java`                                                   |
| **Description**  | `description "…"`                    | Beliebiger Text. Siehe [unten](#beschreibungen)                                                        |
| **Tags**         | Je Tag ein `tag "…"`                 | Chips, etwa `external` und `legacy`                                                                    |
| **Facts**        | Je eine Angabe `name value`          | Einer pro Zeile, die Fakten, die seine Art deklariert, etwa `trigger message`                          |
| **Compartments** | Je Eintrag eine Zeile unter dem Kopf | Einer pro Zeile, zuerst das Wort für seinen Teil des Kastens: `attribute + id: UUID`, `method + pay()` |
| **Properties**   | Ein `prop "…" "…"` pro Schlüssel     | Eine Zeile für jeden Schlüssel                                                                         |

Die Hilfe unter **Facts** zählt die Fakten der Elementart auf.

### Chips und Zeilen

**Classifiers** und **Tags** zeigen jeden Eintrag als Chip, und **Properties** ist eine Tabelle aus Schlüsseln und Werten.

| Ziel                                          | So geht es                                                                                                          |
| --------------------------------------------- | ------------------------------------------------------------------------------------------------------------------- |
| Einen Klassifikator oder einen Tag hinzufügen | Tippe ihn ein und drücke dann die Eingabetaste oder ein Komma. Das Feld schlägt die vor, die das Dokument verwendet |
| Einen entfernen                               | Klicke auf sein **×**, oder drücke im leeren Feld die Rücktaste, um den letzten zu entfernen                        |
| Eine Eigenschaft hinzufügen                   | Klicke auf **+** und tippe dann Schlüssel und Wert ein                                                              |
| Eine Eigenschaft ändern                       | Bearbeite ihren Schlüssel oder ihren Wert und drücke die Eingabetaste                                               |
| Eine Eigenschaft entfernen                    | Klicke auf ihr **−**                                                                                                |

## Eine Änderung übernehmen

| Feld                                          | Wann sie gilt                                                                                                        |
| --------------------------------------------- | -------------------------------------------------------------------------------------------------------------------- |
| Ein einzeiliges Feld                          | Wenn du die Eingabetaste drückst oder nach dem Ändern zu einem anderen Feld gehst                                    |
| **Label**                                     | Ebenso. Umschalt+Eingabe beginnt eine neue Zeile                                                                     |
| **Description**, **Facts**, **Compartments**  | Wenn du das Feld verlässt oder Ctrl+Eingabe drückst (⌘Eingabe auf dem Mac). Die Eingabetaste beginnt eine neue Zeile |
| Eine Liste, ein Häkchen, eine Farbe, ein Chip | Sofort                                                                                                               |

Escape setzt ein Feld zurück. Jede Änderung ist ein Rückgängig-Schritt, gemeinsam mit dem Texteditor: Ctrl+Z (⌘Z auf dem Mac) auf einer der beiden Seiten nimmt sie zurück.

Eine Beschriftung kann mehrere Zeilen haben, im Feld **Label** eines Elements oder einer Beziehung und in dem Feld, das ein Doppelklick auf eine Form oder Linie auf der Zeichenfläche öffnet. Im Text ist der Zeilenumbruch `\n`: `web -> db "reads\nand writes"`.

Leerst du **Shape**, **Description** oder **Attached to**, verschwindet diese Eigenschaft. Leerst du **Compartments** oder entfernst jeden Chip oder jede Zeile, verschwinden sie alle.

### Werte, die abgelehnt werden

Ein Wert, der abgelehnt würde, ist beim Tippen rot umrandet, und der Tooltip des Feldes sagt, warum. Die Umrandung verschwindet, sobald der Wert gültig ist.

| Feld                | Abgelehnt                                                                                |
| ------------------- | ---------------------------------------------------------------------------------------- |
| **Id**              | Ein Wert, der kein Name ist, oder ein Name, der schon vergeben ist                       |
| **Kind**, **Shape** | Ein Wert, der kein Name ist, etwa mit Leerzeichen oder anderen Satzzeichen               |
| **Other**           | Ein Schlüssel mit `=` oder `;` darin. Auch ein Wert kann kein `;` enthalten, wie im Text |
| **Shared styles**   | Eine Zeile, die sich nicht lesen lässt oder die nicht für das Element gilt               |
| **Compartments**    | Eine Zeile, deren erstes Wort keiner der Abschnitte der Art ist                          |

Eine `uml:class` hat die Abschnitte `parameter`, `attribute` und `method`, und ein `container` hat keinen. Wird eine Art oder eine Form abgelehnt, sagt auch die Statuszeile, warum, und es wird nichts geschrieben.

Auch eine Bearbeitung, die einen Fehler in den Text brächte, wird abgelehnt. Eine Meldung unten auf der Zeichenfläche sagt, warum, und es wird nichts geschrieben. Zwei Beispiele:

- Der Fakt `abstract true`, weil der Text `abstract` als Teil des Aussehens des Elements liest.
- Eine neue Art in **Kind**, die die Abschnitte des Elements nicht annimmt. Leere zuerst **Compartments**.

## Beschreibungen

In **Description** beginnt die Eingabetaste eine neue Zeile. Eine mehrzeilige Beschreibung wird als Blockstring geschrieben, eine Textzeile pro Zeile, eingerückt unter dem Element:

```
model {
  db = container "Orders DB" classifier "Postgres" description """
    Orders and their lines.

    Archived after two years.
  """
}
```

So kannst du sie auch im Text tippen. `"""` öffnet und schließt sie, und die Einrückung, die alle Zeilen gemeinsam haben, gehört nicht zur Beschreibung (siehe die [DSL-Referenz](../dsl/syntax.md#blockstrings)).

Die Zeichenfläche zeichnet die Beschreibung unter Beschriftung und Klassifikatoren, in kleinerer Schrift. Der Kasten wird dafür höher und bei langen Zeilen breiter: bis zu 240 px oder 320 px bei einer Raute oder einer Ellipse. Längere Zeilen werden umbrochen, und Zeilenumbrüche und Leerzeilen bleiben erhalten.

Nur die Beschriftung zeigen:

- Kreise;
- Beschriftungen, die außerhalb der Form stehen: Akteure, `labelPosition` und `verticalLabelPosition`;
- Zeichnungen, die ihre Beschriftung innen haben;
- Importe aus draw.io mit einem eigenen `style`;
- Elemente, die als Grenze um ihre Kinder gezeichnet sind.

## Titel und Beschreibung des Modells

Ein Modell kann sagen, wie es heißt und wovon es handelt. Beides steht im Kopf des Blocks `model`, geschrieben wie Beschriftung und Beschreibung eines Elements:

```
model "Order system" description """
  How an order goes from the shop to the warehouse.

  Owned by the checkout team.
""" {
  shop = system "Shop"
}
```

Klicke auf eine leere Stelle der Zeichenfläche, und der Bereich Properties zeigt beides als die ersten zwei Felder unter **General**:

| Feld            | Was es schreibt                  | Wie du es ausfüllst                                                                       |
| --------------- | -------------------------------- | ----------------------------------------------------------------------------------------- |
| **Title**       | Die Beschriftung nach `model`    | Beliebiger Text in einer Zeile. Leer entfernt sie                                         |
| **Description** | `description "…"` nach dem Titel | Beliebiger Text. Die Eingabetaste beginnt eine neue Zeile, leer entfernt die Beschreibung |

Der Titel ändert sich, wenn du die Eingabetaste drückst oder das Feld verlässt, die Beschreibung, wenn du es verlässt. Escape setzt das Feld zurück. Eine Beschreibung mit mehr als einer Zeile wird als Blockstring geschrieben.

Beides gehört zum Modell, nicht zu einer Ansicht. Es sagt nichts darüber, wie das Diagramm gezeichnet wird, und keine Ansicht zeichnet es: Die Überschrift einer Ansicht ist eine Dekoration [`text`](../dsl/decorations-and-connectors.md).

## Beziehungen

Wähle eine Linie aus, und der Bereich zeigt die Beziehung. Siehe [Eigenschaften einer Beziehung auf der Zeichenfläche](relationship-properties.md).

## Was mit deinem Text passiert

Maßgeblich bleibt der Text. Jede Änderung im Bereich wird also zu einer Änderung in der Datei, und der Bereich schreibt so wenig wie möglich:

| Änderung                          | Im Text                                                                                               |
| --------------------------------- | ----------------------------------------------------------------------------------------------------- |
| Ein geänderter Wert               | Wird dort ersetzt, wo du ihn geschrieben hast: Eine neue Art ersetzt nur die Art, auch in einem Pfeil |
| Eine geleerte Eigenschaft         | Wird gelöscht, samt dem Leerzeichen davor                                                             |
| Eine neue Eigenschaft             | Kommt hinter die letzte in der Zeile, vor einen `{ … }`-Rumpf oder einen Kommentar                    |
| Die neue Beschriftung einer Linie | Kommt direkt hinter ihr Ziel, wo Beschriftungen stehen                                                |
| Tags und Klassifikatoren          | Die behaltenen bleiben, wo sie sind, und neue kommen ans Ende                                         |

Kommentare, Ausrichtung, der Rumpf des Elements und alles andere in der Datei bleiben unberührt. Änderst du die Beschriftung im Bereich, wird aus

```
    web = container "Web app" classifier "React" tag "edge"  // storefront
```

dies:

```
    web = container "Storefront" classifier "React" tag "edge"  // storefront
```

## Gut zu wissen

| Worum es geht                 | Was du wissen solltest                                                                                                                           |
| ----------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------ |
| Eines auf einmal              | Wähle zum Bearbeiten ein einzelnes Element oder eine einzelne Linie aus. Sind mehrere ausgewählt, sagt der Bereich nur, wie viele                |
| Ein Element löschen           | Sein eigener Stilblock verschwindet mit ihm, so wie er ihm folgt, wenn du [es umbenennst](renaming.md)                                           |
| Das Aussehen einer ganzen Art | Es gehört in einen `style`-Block, nicht in **Appearance** bei jedem Element. **Shared styles** bearbeitet die Blöcke, die für das Element gelten |
| Ein Port                      | Füge einen mit [**Diagram ▸ Add port**](relationships.md#ports-und-schnittstellen-auf-der-zeichenfläche-hinzufügen) hinzu                        |
| Wo es das gibt                | Web-App und Desktop-App                                                                                                                          |
