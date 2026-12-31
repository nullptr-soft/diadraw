# Diagnosen

Das Lesen bricht nie ab. Ein Fehler bekommt eine Meldung, und der Rest der Datei wird trotzdem gelesen. `diadraw check file.draw` gibt die Meldungen als `file:line:column: error|warning: message` aus:

```text
shop.draw:4:8: error: Unknown element "biling"; did you mean billing?
shop.draw:9:11: warning: Unknown style key "fil"; did you mean fill?
```

Zeilen und Spalten werden ab 1 gezählt. Spalten zählen UTF-16-Codeeinheiten, wie in Editoren.

Dieses Kapitel beschreibt die Fehler. Die Warnungen und die Notationsprüfung stehen unter [Warnungen](warnings.md).

## Wie sich der Parser fängt

Der Parser fängt sich nach Syntaxfehlern von selbst. Eine Anweisung, die er nicht lesen kann, wird markiert, und der Text wird bis zum Ende ihrer Zeilen übersprungen (siehe [Zeilen und Anweisungen](syntax.md#zeilen-und-anweisungen)). Der Rest der Datei kommt trotzdem ins Modell.

Eine Zeile, die innerhalb eines Blocks eine Anweisung der obersten Ebene beginnt (`view v {`, `style …`), beendet diesen Block. Ein fehlendes `}` kostet also nur eine Meldung, und der nächste Block wird gelesen.

## Syntaxfehler

Jeder Syntaxfehler sagt, was der Parser erwartet und was er gefunden hat: `Expected an element kind after =, such as container, found "}"`. Übersprungener Text wird einmal und vollständig zitiert: `Unexpected text "Handles orders"`. Eine Zeile bekommt einen Syntaxfehler, für ihre erste falsche Stelle.

### Gewohnheiten aus anderen Sprachen

Auf Gewohnheiten aus anderen Sprachen antwortet ein Tipp, der zeigt, was du schreiben sollst:

| Geschrieben                                                                                                  | Der Tipp zeigt                                                 |
| ------------------------------------------------------------------------------------------------------------ | -------------------------------------------------------------- |
| Ein Doppelpunkt vor einer Beschriftung: `a -> b: "calls"`                                                    | `a -> b "label"`                                               |
| Ein Kommentar mit `#`                                                                                        | `//` und `/*`                                                  |
| `fill #fff` in einem Stilblock                                                                               | Die Farbe in Anführungszeichen: `fill "#438dd5"`               |
| `fill: "#fff"` in einem Stilblock                                                                            | Den Schlüssel und seinen Wert ohne Doppelpunkt                 |
| Kommas in einer Liste: `include a, b`                                                                        | `include a b`                                                  |
| `person a "A"`                                                                                               | `a = person "…"`                                               |
| `tech` oder `technology`                                                                                     | `classifier`                                                   |
| Ein Bindestrich in einem Namen: `my-app`                                                                     | `my_app`                                                       |
| `<-` oder `--` als Pfeil                                                                                     | `b -> a` für `a <- b`                                          |
| `a -> b -> c`                                                                                                | Jedes `->` in einer eigenen Zeile                              |
| `a -> b` außerhalb von `model`                                                                               | Dass Elemente und Beziehungen in `model { … }` gehören         |
| Ein Titel einer Ansicht: `view v "Title" {`                                                                  | `text "Title"` in der Ansicht                                  |
| `layout layered right`                                                                                       | `layout layered direction right`                               |
| Ein Rahmen, der mit `end` endet                                                                              | Geschweifte Klammern: `alt "ok" { … } else "failed" { … }`     |
| Eine andere Angabe als der Titel und `description` in der ersten Zeile von `model`: `model "Shop" tag "x" {` | Dass diese Zeile nur einen Titel und eine Beschreibung annimmt |
| Eine zweite Zeichenkette in der ersten Zeile von `model`: `model "Shop" "About" {`                           | Die `description`, die du schreiben sollst                     |
| Ein Aussehen im Rumpf eines Elements: `a = process { fill "#f00" }`                                          | Eine Stilregel: `style a { fill "#f00" }`                      |

### Die Zeilenregeln

Eine Zeile, die gegen [die Zeilenregeln](syntax.md#zeilen-und-anweisungen) verstößt, sagt, gegen welche:

| Die Zeile                                                        | Die Meldung sagt                                                                                                                              |
| ---------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------- |
| Enthält eine zweite Anweisung                                    | `a line holds one statement: start the next one on a line of its own`. In einer Liste nennt sie das Wort: `start layout on a line of its own` |
| Ist unter einer Anweisung eingerückt, die sie nicht fortsetzt    | Dass die Zeile mit der Einrückung der Anweisung stehen soll                                                                                   |
| Ist eine Angabe, die ohne Einrückung unter ihrer Anweisung steht | `a clause goes on a line indented under its statement`                                                                                        |

### Ein Aussehen in einer Deklaration

Ein `shape` oder `style "…"` in einer Deklaration ist ein Fehler:

| Geschrieben bei                                                                                   | Der Fehler                                                                                                                                                                  |
| ------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Einem Element oder einer Linie mit Namen                                                          | Nennt den Block, den du stattdessen schreiben sollst, `style ID { shape X k v … }`, und liest dafür aus der Zeichenkette die Teile `k=v` und die CSS-ähnlichen Teile `k: v` |
| Einer Linie ohne Namen                                                                            | Sagt, dass du die Linie zuerst benennen sollst                                                                                                                              |
| Einer Notiz, einem Text, einem Rahmen oder einem Pfeil                                            | Zeigt den eigenen Block der Dekoration: `{ fontSize 18 bold true }`                                                                                                         |
| Den Deklarationen einer Datei, die aus draw.io importiert wurde, als das Aussehen noch dort stand | Wird einmal gemeldet, für alle zusammen                                                                                                                                     |

## Modellfehler

Modellfehler kommen aus den Operationen des Kerns und aus dem Auflösen der Verweise. Sie stehen bei der Textstelle, um die es geht.

### Namen

- Ein unbekanntes Element, mit dem Element, das wahrscheinlich gemeint war, oder damit, wie man es deklariert.
- Eine unbekannte Beziehung in `route` und `connector`.
- Eine doppelte ID.
- Ein Element, eine Linie oder ein Szenario mit dem Namen einer Art.
- Eine Linie mit dem Namen eines Elements.

### Ports und Container

- Ein Port außerhalb eines Elements oder mit eigenen Kindern.
- Ein Element in einem Element, [das keine anderen enthalten kann](what-can-contain-other-elements.md), oder mit einem solchen hinter `in`.

### Entfernte Schreibweisen

| Geschrieben                                               | Der Fehler zeigt                                        |
| --------------------------------------------------------- | ------------------------------------------------------- |
| Die entfernte Angabe `port http north`                    | Das Kind, das du schreiben sollst, und seinen Stilblock |
| Die entfernte Zeile `use`                                 | Den `import`, den du schreiben sollst                   |
| Ein alter Name einer Art aus einer eingebauten Bibliothek | Den neuen                                               |

### Importe

- Ein falscher Bibliotheksname in einem `import`.
- Ein wiederholter Alias oder ein Alias `tag` oder `relationship`.
- Ein `as` beim `import` einer Datei.

Diese Fehler stehen beim Pfad des Imports (siehe [Modelle in mehreren Dateien](models-in-several-files.md)):

- Ein `import` einer Datei, die sich nicht lesen lässt oder die zur Datei mit diesem Import zurückführt.
- Ein Name, der in zwei Dateien deklariert ist.
- Ein Fehler in einer importierten Datei.

Ein Name, den auch die importierende Datei deklariert, ist ein Fehler bei seiner Deklaration in dieser Datei. Ein importiertes Element mit dem Namen einer Art der importierenden Datei ist ein Fehler beim Pfad des Imports.

### Pfeile in einer Ansicht

Ein Pfeil in einer Ansicht (`memo -> api`) ist ein Fehler:

- Wenn er mit etwas anderem als `->` geschrieben ist. Bei `<->` zeigt der Fehler `{ startArrow classic }`.
- Wenn beide Enden Elemente sind. Der Fehler zeigt die Beziehung, die du schreiben sollst.
- Wenn er etwas mit sich selbst verbindet.
- Wenn ein Ende einen anderen Pfeil, eine Linie oder etwas nennt, das weder eine Dekoration der Ansicht noch ein Element ist.

Ein Ende, das ein Element ist, das die Ansicht nicht zeichnet, führt zu einer Warnung (siehe [Pfeile](decoration-arrows.md)).
