# Freie Diagramme

Nicht jede Zeichnung hat eine Notation. Für eine Skizze, einen Raumplan oder eine Folie setzt du Kästen dorthin, wo du sie haben willst, und gibst ihnen das Aussehen, das dir gefällt. In der Ansicht steht `layout fixed`, und nichts bewegt sich von selbst.

```diadraw example
style idea {
  fill "#fff2cc"
  stroke "#d6b656"
  rounded true
}

style plan {
  shape cloud
}

style ship {
  shape hexagon
  fill "#d5e8d4"
  stroke "#82b366"
}

model {
  idea = process "An idea"
  plan = process "Talk it over"
  ship = process "Do it"

  idea -> plan
  plan -> ship
}

view sketch {
  include *
  layout fixed
  pin idea at 20, 90 size 130, 60
  pin plan at 220, 20 size 170, 110
  pin ship at 460, 90 size 130, 70
  note "Still open: when?" at 230, 180
}
```

## So zeichnest du eins

1. Klicke auf eine leere Stelle der Zeichenfläche. Stelle im Bereich Properties unter **View** das Layout auf **Fixed**.
2. Füge Kästen mit **Add shape** hinzu und zieh sie an ihren Platz.
3. Zieh an einer Ecke, um die Größe eines Kastens zu ändern, und am runden Griff an seiner oberen rechten Ecke, um ihn zu drehen.
4. Zieh den runden Griff an der Seite eines Kastens auf einen anderen Kasten, um die beiden zu verbinden.
5. Zieh an einem Griff auf einer Linie, um sie zu knicken.

Alles, was du tust, wird in den Text geschrieben. Du kannst ihn aber ignorieren.

## Was du verwenden kannst

| Ziel                                                          | Siehe                                                         |
| ------------------------------------------------------------- | ------------------------------------------------------------- |
| Genau verschieben, Größe ändern und knicken                   | [Von Hand in festen Ansichten zeichnen](fixed-views.md)       |
| Kästen ausrichten                                             | [Das Raster](grid.md) und [Hilfslinien](alignment-guides.md)  |
| Einem Kasten eine Farbe oder andere Form geben                | [Das Aussehen eines Elements](element-look.md)                |
| Eine Form nach ihrem Namen wählen                             | [Grundformen](../dsl/base-shapes.md)                          |
| Eine Linie punktieren, biegen oder mit anderen Enden versehen | [Linienenden und Linienstile](line-styles.md)                 |
| Text, Notizen und Rahmen auf die Zeichenfläche setzen         | [Eine Ansicht mit Anmerkungen versehen](annotating-a-view.md) |
| Formen in einen Rahmen mit Titel setzen                       | [Formen gruppieren](grouping.md)                              |

## Wann DiaDraw das Layout machen sollte

Eine Zeichnung, die sich ständig ändert, ist ohne `layout fixed` einfacher: Ein neuer Kasten findet dann selbst seinen Platz, und die anderen rücken zur Seite. Du kannst trotzdem sagen, wohin ein einzelner Kasten kommt. Siehe [Kästen verschieben](moving.md).

## Weiter

- **File ▸ Examples… ▸ C4 ▸ Freeform notes** setzt eine Notiz an einen eigenen Platz.
- [Import und Export](import-export.md#drawio) liest die Dateien von draw.io, deren Formen ihren Platz behalten.
