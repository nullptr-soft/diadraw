# Eine Ansicht mit Anmerkungen versehen

Eine Ansicht kann Dinge enthalten, die zu ihr gehören und nicht zum Modell:

| Anmerkung | Was es ist                                                        |
| --------- | ----------------------------------------------------------------- |
| Notiz     | Eine Bemerkung neben einem Element oder an einem eigenen Platz    |
| Text      | Eine Textzeile, etwa ein Titel                                    |
| Rahmen    | Ein gestrichelter Rahmen um ein paar Elemente                     |
| Legende   | Eine Liste dessen, was die Ansicht zeichnet                       |
| Pfeil     | Eine Linie von einem davon zu einem Element oder zu einem anderen |

Sie werden nur in der Ansicht gezeichnet, in der sie stehen, und die Elemente und Beziehungen des Modells wissen nichts von ihnen. Die Zeilen, die sie schreiben, stehen unter [Notizen und Dekorationen](../dsl/decorations-and-connectors.md) und [Pfeile zu und von Dekorationen](../dsl/decoration-arrows.md).

Ein Rahmen ist eine Bemerkung zu einem einzelnen Bild. Um Formen im Modell zusammenzufassen, mit einem Gruppenumriss in jeder Ansicht, [gruppiere sie](grouping.md).

## Eine hinzufügen

In der Web-App und der Desktop-App stehen die ersten vier in **Add shape** unter **Annotate**, nach **Common shapes**. Auch die Suche nach „note“, „box“ und so weiter findet sie. Ein Klick fügt eine Anmerkung zur Ansicht auf der Zeichenfläche hinzu und wählt sie aus, als eine einzige Änderung, die Undo zurücknimmt.

| Klicke, während dies ausgewählt ist | Was geschrieben wird und wohin die Anmerkung kommt                                                     |
| ----------------------------------- | ------------------------------------------------------------------------------------------------------ |
| **Note**, ein Element               | `note "Note" right of lint`, neben dem Element und mit ihm durch eine gestrichelte Linie verbunden     |
| **Note**, nichts oder mehrere       | `note "Note" at 587, 136`, mit der linken oberen Ecke in der Mitte dessen, was die Zeichenfläche zeigt |
| **Box**, ein Element oder mehr      | `box "Box" around lint unit e2e`, um sie herum                                                         |
| **Box**, nichts                     | `box "Box" at 587, 136 size 240, 160`, an derselben Ecke und 240 mal 160 Einheiten groß                |
| **Text**                            | `text "Text"`, über der Zeichnung                                                                      |
| **Legend**                          | `legend`, rechts von der Zeichnung                                                                     |

Eine Ansicht, die der Text noch nicht enthält, etwa die Ansicht `default` eines Modells ohne Block `view`, wird dabei gleich mitgeschrieben, mit der neuen Zeile darin.

## Eine bearbeiten

Wähle auf der Zeichenfläche eine Notiz, einen Text, einen Rahmen, eine Legende oder einen Pfeil aus und öffne den [Bereich Properties](panels.md#der-bereich-properties). Er zeigt die eigenen Felder der Anmerkung unter **In this view only**:

| Feld                                                           | Bei                            | Was es schreibt                                                       |
| -------------------------------------------------------------- | ------------------------------ | --------------------------------------------------------------------- |
| **Text**                                                       | Notiz, Text und Rahmen         | Der Text nach ihrem Wort                                              |
| **Name**                                                       | Allen fünf                     | `note memo "Retries twice"`: So nennt sie ein Pfeil, der zu ihr führt |
| **Place**                                                      | Notiz, Text, Legende           | `below`, `above`, `left of`, `right of`, `at` oder nichts             |
| **Attached to** (**Beside** bei einem Text oder einer Legende) | Einer Anmerkung an einer Seite | Das Element, neben dem sie steht                                      |
| **Goes around**                                                | Einem Rahmen                   | `around lint unit`                                                    |
| **Appearance**                                                 | Allen fünf                     | [Ihr Aussehen](#das-aussehen-einer-anmerkung)                         |

Jede Änderung ist eine einzige Änderung ihrer Zeile im Text, die Undo zurücknimmt.

Eine leere Beschriftung eines Rahmens verschwindet (`box around lint unit e2e`), denn ein Rahmen braucht keine. Eine Notiz oder ein Text behält seinen Text, wenn das Feld leer bleibt.

**Name** umrandet einen Namen, den es nicht annimmt, und sagt, warum:

- Eine andere Anmerkung der Ansicht hat ihn.
- Ein Element hat ihn.
- Er ist ein Wort, das sagt, wo ein Rahmen oder eine Legende liegt, etwa `around` oder `below`, oder wie groß eine Legende ist (`size`).

Ein neuer Name kommt auch in die Pfeile, die an der Anmerkung enden. Solange es welche gibt, kann eine Anmerkung ihren Namen nicht verlieren.

### Wohin sie kommt

| **Place**                       | Wo die Anmerkung liegt                                                                                    |
| ------------------------------- | --------------------------------------------------------------------------------------------------------- |
| Where it fits                   | Ein Text über der Zeichnung, eine Notiz oder eine Legende rechts davon                                    |
| Below, Above, Left of, Right of | Auf dieser Seite des Elements im Feld darunter, und sie wandert mit ihm; eine Notiz hat eine Linie zu ihm |
| At a place of its own           | Dort, wo sie jetzt gezeichnet ist, bis du sie [ziehst](#verschieben-größe-ändern-und-entfernen)           |

Eine Seite beginnt mit dem Element, das der Anmerkung am nächsten liegt, und das Feld darunter wählt jedes andere, das die Ansicht zeichnet. Eine Anmerkung behält [ihre Größe](#die-größe-einer-anmerkung-ändern), wohin sie auch kommt.

**Goes around** zählt die Elemente eines Rahmens auf. Tippe einen Namen ein oder wähle einen aus, um ein Element hinzuzufügen, und nimm es mit seinem × heraus.

Geht das letzte, bleibt der Rahmen, wo er ist, geschrieben als `at 587, 136 size 240, 160`. Fügst du ein Element hinzu, liegt er wieder um dieses herum.

### Das Aussehen einer Anmerkung

| Feld                                           | Bei                      |
| ---------------------------------------------- | ------------------------ |
| Farbe **Line**, **Line width**, **Line style** | Allen fünf               |
| **Opacity**                                    | Allen fünf               |
| **Fill**, **Text colour**, **Size**, **Style** | Allen außer einem Pfeil  |
| **Rounded**                                    | Text, Rahmen und Legende |
| **Align**, **Vertical**                        | Notiz und Text           |
| **Start**, **End**: die Spitze an jedem Ende   | Einem Pfeil              |

Jede Sorte hat die Felder, die ihre Zeichnung ändern. **Style** ist fett, kursiv und unterstrichen: Die Beschriftung eines Rahmens ist immer fett, und der Text einer Legende kann nur kursiv sein.

Rahmen und Pfeil sind gestrichelt und die Ecken eines Rahmens abgerundet, sofern du nichts anderes sagst: **Solid** schreibt `dashed false`. Ein Text hat keine Umrandung, bis er eine Farbe bei **Fill** oder **Line** hat; Breite, Stil und Ecken gelten für diese Umrandung.

Ein Feld, das nicht gesetzt ist, zeigt **Default** mit dem gezeichneten Wert. Die Schaltfläche neben einem gesetzten (**↶**) stellt es zurück, und **Clear style** stellt alle zurück. Was du einstellst, steht im Block `{ … }` der Zeile im Text, nur in dieser Ansicht:

```
note "Retries twice" right of lint { fill "#ffe0e0" bold true }
box "Checks" around lint unit { dashed false strokeWidth 2 }
```

Eine Notiz, die in mehreren Ansichten vorkommt, ist in jeder eine eigene Zeile, und eine zu bearbeiten lässt die anderen, wie sie sind.

## Verschieben, Größe ändern und entfernen

| Ziel                                                       | So geht es                               | Text                                                            |
| ---------------------------------------------------------- | ---------------------------------------- | --------------------------------------------------------------- |
| Eine Notiz, einen Text oder eine Legende verschieben       | Durch Ziehen                             | Ihre Zeile bekommt `at` und die Stelle: `legend at 500, 72`     |
| Einen Rahmen verschieben, der mit `at` geschrieben ist     | Durch Ziehen                             | Sein `at` ändert sich                                           |
| Eine Notiz, einen Text oder eine Legende anheften          | Zieh sie auf ein Element                 | Ihre Zeile bekommt die Seite: `legend right of e2e`             |
| Einen Rahmen verschieben, der mit `around` geschrieben ist | Verschiebe die Elemente, und er geht mit | Bleibt, wie er ist                                              |
| Die Größe einer Anmerkung ändern                           | Zieh an einer ihrer Ecken                | Ihre Zeile bekommt eine Größe: `legend at 500, 72 size 240, 90` |
| Eine entfernen                                             | Wähle sie aus und drücke Entf            | Verliert ihre Zeile und die Pfeile, die an ihr enden            |

Eine Notiz, die du auf freien Platz ziehst, ist nicht mehr an ihr Element geheftet: Aus `right of lint` wird `at` mit der Stelle, und die gestrichelte Linie verschwindet. Was du ziehst, richtet sich am [Raster](grid.md) und an den [Hilfslinien](alignment-guides.md) aus, wie ein Kasten.

### Eine an ein Element heften

Zieh eine Notiz, einen Text oder eine Legende, bis der Zeiger über einem Element ist. Das Element ist umrandet, eine seiner Seiten ist markiert, und ein Schildchen sagt, wohin die Notiz kommt: **right of Lint**. Lass los, und die Notiz steht auf dieser Seite und wandert von da an mit dem Element.

| Der Zeiger ist                                                          | Das Loslassen                                        |
| ----------------------------------------------------------------------- | ---------------------------------------------------- |
| Über einem Element                                                      | Heftet sie an die Seite, zu der der Zeiger hin liegt |
| Am Rand eines Elements, in dem andere gezeichnet sind                   | Heftet sie an diese Seite des äußeren Elements       |
| Über einem Port                                                         | Heftet sie an den Port, außerhalb seines Elements    |
| Weiter innen in einem solchen Element oder über freiem Platz            | Legt sie dort ab                                     |
| Irgendwo, mit gedrückter Taste **⌘** (**Ctrl** unter Linux und Windows) | Legt sie dort ab, auch auf einem Element             |

Um eine Notiz auf eine andere Seite ihres Elements zu setzen, leg sie noch einmal auf ihm ab, zu dieser Seite hin. Ist dort schon etwas gezeichnet, rückt die Notiz weiter nach außen.

### Die Größe einer Anmerkung ändern

Eine ausgewählte Notiz, ein Text oder eine Legende oder ein Rahmen an einem eigenen Platz hat an jeder Ecke einen Griff. Zieh an einem, wie bei [einem Kasten](resize-and-rotate.md#die-größe-ändern): Die **Umschalttaste** erhält die Proportionen. Ist das Raster eingeblendet, landet die Ecke darauf; neben einem Element beträgt die Größe ganze Rasterschritte.

| Die Anmerkung                                    | Was das Loslassen schreibt                                                                 |
| ------------------------------------------------ | ------------------------------------------------------------------------------------------ |
| Liegt an einem eigenen Platz                     | `note "Retries twice" at 40, 60 size 200, 80`. Die gegenüberliegende Ecke bleibt           |
| Liegt an einer Seite eines Elements              | `note "Retries twice" right of lint size 200, 80`. Sie wird wieder auf diese Seite gesetzt |
| Liegt, wo sie hinpasst                           | `text "Checks" size 300, 40`. Sie wird wieder dorthin gesetzt                              |
| Ist ein Rahmen, der mit `around` geschrieben ist | Nichts: Er hat keine Griffe, denn er ist so groß, wie seine Elemente es brauchen           |

Der Text einer Notiz bricht an ihrer Breite um. Um eine Notiz, einen Text oder eine Legende wieder so groß wie ihren Inhalt zu machen, doppelklicke auf eine Ecke oder wähle **Size to fit** im Menü **Diagram** (⌥⌘= auf dem Mac, Ctrl+Alt+= sonst). Das nimmt die Größe aus ihrer Zeile.

## Einen Pfeil zeichnen

Eine ausgewählte Notiz, ein Text, ein Rahmen oder eine Legende hat rechts einen runden Griff. Zieh ihn auf ein Element oder auf eine andere Anmerkung, um einen Pfeil dorthin zu zeichnen. Die App gibt der Anmerkung einen Namen, wenn sie keinen hat, und schreibt den Pfeil in die Ansicht:

```
note note1 "Retries twice" right of lint
note1 -> e2e
```

Ziehst du den Griff eines Elements auf eine Anmerkung, zeigt der Pfeil in die andere Richtung (`e2e -> note1`).

| Ziel                           | So geht es                                                                        |
| ------------------------------ | --------------------------------------------------------------------------------- |
| Einen Pfeil auswählen          | Klicke nahe an seine Linie                                                        |
| Eines seiner Enden verschieben | Zieh den Griff an diesem Ende auf ein anderes Element oder eine andere Anmerkung  |
| Sein Aussehen ändern           | Stelle sein [Appearance](#das-aussehen-einer-anmerkung) im Bereich Properties ein |
| Ihn entfernen                  | Drücke Entf                                                                       |

## Eine Bemerkung in jeder Ansicht

Eine Bemerkung, die zum Modell gehört und in jeder Ansicht erscheint, die sie einschließt, ist ein Element und keine Notiz: ein Kommentar einer Notation, etwa `uml:comment` oder `bpmn:annotation`.
