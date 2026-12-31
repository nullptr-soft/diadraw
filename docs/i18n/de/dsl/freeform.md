# Freie Diagramme

Von Hand gezeichnete (oder aus draw.io importierte) Diagramme halten ihre Geometrie im Text fest, und das Aussehen jedes Elements und jeder Linie ist ein `style`-Block, der sie nennt:

```
style a { fill "#dae8fc" stroke "#6c8ebf" rounded true }
style b { shape rhombus }
style check { endArrow open dashed true edgeStyle orthogonalEdgeStyle }

model {
  a = process "Billing" prop "owner" "Ann"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  include *
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 240, 30 size 100, 80
  route check via 200, 70 200, 70 from 1, 0.5 to 0, 0.5
}
```

| Thema                                                                          | Siehe                                                   |
| ------------------------------------------------------------------------------ | ------------------------------------------------------- |
| Die Schlüssel für das Aussehen eines Elements                                  | [Stilschlüssel für Elemente](element-style-keys.md)     |
| Die Schlüssel für das Aussehen einer Linie, ihrer Enden und ihrer Beschriftung | [Stilschlüssel für Linien](line-style-keys.md)          |
| Was `shape` annimmt                                                            | [Grundformen](base-shapes.md)                           |
| Die Knickpunkte und Enden einer Linie und Linien auf einer Spur                | [Routen](routes.md)                                     |
| Das Design `drawio` und was ein Import schreibt                                | [Aus draw.io importierte Diagramme](drawio-diagrams.md) |

## Ein Aussehen gehört in einen Stilblock

Ein Aussehen gehört in einen Stilblock, nie in die Deklaration:

| In einer Deklaration                          | Was darauf folgt                                                                                                        |
| --------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------- |
| `shape …` an einem Element                    | Ein Fehler, der den Block zeigt, den du schreiben sollst                                                                |
| `style "…"` an einem Element oder einer Linie | Ein Fehler, der den Block zeigt, den du schreiben sollst, aus den Teilen `key=value` oder `key: value` der Zeichenkette |
| `shape …` an einer Linie                      | Eine Warnung, und die Angabe wird ignoriert                                                                             |

Der Block gibt `fillColor` aus draw.io als `fill` an und lässt die Schlüssel weg, die DiaDraw nicht zeichnet.

- Ein Block nennt ein Element mit seiner ID: `style shop.db { shape cylinder }`.
- Ein Block nennt eine Linie mit ihrem Namen; eine Linie braucht also einen (`check = a -> b`), bevor sie ein eigenes Aussehen haben kann.
- Die Zeichenfläche und der Bereich Properties schreiben diese Blöcke.
- Wenn du das Element oder die Linie umbenennst oder löschst, geht der Block mit.

## Eigenschaften

`prop "key" "value"` speichert eine beliebige Eigenschaft und kann mehrfach vorkommen. Die Zeilen eines Abschnitts und die Enden einer Linie haben eigene Angaben (siehe [Abschnitte](compartments-and-ends.md) und [Die Enden einer Beziehung](relationship-ends.md)).

## Eine feste Ansicht

`layout fixed` hält jedes `pin … at X, Y size W, H` genau ein.

- In einem Container zählt der Punkt ab dessen Ecke (siehe [Pins in einem Container](pins-inside-a-container.md)).
- Nicht angeheftete Elemente reihen sich darunter auf, jedes in seinem eigenen Container.
- Der Name eines Containers weicht einem Kind aus, das über ihm angeheftet ist, entlang der Kopfzeile oder unter die Kinder.

Ein `route` legt die Knickpunkte einer Linie fest und wo sie ihre Kästen verlässt und erreicht: siehe [Routen](routes.md).

Wenn du auf der Zeichenfläche einer festen Ansicht einen Kasten verschiebst oder seine Größe änderst, wird sein `pin … at … size` neu geschrieben. Wenn du die Knickpunkte einer Linie oder ihre Enden entlang der Ränder ihrer Kästen ziehst, wird ihr `route` neu geschrieben (siehe [Von Hand in festen Ansichten zeichnen](../guide/fixed-views.md)).
