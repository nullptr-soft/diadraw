# Die Zeichenfläche leeren

**Clear canvas** beginnt das geöffnete Diagramm ganz von vorn. Alles verschwindet: Elemente, Beziehungen, Ansichten, Stile und Designs.

| Wo                      | Wie                                                                                                                            |
| ----------------------- | ------------------------------------------------------------------------------------------------------------------------------ |
| Web-App und Desktop-App | Wähle **Diagram ▸ Clear canvas…**                                                                                              |
| VS Code                 | Führe **DiaDraw: Clear Canvas…** aus der Befehlspalette aus, oder klicke mit der rechten Maustaste auf die leere Zeichenfläche |

## Was übrig bleibt

Der Text wird zu einem leeren Modell, und die Zeichenfläche zeigt dessen einzige, leere Ansicht:

```
model {
}
```

Die Datei bleibt unter demselben Namen geöffnet, das nächste Speichern überschreibt sie also mit dem leeren Diagramm.

## Wann die App vorher fragt

| Das Diagramm                                                   | Was geschieht                |
| -------------------------------------------------------------- | ---------------------------- |
| Hat Änderungen, die nicht gespeichert sind                     | Die App fragt vor dem Leeren |
| Wurde nie in einer Datei oder an einem Speicherort gespeichert | Die App fragt vor dem Leeren |
| Ist gespeichert, und seitdem hat sich nichts geändert          | Es wird sofort geleert       |
| Ist schon leer                                                 | Es passiert nichts           |

Ein Diagramm in der Web-App, das nie gespeichert wurde, gilt als ungespeichert, die Web-App fragt also jedes Mal danach.

## Das Diagramm zurückholen

Das Leeren ist eine einzige Änderung wie jede andere. Ein einziges **Undo** (Ctrl+Z oder ⌘Z auf dem Mac) bringt das ganze Diagramm zurück, im Text und auf der Zeichenfläche. Die Zeichenfläche zeigt dann die erste Ansicht des Diagramms.

## Wenn du etwas anderes willst

| Ziel                                           | Verwende                                                  |
| ---------------------------------------------- | --------------------------------------------------------- |
| Das Diagramm behalten und ein anderes beginnen | **File ▸ New** in der Desktop-App; das öffnet ein Fenster |
| Den Zoom zurücksetzen, nicht das Diagramm      | **View ▸ Actual size** (Ctrl+0 oder ⌘0)                   |
| Das ganze Diagramm sehen                       | **View ▸ Fit view** (Ctrl+Umschalt+H oder ⇧⌘H)            |

In der Web-App nimmt **File ▸ New** den Platz des geöffneten Diagramms ein, nachdem sie nach ungespeicherten Änderungen gefragt hat.
