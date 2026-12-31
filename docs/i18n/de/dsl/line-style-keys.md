# Stilschlüssel für Linien

Das Aussehen einer Linie ist ein Stilblock, der sie nennt; eine Linie braucht also einen Namen, bevor sie ein eigenes Aussehen hat:

```
style check {
  endArrow open
  dashed true
  dashPattern "1 3"
  edgeStyle orthogonalEdgeStyle
  labelAt end
}

model {
  a = process "Billing"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  include *
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 300, 160 size 100, 80
}
```

| Schlüssel                | Was er einstellt                                                                                       |
| ------------------------ | ------------------------------------------------------------------------------------------------------ |
| `stroke`, `strokeWidth`  | Farbe und Breite der Linie                                                                             |
| `dashed`, `dashPattern`  | Mit `dashed true` die Striche: `"1 3"` gepunktet, `"8 3 1 3"` Strich und Punkt, …                      |
| `double`                 | Zwei Linien                                                                                            |
| `curved`                 | Eine gekrümmte Linie                                                                                   |
| `rounded`                | Runde Ecken. `curved` gewinnt, wenn beide eingeschaltet sind                                           |
| `edgeStyle`              | [Wie die Linie verläuft](#wie-die-linie-verläuft)                                                      |
| `startArrow`, `endArrow` | [Die Enden](#die-enden)                                                                                |
| `startFill`, `endFill`   | `false` macht die Form am Ende leer                                                                    |
| `labelAt`, `labelOffset` | [Der Platz der Beschriftung](#der-platz-der-beschriftung)                                              |
| `align`, `verticalAlign` | Auf welcher Seite ihrer Stelle die Beschriftung steht: siehe [Neben ihrer Stelle](#neben-ihrer-stelle) |

Wie ein Wert geschrieben wird und was mit einem unbekannten Schlüssel geschieht, steht unter [Stilschlüssel für Elemente](element-style-keys.md#wie-ein-wert-geschrieben-wird). Auch `fontFamily` ist dort beschrieben.

## Wie die Linie verläuft

| `edgeStyle`           | Die Linie                                                                                     |
| --------------------- | --------------------------------------------------------------------------------------------- |
| `none`                | Ist gerade                                                                                    |
| `perpendicular`       | Ist gerade zwischen 16 Pixel langen Stücken, die senkrecht auf der Seite an jedem Ende stehen |
| `orthogonalEdgeStyle` | Verläuft rechtwinklig                                                                         |

Importierte Linien behalten die übrigen Stile von draw.io:

| Stil von draw.io                                                                                                                                           | Wie er hier gezeichnet wird        |
| ---------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------- |
| `elbowEdgeStyle`, `isometricEdgeStyle`, `entityRelationEdgeStyle`, `segmentEdgeStyle`, `sideToSideEdgeStyle`, `topToBottomEdgeStyle`, `manhattanEdgeStyle` | Rechtwinklig                       |
| `sequenceEdgeStyle`, `loopEdgeStyle`                                                                                                                       | So, wie das Layout die Linie führt |

Jeder andere Wert führt zu einer Warnung. Eine Linie zu sich selbst oder zu einer Tabellenzeile behält ihre eigene Route.

Wo das kurze Stück einer `perpendicular`-Linie an einem Port durch den Eigentümer des Ports schneiden würde, führt der Teil zwischen ihren Stücken um diesen herum. Er geht zu der Seite des Kastens am anderen Ende, die der kürzeste Umweg erreicht, außer wenn ein `route` dieses Ende festlegt oder der Kasten gedreht ist.

## Die Enden

Die Enden nehmen die Namen aus draw.io an:

| Enden                    | Namen                                                                                                                                                      |
| ------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Pfeilspitzen und Zeichen | `classic`, `block`, `open`, `async`, `openAsync`, `doubleBlock`, `diamond`, `oval`, `box`, `circlePlus`, `halfCircle`, `baseDash`, `dash`, `cross`, `none` |
| Krähenfuß-Enden          | `ERone`, `ERmandOne`, `ERzeroToOne`, `ERmany`, `ERoneToMany`, `ERzeroToMany`                                                                               |

`startFill false` oder `endFill false` macht eine Form leer.

## Der Platz der Beschriftung

### Mit einem Wort

`labelAt` ist `start`, `middle` oder `end`: wohin entlang der Linie jedes Layout außer einer Sequenz die Beschriftung setzt. `start` und `end` liegen hinter der Pfeilspitze und den Texten des Endes. Ohne `labelAt` sucht das Layout der Beschriftung einen freien Platz.

Es wird aus den Stilblöcken der Linie gelesen. Im Aussehen einer Art oder in einem Design führt es zu einer Warnung.

### Mit Zahlen, in einer festen Ansicht

Eine Ansicht mit `layout fixed` setzt die Beschriftung einer Linie wie draw.io:

| Schlüssel             | Was er einstellt                                                                                                                                              |
| --------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `labelAt ALONG, AWAY` | `-1` ist der Anfang, `0` die Hälfte des Wegs entlang der Linie und `1` ihr Ende. `AWAY` ist der Abstand zur Linie in Pixeln. Auch `ALONG` allein funktioniert |
| `labelOffset DX, DY`  | Eine Verschiebung von diesem Punkt oder von der Stelle, die ein Wort angibt                                                                                   |
| `align`               | `left` setzt die Beschriftung rechts von diesem Punkt                                                                                                         |
| `verticalAlign`       | `bottom` setzt die Beschriftung darüber                                                                                                                       |

Die Zahlen von `labelAt` gehören wie `labelOffset`, `anchor` und `anchorOffset` zu einem einzelnen Element oder einer einzelnen Linie. Deshalb werden sie unter jedem Design nur aus einem Block gelesen, der es oder sie nennt. In jedem anderen Block führen sie zu einer Warnung und bewirken nichts, und `labelAt` nimmt dort nur seine Wörter an.

### Neben ihrer Stelle

Jeder Block einer Linie darf ihr `align` und `verticalAlign` setzen. Das Aussehen einer Linienart und ein Design dürfen es nicht und führen zu einer Warnung.

Sie setzen eine Beschriftung neben ihre Stelle; an einer Linie, die keine hat, bewirken sie also nichts. Unter dem Design `drawio` ist diese Stelle bei einer Linie mit eigenem Aussehen ihre Mitte, wie in draw.io.
