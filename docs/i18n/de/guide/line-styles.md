# Linienenden und Linienstile

Der Pfeil einer Beziehung (`->`, `->>`, `<->`) gibt ihr das übliche Aussehen: eine durchgezogene oder gestrichelte Linie mit gefüllter Pfeilspitze. In einer Notation wie UML oder einem Entity-Relationship-Modell haben die Enden und die Linie selbst eine Bedeutung, und ein Stil wählt sie aus.

```diadraw example
style places { startArrow ERmandOne endArrow ERzeroToMany }
style notifies { dashed true dashPattern "1 3" endArrow open }

model {
  customer = process "Customer"
  order = process "Order"
  places = customer -> order "places"
  notifies = order -> customer "notifies"
}
```

Eine Beziehungsart bringt ihre Notation mit, wie in `book -[uml:inherits]-> item` (siehe [Beziehungsarten](../dsl/relationship-kinds.md)). Diese Seite ist für jede andere Linie.

## In der App auswählen

Wähle eine Linie aus. Der Bereich Properties zeigt ihr Aussehen unter **Connection style**, und jedes Feld dort schreibt einen oder zwei Schlüssel des Linienstils.

| Feld                             | Was es auswählt                                                                                              | Schlüssel, den es schreibt |
| -------------------------------- | ------------------------------------------------------------------------------------------------------------ | -------------------------- |
| **Line**                         | Die Farbe                                                                                                    | `stroke`                   |
| **Line width**                   | Wie dick die Linie ist                                                                                       | `strokeWidth`              |
| **Line pattern**                 | Durchgezogen, gestrichelt, gepunktet, kurze oder lange Striche, Strich und Punkt oder Strich und zwei Punkte | `dashed`, `dashPattern`    |
| **Double line**                  | Zwei dünne Linien statt einer                                                                                | `double`                   |
| **Routing**                      | Wie die Linie zwischen ihren Enden verläuft (siehe [Linienführung](#linienführung))                          | `edgeStyle`                |
| **Corners**                      | Spitz, abgerundet oder als weicher Bogen durch die Knickpunkte                                               | `rounded`, `curved`        |
| **Source**, **Target**           | Das Ende auf jeder Seite, aus vier Gruppen: Arrows, Shapes, Lines und Crow's foot                            | `startArrow`, `endArrow`   |
| **Filled start**, **Filled end** | Ohne Häkchen sind Dreieck, Raute, Kreis oder Quadrat leer. Erscheint, sobald dieses Ende gewählt ist         | `startFill`, `endFill`     |

Ein Feld schreibt seinen Schlüssel in den Stilblock, der die Linie nennt (`style places { … }`), und lässt den Rest deines Textes, wie er war. Stellst du es auf den Standard zurück, verschwindet der Schlüssel wieder.

Dafür braucht eine Linie einen Namen. Eine ohne Namen bekommt ihn, wenn du sie zum ersten Mal gestaltest, aus ihrer Beschriftung oder sonst aus ihren Enden (`customer_order`), und ihr `route` folgt dem neuen Namen. Um den Namen selbst zu wählen, tippe ihn vorher in das Feld **Name** unter **Advanced**.

## Im Text schreiben

Dieselben Schlüssel stehen in einem Stilblock, der die Linie nennt, wie im Beispiel oben. Um jede Linie einer Art oder mit einem Tag zu gestalten, nenne stattdessen die Art oder den Tag (siehe [Stile und Designs](styles-and-themes.md)):

```
style relationship async { dashed true dashPattern "1 3" endArrow open }
style relationship tag "legacy" { stroke "#999999" }
```

Eine aus draw.io importierte Linie nimmt ihr Aussehen aus dem Block ihres Tags, etwa `style relationship tag "black line" { … }`.

### Enden

`startArrow` und `endArrow` nehmen diese Werte an. Es sind die Namen von draw.io, ein von dort importiertes Diagramm behält also seine Enden.

| Wert                                    | Gezeichnet als                     | Üblicher Zweck                                               |
| --------------------------------------- | ---------------------------------- | ------------------------------------------------------------ |
| `classic`                               | Pfeil                              | Ein Aufruf oder eine Abhängigkeit (das voreingestellte Ende) |
| `block`                                 | Dreieck                            | UML-Vererbung (leer, `endFill false`)                        |
| `open`                                  | Offener Pfeil                      | UML-Abhängigkeit, eine Nachricht                             |
| `async`, `openAsync`                    | Halber Pfeil, offener halber Pfeil | Eine asynchrone Nachricht                                    |
| `doubleBlock`                           | Doppeltes Dreieck                  | Ein schneller oder vorrangiger Ablauf                        |
| `diamond`                               | Raute                              | UML-Komposition (gefüllt), Aggregation (leer)                |
| `oval`                                  | Kreis                              | Ein Verbindungspunkt                                         |
| `box`                                   | Quadrat                            | Ein Port oder ein Qualifizierer                              |
| `circlePlus`                            | Kreis mit einem Plus               | Enthaltensein in UML                                         |
| `halfCircle`                            | Buchse                             | Eine benötigte Schnittstelle                                 |
| `baseDash`, `dash`, `cross`             | Querstrich, Schrägstrich, Kreuz    | Ein Halt, eine Unterbrechung, ein verbotener Ablauf          |
| `ERone`, `ERmandOne`, `ERzeroToOne`     | Krähenfuß: eins                    | Eins, genau eins, null oder eins                             |
| `ERmany`, `ERoneToMany`, `ERzeroToMany` | Krähenfuß: viele                   | Viele, eins oder viele, null oder viele                      |
| `none`                                  | Nichts                             | Eine ungerichtete Linie                                      |

Ohne `endArrow` endet eine Linie mit einem Pfeil. Ohne `startArrow` hat sie am Anfang nichts, außer sie ist mit `<->` geschrieben. `startFill false` und `endFill false` machen eine Form leer.

### Die Linie

| Schlüssel           | Wirkung                                                                                  |
| ------------------- | ---------------------------------------------------------------------------------------- |
| `dashed true`       | Strichelt die Linie, wie es `->>` tut                                                    |
| `dashPattern "1 3"` | Die Striche: `1 3` ist gepunktet, `3 3` kurz, `12 6` lang und `8 3 1 3` Strich und Punkt |
| `double true`       | Zwei Linien mit der Hintergrundfarbe der Seite dazwischen                                |
| `strokeWidth 2`     | Die Breite, als Standard 1.25                                                            |
| `stroke "#999999"`  | Die Farbe                                                                                |
| `rounded true`      | Abgerundete Ecken                                                                        |
| `curved true`       | Weiche Bögen durch die Knickpunkte                                                       |

Drei davon hängen von etwas anderem ab:

- Ein `dashPattern` zeigt sich nur an einer gestrichelten Linie. **Line pattern** in der App setzt beide Schlüssel.
- `rounded` und `curved` zeigen sich nur dort, wo eine Linie knickt: an rechten Winkeln, um Kästen herum, entlang eines `route` oder an den kurzen Stücken einer Straight+-Linie.
- Die Lücke in einer doppelten Linie zeigt die Farbe der Seite, auch wo die Linie eine gefüllte Gruppe oder einen Container kreuzt.

### Linienführung

`edgeStyle` legt fest, wie die Linie verläuft. Ohne ihn führt das Layout die Linie.

| `edgeStyle`           | In der App                      | Wie die Linie verläuft                                                                |
| --------------------- | ------------------------------- | ------------------------------------------------------------------------------------- |
| nicht gesetzt         | Standard                        | So, wie das Layout sie führt                                                          |
| `none`                | Straight                        | In einer geraden Linie, durch ihre Knickpunkte                                        |
| `perpendicular`       | Straight+ (rechtwinklige Enden) | Gerade, zwischen zwei kurzen Stücken, die senkrecht auf den Seiten ihrer Enden stehen |
| `orthogonalEdgeStyle` | Right angles                    | Rechtwinklig                                                                          |

```diadraw example
style direct { edgeStyle none }
style square { edgeStyle perpendicular }
style angled { edgeStyle orthogonalEdgeStyle }

model {
  order = process "Order"
  stock = process "Stock"
  invoice = process "Invoice"
  parcel = process "Parcel"
  direct = order -> stock "Straight"
  square = order -> invoice "Straight+"
  angled = order -> parcel "Right angles"
}

view routing {
  include *
  layout fixed
  pin order at 0, 120
  pin stock at 320, 0
  pin invoice at 320, 190
  pin parcel at 320, 340
}
```

Eine Straight+-Linie läuft an jedem Ende 16 Pixel gerade heraus und verbindet die beiden Stücke dann mit einem geraden Abschnitt, durch etwaige Knickpunkte. Wo ein Stück ansetzt, hängt vom Ende ab:

| Das Ende sitzt an                           | Wo sein Stück ansetzt                                                                    |
| ------------------------------------------- | ---------------------------------------------------------------------------------------- |
| Einem Kasten                                | In der Mitte der Seite, die eine Linie von der Mitte des Kastens zum anderen Ende kreuzt |
| Einer festen Stelle (`route … from … to …`) | Senkrecht zur nächstgelegenen Seite                                                      |
| Einem Port                                  | Senkrecht zur Seite des Ports                                                            |

Manche Linien werden anders gezeichnet:

- In einer automatisch angeordneten Ansicht wird eine Straight- oder Straight+-Linie von dort gezeichnet, wo ihre Enden platziert wurden, und führt nicht um andere Kästen herum.
- Eine Linie zu sich selbst oder zu einer Tabellenzeile behält ihren eigenen Verlauf.
- Würde das kurze Stück an einem Port durch den Besitzer des Ports schneiden, führt die Linie zwischen ihren Stücken um den Besitzer herum, sofern du ihr keine Knickpunkte gegeben hast.
- Das andere Ende dieser Linie, an einem Kasten, nimmt die Seite, die der kürzeste Weg außen herum erreicht, außer ein `route` setzt dieses Ende fest oder der Kasten ist gedreht.

## Nach draw.io und zurück

| Was                                       | Export nach draw.io                                                                                   | Import aus draw.io                                                                          |
| ----------------------------------------- | ----------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------- |
| Enden, `dashPattern`, `curved`, `rounded` | Gehen mit der Linie mit                                                                               | Kommen herüber                                                                              |
| `double`                                  | Wird weggelassen: Die doppelte Linie von draw.io ist eine andere Sorte Linie, ohne Pfeilspitzen       | Die doppelte Linie von draw.io (`shape=link`) kommt als `double` herüber, ohne Pfeilspitzen |
| Straight+                                 | Die Enden der kurzen Stücke werden als Wegpunkte geschrieben, draw.io zeichnet die Linie also genauso | Die Wegpunkte werden wieder entfernt                                                        |

Eine aus draw.io importierte doppelte Linie geht so zurück, wie sie kam, sofern sie nicht ohne ihre draw.io-Eigenschaften importiert wurde. An einer ER-Linie bedeutet die doppelte Linie von draw.io totale Teilnahme, die die ER-Notation zeichnet.
