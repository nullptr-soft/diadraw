# Stile und Designs

`theme` wählt die Farben, mit denen ein Dokument gezeichnet wird. Ein `style`-Block gibt allen Elementen einer Art, allen Elementen oder Linien mit einem Tag, allen Beziehungen oder einem einzelnen Element oder einer einzelnen Linie ein Aussehen:

```
theme dark

style container {
  fill "#438dd5"
  stroke "#3c7fc0"
}
style tag "external" { fill "#999999" dashed true }
style relationship async { endArrow open }   // every asynchronous flow
style component { shape hexagon }   // every component, as a hexagon
style shop.db { fill "#fee2e2" }    // one element, by its id

model { … }

view checkout of shop {
  include *
  theme default        // this view only
}
```

Fünf Kapitel führen dieses hier weiter:

| Kapitel                                     | Inhalt                                                   |
| ------------------------------------------- | -------------------------------------------------------- |
| [Welcher Stil gewinnt](which-style-wins.md) | Die Reihenfolge, in der Designs, Arten und Blöcke wirken |
| [Vordefinierte Stile](predefined-styles.md) | Die Farb-Tags, die jedes Design hat, etwa `tag "blue"`   |
| [Eigene Designs](your-own-themes.md)        | `theme name { … }`, seine Schlüssel und seine Regeln     |
| [Eigene Arten](your-own-kinds.md)           | `kind name = base { … }` für Elemente                    |
| [Beziehungsarten](relationship-kinds.md)    | `->>`, `-[kind]->` und `kind name = relationship { … }`  |

## Designs

`theme` nennt ein eingebautes Design, [ein eigenes](your-own-themes.md) oder das einer Bibliothek:

| Designs                                                                        | Was sie sind                                                                                        |
| ------------------------------------------------------------------------------ | --------------------------------------------------------------------------------------------------- |
| `default`, `dark`, `mono`                                                      | Das Standarddesign, ein dunkler Hintergrund und Schwarz auf Weiß mit grauen Füllungen für den Druck |
| `ocean`, `forest`, `sunset`, `lavender`, `sand`, `graphite`, `pastel`, `vivid` | Hell                                                                                                |
| `contrast`                                                                     | Hell: Schwarz auf Weiß mit größerem Text, für Barrierefreiheit und Projektoren                      |
| `blueprint`, `midnight`, `aurora`, `ember`, `terminal`                         | Dunkel                                                                                              |
| `drawio`                                                                       | Die Standardwerte von draw.io, die ein draw.io-Import wählt                                         |

Unter `drawio` sind die Blöcke eines Elements oder einer Linie ihr eigener draw.io-Stil (siehe [Aus draw.io importierte Diagramme](drawio-diagrams.md#das-design-drawio)). Die Seite [Stile und Designs auf der Zeichenfläche](../guide/styles-and-themes.md#eingebaute-designs) im Handbuch beschreibt jedes Design.

| Geschrieben                                | Was geschieht                                                                 |
| ------------------------------------------ | ----------------------------------------------------------------------------- |
| `theme dark` auf der obersten Ebene        | Das Dokument wird mit diesem Design gezeichnet                                |
| `theme default` in einer Ansicht           | Diese Ansicht wird mit diesem Design gezeichnet: Es ersetzt das des Dokuments |
| Keine `theme`-Anweisung                    | Jede Ansicht verwendet `default`                                              |
| Ein unbekannter Name                       | Eine Warnung, und die Zeichnung verwendet `default`                           |
| Ein zweites `theme` auf der obersten Ebene | Eine Warnung, und das letzte gewinnt                                          |

## Selektoren

Ein Block beginnt mit einem Selektor, der sagt, was er gestaltet:

| Selektor                                                       | Was er auswählt                                               |
| -------------------------------------------------------------- | ------------------------------------------------------------- |
| `*`                                                            | Jedes Element                                                 |
| `container`                                                    | Jedes Element der Art                                         |
| `shop.db`                                                      | Das Element mit dieser ID                                     |
| `calls`                                                        | Die Linie mit diesem Namen, `calls = a -> b`                  |
| `tag "legacy"`                                                 | Jedes Element mit dem Tag                                     |
| `container tag "legacy"`, `shop.db tag "legacy"`               | Die Elemente der Art oder das Element, wenn sie den Tag haben |
| `relationship`                                                 | Jede Linie                                                    |
| `relationship async`, `relationship uml:inherits`              | Jede Linie dieser [Beziehungsart](relationship-kinds.md)      |
| `relationship tag "legacy"`, `relationship async tag "legacy"` | Jede Linie oder jede Linie der Art, die den Tag hat           |

`include` und `exclude` einer Ansicht nehmen dieselben Element-Selektoren an (siehe [Ansichten](views-and-scenarios.md#ansichten-und-selektoren)).

### Was ein Name auswählt

Ein Wort bedeutet nur eine Sache, denn der Name einer Art ist keine ID (siehe [Semantik](semantics.md)):

- Der Name einer Art wählt diese Art und jede darauf aufbauende. `style container` erreicht `kind store = container`, `style bpmn:task` die Benutzeraufgaben und `style bpmn:event` jedes Ereignis.
- Jeder andere Name wählt das eine Element oder die eine Linie, die ihn trägt.

In einem Selektor sind `relationship` und `tag` Schlüsselwörter; keine Art, kein Element, keine Linie, kein Szenario und kein Bibliotheksalias darf also so heißen. `include`, `exclude`, `align` und `pin … first` oder `last` lesen `tag` genauso.

### Blöcke, die für nichts gelten

| Selektor                                                                                                     | Was geschieht                                                                       |
| ------------------------------------------------------------------------------------------------------------ | ----------------------------------------------------------------------------------- |
| Eine Art, die nicht eingebaut ist, nicht aus einer verwendeten Bibliothek stammt und an keinem Element steht | Eine Warnung, denn der Block gilt für nichts                                        |
| Ein Tag, den kein Element hat                                                                                | Dieselbe Warnung. Wenn Linien den Tag haben, zeigt sie `style relationship tag "…"` |

### Wenn ein Element umbenannt oder gelöscht wird

Wenn du ein Element umbenennst, wird auch der Selektor umbenannt, der es nennt; wenn du es löschst, wird der Block gelöscht. Für den Namen einer Linie gilt dasselbe.

Eine Umbenennung, die sich nicht rückgängig machen ließe, wird abgelehnt. Das ist eine Umbenennung in den Namen eines Blocks, den kein Element als Art verwendet, oder in den einer verwendeten Art, während ein Block das Element nennt.

## Was ein Block enthält

Jede Zeile eines Blocks ist `key value`. Die Schlüssel führen [Stilschlüssel für Elemente](element-style-keys.md) und [Stilschlüssel für Linien](line-style-keys.md) auf, und unbekannte Schlüssel bleiben erhalten. Ein Block ändert nur, was er setzt: Das Element behält die übrigen Farben des Designs und seine fette Beschriftung.

Ein Wert ist eine Zeichenkette, eine Zahl, ein Wort, ein Name mit Punkten oder, bei einem Schlüssel mit mehreren Zahlen, durch Kommas verbundene Zahlen (`labelOffset 0, 10`). `true` und `false` werden als `1` und `0` gespeichert, wie draw.io sie schreibt. `1` oder `0` bei einem Schlüssel, der ein- oder ausgeschaltet wird, führt zu einer Warnung, die das Wort zeigt.

### `shape`

`shape` im Block eines Elements gibt den Umriss an: eine Grundform oder `alias:shape` (`style container { shape cylinder }`, `style review { shape c4:database }`).

- Der Block, der das Element nennt, gewinnt gegen die anderen, und alle gewinnen gegen die Form der Art.
- In einem `relationship`-Block wird es ignoriert, mit einer Warnung.

### Der Rahmen eines Containers

Blöcke für eine Art, die Kinder hat, gestalten deren Grenze neu: `fill`, `stroke`, `strokeWidth`, `dashed`, `rounded` und `fontColor`. Die Ecken eines Rahmens sind abgerundet, außer wenn `rounded` auf `false` steht oder wenn die Art in der Ecke ein Symbol zeichnet und `rounded` nicht gesetzt ist.

## Farben

Diese Schlüssel nehmen eine Farbe an:

| Wo                                                       | Schlüssel                                                                       |
| -------------------------------------------------------- | ------------------------------------------------------------------------------- |
| Ein Stilblock                                            | `fill`, `stroke`, `fontColor`, `bodyFill`, `iconBackground`                     |
| [Ein Design](your-own-themes.md#schlüssel-eines-designs) | `background`, `boundary`, `boundaryText`, `surface`, `dividerFill`, `labelText` |

| Geschrieben                                                        | Was es ist                                                                                   |
| ------------------------------------------------------------------ | -------------------------------------------------------------------------------------------- |
| `"#dae8fc"`, `"#abc"`                                              | Hexadezimal                                                                                  |
| `"#dae8fc80"`, `"#abcd"`                                           | Hexadezimal mit Alphawert                                                                    |
| `aliceblue`, `forestgreen`                                         | Eine der 148 benannten Webfarben, in Kleinbuchstaben                                         |
| `none`                                                             | Keine Farbe: Es wird nichts gezeichnet                                                       |
| `rgb(…)`, `transparent`, `currentColor`, `inherit`                 | Wird weitergegeben, wie es geschrieben ist                                                   |
| `default`, `swimlane`, `fillColor`, `strokeColor`, `light-dark(…)` | Wird weitergegeben, wie es geschrieben ist: die Wörter, die draw.io in einen Import schreibt |

SVG, PNG und PDF zeichnen jeden Namen, und die Farbschaltflächen zeigen ihn. Die Vervollständigung bietet die Namen mit ihrem Hexadezimalwert an.

Jedes davon führt zu einer Warnung:

| Geschrieben                                                  | Was geschieht                                                                                                    |
| ------------------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------- |
| Ein Name in anderer Groß- und Kleinschreibung, `ForestGreen` | Er wird trotzdem gezeichnet. Die Warnung zeigt ihn in Kleinbuchstaben, wie `print` und die Importe ihn schreiben |
| Ein Wort, das keine Farbe nennt, `forrestgreen`              | Die Warnung enthält den Namen, der wahrscheinlich gemeint war: did you mean forestgreen?                         |
| Ein Hexadezimalwert ohne `#`, `"438dd5"`                     | Eine Warnung                                                                                                     |
| Ein Name nach `#`, `"#Orange"`, wie PlantUML ihn schreibt    | Eine Warnung                                                                                                     |
| Eine Farbe, die eine Adresse nennt, etwa `url(…)`            | Sie wird nicht gezeichnet                                                                                        |

Ein Farbname ist kein Farb-Tag: `fill red` ist `#ff0000`, `tag "red"` dagegen nimmt das rote Aussehen des Designs (siehe [Vordefinierte Stile](predefined-styles.md)).

## Wohin die Anweisungen gehören

`style` und `theme` sind Anweisungen der obersten Ebene, `theme` darf auch in einer Ansicht stehen. In `model { … }` bleiben sie gewöhnliche Namen.

`print` schreibt zuerst die Deklarationen der Designs, dann das gewählte Design, dann [die Deklarationen der Arten](your-own-kinds.md), dann die Stilblöcke der Reihe nach, mit einem `key value` pro Zeile.
