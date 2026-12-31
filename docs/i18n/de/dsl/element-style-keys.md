# Stilschlüssel für Elemente

Die Schlüssel eines Blocks legen das Aussehen fest, mit einem `key value` pro Zeile:

```
style api {
  fill "#dae8fc"
  stroke "#6c8ebf"
  strokeWidth 2
  dashed true
  dashPattern "4 2"
  italic true
}

model {
  api = process "API"
}
```

| Teil des Aussehens                               | Schlüssel                                                                                                                                      |
| ------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------- |
| Die Füllung und der Umriss                       | `fill`, `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded`, `double`, `opacity`                                                       |
| Der Text                                         | `fontColor`, `fontSize`, `fontStyle`, `bold`, `italic`, `lineFontStyles`, `fontRuns`, `fontFamily`                                             |
| Der Platz der Beschriftung                       | `align`, `verticalAlign`, `labelPosition`, `verticalLabelPosition`, `spacingTop`, `spacingLeft`, `spacingRight`, `spacingBottom`, `boundedLbl` |
| Die Formen von draw.io                           | `size`, `direction`, `tabWidth`, `tabHeight`, `tabPosition`, `jettyWidth`, `jettyHeight`                                                       |
| Ports, Rahmen, Lebenslinien, Bahnen und Gateways | `side`, `labelAt`, `bodyFill`, `participant`, `lifelineDashed`, `horizontal`, `gatewayMarker`                                                  |
| Der Text der Art                                 | `kindText`                                                                                                                                     |
| Zusätze                                          | `anchor`, `anchorOffset`                                                                                                                       |

[Stilschlüssel für Linien](line-style-keys.md) führt die Schlüssel einer Linie auf, [Grundformen](base-shapes.md) das, was `shape` annimmt.

## Wie ein Wert geschrieben wird

`labelAt`, `labelOffset`, `anchor`, `anchorOffset` und `lineFontStyles` nehmen mehrere Zahlen an wie die Pins einer Ansicht: `labelOffset 0, 10`. In Anführungszeichen (`"0,10"`) sind sie ein Fehler, der diese Schreibweise zeigt, und werden nicht gelesen.

In einem Block wird ein Schlüssel, der ein- oder ausgeschaltet wird, als `true` oder `false` geschrieben. `1` oder `0` führt dort zu einer Warnung, die das richtige Wort zeigt: Bei `dashed 1` lautet sie, `dashed true` zu schreiben.

Unbekannte Schlüssel bleiben erhalten, die Stile von draw.io kommen also unverändert durch. Eine Warnung bekommen:

- Ein Schlüssel, der von einem bekannten um ein oder zwei Buchstaben abweicht: `fontcolor`, `colour`.
- Ein Wort, wo ein Schlüssel eine Zahl annimmt: `fontStyle bold`, `dashed yes`.

## Die Füllung und der Umriss

| Schlüssel     | Was er annimmt                                               |
| ------------- | ------------------------------------------------------------ |
| `dashPattern` | Mit `dashed true` die Striche, in Anführungszeichen: `"4 2"` |
| `double`      | Ein zweiter Umriss im ersten                                 |
| `opacity`     | 0–100                                                        |

## Der Text

| Schlüssel        | Was er annimmt                                                                                                                                   |
| ---------------- | ------------------------------------------------------------------------------------------------------------------------------------------------ |
| `fontStyle`      | Fett 1, kursiv 2, unterstrichen 4, durchgestrichen 8                                                                                             |
| `bold`, `italic` | `true` oder `false`                                                                                                                              |
| `lineFontStyles` | Ein `fontStyle` pro Zeile der Beschriftung, etwa `0, 1` für eine normale erste und eine fette zweite Zeile                                       |
| `fontRuns`       | Abschnitte der Zeichen einer Beschriftung (Codepunkte), Zeilenumbrüche eingeschlossen, jeder als `count:fontStyle` und alle in Anführungszeichen |
| `fontFamily`     | Die Schriftart einer Beschriftung, an einem Element oder einer Linie: `"Courier New"` oder eine Liste wie `"Permanent Marker, cursive"`          |

`fontRuns "5:0,4:8,5:0"` ist „Text “ normal, „Text“ durchgestrichen und „ Text“ normal. Der Schlüssel wird ignoriert, wenn die Zahlen zusammen nicht die Länge der Beschriftung ergeben, etwa nach einer Änderung. Solange `fontRuns` gilt, gelten `fontStyle` und `lineFontStyles` nicht.

Ein Computer ohne die Schrift aus `fontFamily` nimmt die Schrift des Designs, bei importierten Elementen und Linien Helvetica und Arial.

## Der Platz der Beschriftung

Die Abstandsschlüssel halten Platz um eine Beschriftung in der Form frei oder neben deren Ecke.

- Mit einer `labelPosition` von `left` oder `right` und zugleich einer `verticalLabelPosition` von `top` oder `bottom` liegt die Beschriftung neben dieser Ecke, ausgerichtet in einem Feld von der Größe der Form.
- Ein negativer Abstand, bis -10000, schiebt dieses Feld zurück zur Form. Sonst zählen negative Abstände nirgends.
- Eine Beschriftung auf nur einer Seite nimmt keinen Abstand an.

`boundedLbl true` hält die Beschriftung von der Tiefe eines Würfels, dem Knick einer Notiz und dem Reiter eines Ordners frei.

Eine `labelPosition` von `left` oder `right` allein setzt die Beschriftung neben die Form, egal was die Schichten darunter über oben und unten sagen. Der Name eines UML-Zeitereignisses steht darunter, mit `labelPosition right` daneben.

Dafür zählen die Stilblöcke des Dokuments zusammen, dann jede Art von der eigenen des Elements bis zu ihrer Grundlage, dann die Blöcke des Designs.

## Schlüssel für die Formen von draw.io

| Schlüssel                                 | Was er einstellt                                                                                              |
| ----------------------------------------- | ------------------------------------------------------------------------------------------------------------- |
| `size`                                    | Die Tiefe eines Würfels, die geknickte Ecke einer Notiz, wie weit die Ecken eines Achtecks abgeschnitten sind |
| `direction` eines Würfels                 | Wo die Tiefe liegt: `east` oben links, `south` oben rechts, `west` unten rechts, `north` unten links          |
| `tabWidth`, `tabHeight` und `tabPosition` | Den eckigen Reiter eines Ordners. `tabPosition` ist `left` oder `right`                                       |
| `jettyWidth` und `jettyHeight`            | Die zwei Laschen eines Moduls                                                                                 |

Ein Ordner mit eckigem Reiter, der Elemente enthält, schreibt seinen Namen in den Reiter.

## Ports

| Schlüssel | Was er einstellt                                                                                                         |
| --------- | ------------------------------------------------------------------------------------------------------------------------ |
| `side`    | Die Seite seines Eigentümers, an der der Port sitzt: `north`, `south`, `east` oder `west`                                |
| `labelAt` | Ob der Name des Ports innerhalb oder außerhalb seines Eigentümers gezeichnet wird: `inside` oder `outside`, der Standard |

Siehe [Ports](ports-and-groups.md#wo-ein-port-sitzt).

## Rahmen

| Schlüssel               | Was er bei einem `frame` einstellt                                                                    |
| ----------------------- | ----------------------------------------------------------------------------------------------------- |
| `tabWidth`, `tabHeight` | Den Reiter mit dem Namen, mindestens 10 × 15. Ohne diese Schlüssel passt sich der Reiter dem Namen an |
| `fill`                  | Die Farbe des Reiters                                                                                 |
| `bodyFill`              | Die Farbe des übrigen Rahmens, der sonst ungefüllt ist                                                |

Ein gefülltes Inneres wird unter den Lebenslinien, Containern, Kästen, Gruppen und kleineren Rahmen gezeichnet, die es umschließt, und über denen, die den Rahmen umschließen. Ein Rahmen, der mit dem Design `drawio` gezeichnet wird, behält seinen Platz, wie in draw.io.

Ein mit `tabWidth` oder `tabHeight` eingestellter Reiter ist nie größer als der Rahmen. Eine Zeile `size f W, H` in der Ansicht schafft Platz für einen breiteren, ob der Rahmen Kinder hat oder nicht:

- Ein Rahmen mit Kindern ist so breit, wie sie ihn machen, oder wie seine `size`-Zeile sagt, wenn das breiter ist.
- Über ihnen bekommt er den üblichen Platz, egal wie hoch sein Reiter ist.

## Lebenslinien

Eine `lifeline` zeichnet ihre Beschriftung in einem Kopf, der `size` hoch ist (standardmäßig 40), und eine gestrichelte Linie durch die Mitte nach unten.

| Schlüssel              | Wirkung                             |
| ---------------------- | ----------------------------------- |
| `participant umlActor` | Macht den Kopf zu einer Strichfigur |
| `lifelineDashed false` | Macht die Linie durchgezogen        |

## Bahnen (Swimlanes)

| Schlüssel          | Was er bei einer `swimlane` einstellt                                                                   |
| ------------------ | ------------------------------------------------------------------------------------------------------- |
| `size`             | Wie hoch ihre Kopfzeile ist, ohne Angabe 26                                                             |
| `fill`             | Die Farbe der Kopfzeile                                                                                 |
| `bodyFill`         | Die Farbe des Inneren. Ohne sie nimmt auch das Innere `fill` an, und `bodyFill none` lässt es ungefüllt |
| `horizontal false` | Setzt die Kopfzeile an die linke Seite, `size` breit, mit dem senkrecht gedrehten Namen in ihrer Mitte  |

`size` und `bodyFill` sind startSize und swimlaneFillColor aus draw.io. Die Voreinstellung von swimlaneFillColor, ungefüllt, schreibt ein Import als `bodyFill none`. Das Innere eines Rahmens ist dagegen ohne `bodyFill` ungefüllt.

Mit einer `size` steht der Name in der Kopfzeile dort, wohin ihn `verticalAlign` und die Abstandsschlüssel setzen. Ein automatisches Layout lässt über den Kindern eines Containers den üblichen Platz; eine höhere Kopfzeile ist also etwas für eine Ansicht mit `layout fixed`, in der die Kinder angeheftet sind.

Auch eine UML-Art, die als Container gezeichnet wird, nimmt `bodyFill` an (siehe [UML-Arten, die andere enthalten](library-drawings.md#uml-arten-die-andere-enthalten)). Ebenso ein Element mit Abschnittszeilen und Kindern (siehe [Abschnitte](compartments-and-ends.md)).

## Gateways

`gatewayMarker false` zeichnet ein Gateway `bpmn:exclusive` ohne sein X, wie `isMarkerVisible="false"` in BPMN.

## Der Text der Art

`kindText false` lässt den Text der Art neben dem Namen eines Elements weg:

| Der Text der Art                                        | Zum Beispiel                                                                                            |
| ------------------------------------------------------- | ------------------------------------------------------------------------------------------------------- |
| Der C4-Typ                                              | `[Container: Java]` wird zu `[Java]`                                                                    |
| Die Beschriftung einer Bibliotheksart, die sie zeichnet | `[Cloud SQL]` (siehe [`kindLabel`](../libraries/kind-text.md#die-beschriftung-der-art-unter-dem-namen)) |
| Der Stereotyp einer Art                                 | «dataType» eines UML-Datentyps, `[Software System]` neben dem Namen einer Grenze                        |

Die eigenen Klassifikatoren des Elements bleiben. Ein Element, dessen Name nicht geschrieben ist, trägt weiterhin die Beschriftung seiner Art, und die Größe des Kastens wird ohne diese Zeile berechnet.

| Geschrieben                                                 | Wirkung                                                                                           |
| ----------------------------------------------------------- | ------------------------------------------------------------------------------------------------- |
| `style * { kindText false }`                                | Schaltet ihn für das ganze Dokument aus                                                           |
| `kindText true` in einem genaueren Block                    | Schaltet ihn wieder ein                                                                           |
| `kindText` im Rumpf einer deklarierten Art                  | Setzt ihn für ihre Elemente, wo kein Block es tut, denn Blöcke liegen über dem Aussehen einer Art |
| Das Kästchen **Kind text** im Bereich Properties, abgewählt | Schreibt `kindText false` in den Block des Elements                                               |

Diese Einstellung gehört zum Dokument. Die Regel eines Designs führt zu einer Warnung und wird ignoriert, weil sie Text verbergen würde, für den das Layout Platz gemacht hat. Dasselbe gilt für einen Block für Linien und den Rumpf einer Beziehungsart: Das Schlüsselwort einer Linie, etwa «include», ist das, was die Linie bedeutet.

Ob ihre Art ihre Beschriftung zeichnet, sagt eine Bibliothek mit `kindLabel` im Manifest.

## Zusätze

`anchor X, Y` macht ein Element in einem Container (und in keiner `group`) zu dessen Zusatz, wie die relative Geometrie von draw.io.

In einer Ansicht mit `layout fixed` sitzt der Zusatz an diesem Bruchteil des Kastens seines Elternelements, um `anchorOffset DX, DY` Pixel verschoben: `1, 0` ist die rechte obere Ecke. Er bleibt dort, wenn das Elternelement verschoben oder in der Größe geändert wird.

- Seine Größe kommt aus `size`. Ein `pin … at` verschiebt ihn nicht.
- Wenn du ihn ziehst, ändert sich sein `anchorOffset`.
- Ein Zusatz ist ein Blatt: Er beeinflusst weder die Größe seines Elternelements, noch umschließt er eigene Kinder.
