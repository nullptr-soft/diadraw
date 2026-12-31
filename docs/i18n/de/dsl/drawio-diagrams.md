# Aus draw.io importierte Diagramme

Ein aus draw.io importiertes Diagramm wird geschrieben wie jedes [freie Diagramm](freeform.md), mit seinem Aussehen in Stilblöcken. Es wählt das Design `drawio`. Der Import schreibt jedes Aussehen, das er antrifft, einmal, samt der Form, als Block für einen Tag, der nach Farbe und Form benannt ist, und gibt den Elementen und Linien mit diesem Aussehen den Tag:

```
theme drawio

model {
  a = process "Billing" tag "blue ellipse" prop "drawio.id" "2" prop "drawio.style" "ellipse;fillColor=#dae8fc;strokeColor=#6c8ebf;"
  b = process "Ship" tag "blue ellipse" prop "drawio.id" "3" prop "drawio.style" "ellipse;fillColor=#dae8fc;strokeColor=#6c8ebf;"
  a_b = a -> b "paid" tag "black line" prop "drawio.id" "4" prop "drawio.style" "endArrow=classic;"
}

style tag "blue ellipse" {
  shape ellipse
  fill "#dae8fc"
  stroke "#6c8ebf"
}

style relationship tag "black line" {
  endArrow classic
}

style a_b {
  labelAt -0.5
}
```

Was nur ein Element oder eine Linie hat, kommt in einen Block, der sie nennt: der Platz der Beschriftung oder des Kastens selbst und die fetten und durchgestrichenen Stellen der Beschriftung.

## Was der Import schreibt

| Im Text                                          | Was es ist                                                                                                                             |
| ------------------------------------------------ | -------------------------------------------------------------------------------------------------------------------------------------- |
| Ein Tag-Block                                    | Ein Aussehen. Dasselbe Aussehen bei zwei Formen ergibt zwei Blöcke, deshalb nennt der Name des Tags die Form                           |
| Ein Tag mit einer Nummer, `"blue ellipse 2"`     | Das zweite von zwei Aussehen desselben Namens                                                                                          |
| Ein Block, der ein Element oder eine Linie nennt | Die sechs Schlüssel, die ein Import dort schreibt: `labelAt`, `labelOffset`, `anchor`, `anchorOffset`, `fontRuns` und `lineFontStyles` |
| Der Name einer Linie, etwa `a_b`                 | Der Name, den ein Import einer Linie gibt, die einen eigenen Block braucht                                                             |
| `drawio.id`                                      | Die ID der Zelle, für den Export. Sie ändert nichts an der Zeichnung                                                                   |
| `drawio.style`                                   | Die unveränderte Zeichenkette von draw.io, für den Export                                                                              |

Ein Import schreibt seine Stilblöcke zuletzt, nach dem Modell und seinen Ansichten, damit das Diagramm zuerst kommt. **Format source** (**Format Document** in VS Code) lässt sie dort. Wird die ganze Datei in kanonischer Reihenfolge neu geschrieben (`diadraw format` oder eine Bearbeitung auf der Zeichenfläche, die die Datei neu formatiert), kommen sie wieder nach oben.

## Das Design drawio

Unter dem Design `drawio` oder einem im Dokument deklarierten Design, das es erweitert, sind die Blöcke für Tags und für Arten mit Tag der eigene draw.io-Stil eines Elements oder einer Linie. Darüber liegen die Blöcke, die es oder sie nennen.

| Ein Element oder eine Linie                       | Wie es gezeichnet wird                                                                                                              |
| ------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------- |
| Mit einem solchen eigenen Aussehen                | Wie in draw.io, mit weißer Füllung und schwarzer Linie, wo die Blöcke nichts sagen, in jeder Ansicht, egal welches Design sie wählt |
| Ein Container mit einem solchen Aussehen          | Mit seiner eigenen Form statt einer gestrichelten Grenze                                                                            |
| Ohne einen solchen Tag, etwa von Hand hinzugefügt | Mit dem Aussehen des Designs. Ein Block, der es oder sie nennt, ändert nur, was er sagt                                             |

Ein Block für einen Tag, den nichts hat, ist eine Warnung. In einem Dokument mit einem anderen Design ändert ein Tag-Block das Aussehen des Designs, wie jeder Block.

## Importieren ohne draw.io-Eigenschaften

Ein Import ohne draw.io-Eigenschaften lässt jede Eigenschaft `drawio.*` weg.

| Wo                                           | So                                   |
| -------------------------------------------- | ------------------------------------ |
| Auf der Befehlszeile                         | `--drawio-properties drop`           |
| Im Importdialog der Apps                     | **Keep draw.io properties** abwählen |
| Wo VS Code stattdessen mit einer Liste fragt | **Leave out draw.io properties**     |

- Das Diagramm wird gleich gezeichnet, bis auf die Typzeile einer Zelle aus der C4-Palette von draw.io, die weiterhin `drawio.style` liest.
- Der Export gibt den Zellen neue IDs und schreibt einen Stil, der aus jedem Aussehen gebildet ist.

Aus einem Diagramm, das mit ihnen importiert wurde, kannst du sie später entfernen: siehe [Importeigenschaften entfernen](../guide/import-properties.md).

## Eine Datei aus einem älteren Import

Eine Datei, die importiert wurde, als ein Import das Aussehen noch in den Deklarationen hielt, meldet einen Fehler. Er bittet dich, das Diagramm neu zu importieren oder die Datei von Hand zu korrigieren:

1. Schreibe `theme drawio` ganz oben hin.
2. Verschiebe jedes `shape` und alles, was mehrere Elemente gemeinsam haben, in den Block ihres Tags.
3. Verschiebe, was ein einzelnes Element hat, in den Block, der es nennt.
