# Elementarten

Die Art sagt, was ein Element ist. Stilblöcke und Designs wählen danach aus, und der BPMN-Export liest sie:

```
model {
  ann = person "Ann"
  shop = system "Shop" {
    web = container "Web app"
    orders = database "Orders"
    jobs = queue "Jobs"
  }
  ann -> shop.web "orders"
}
```

Elementarten sind offene Bezeichner. Jede Art, die weder eingebaut noch deklariert ist, wird mit einer Warnung angenommen.

- Bibliotheken bringen weitere mit: siehe [Arten der eingebauten Bibliotheken](built-in-library-kinds.md).
- Ein Dokument deklariert seine eigenen: siehe [eigene Arten](your-own-kinds.md).

## Die eingebauten Arten

Zwölf Arten sind eingebaut: die Wörter, die keiner Bibliothek gehören. Die [Notationsprüfung](../guide/notation-check.md) zählt `person`, `system`, `container` und `component` zu C4. Jede zeichnet eine eigene Form, die `shape` in einem Stilblock ersetzt:

| Art                                | Form       |
| ---------------------------------- | ---------- |
| `person`                           | `person`   |
| `system`, `container`, `component` | `rounded`  |
| `database`                         | `cylinder` |
| `queue`                            | `queue`    |
| `process`                          | `rounded`  |
| `decision`                         | `rhombus`  |
| `start`, `end`                     | `stadium`  |
| `group`                            | `rect`     |
| `port`                             | `port`     |

`person`, `decision`, `start` und `end` können keine anderen Elemente enthalten, ebenso wenig eine Art auf der Grundlage einer davon, sofern ihre Bibliothek es nicht erlaubt. Ein Port, gleich welcher Art, kann es nie ([was andere Elemente enthalten kann](what-can-contain-other-elements.md)).

## Der Name einer Art ist keine ID

Kein Element, keine Linie und kein Szenario darf wie eine Art heißen, auf keiner Verschachtelungsebene. Als Art gilt hier jedes davon:

| Benannt nach                                                   | Zum Beispiel                             |
| -------------------------------------------------------------- | ---------------------------------------- |
| Einer eingebauten Art                                          | `queue`, `decision`, …                   |
| Dem Wort für jede Beziehung oder der eingebauten Beziehungsart | `relationship`, `async`                  |
| Dem Wort, das in einem Selektor einen Tag einleitet            | `tag`                                    |
| Einer Art, die die Datei deklariert                            | `phase`, nach `kind phase = process { }` |
| Einer Art, mit der ein Element oder eine Linie geschrieben ist | `widget`, nach `a = widget "A"`          |
| Dem Alias einer Bibliothek, die die Datei verwendet            | `uml`                                    |

Jede solche Überschneidung ist ein Fehler am Namen, ebenso eine Linie, die wie ein Element heißt. So hat ein Wort in einem Selektor nur eine Bedeutung. Die Importe geben einem solchen Element eine andere ID (`queue1`).

## Eine Notiz ist keine Art

Eine Notiz ist nicht die Art eines Elements. Sie erklärt ein einzelnes Bild und gehört deshalb zur Ansicht: `note "…" right of a` (siehe [Dekorationen](decorations-and-connectors.md)). `x = note` ist ein Fehler, der diese Zeile zeigt.

Eine Bemerkung, die Teil des Modells ist, ist eine als Notiz gezeichnete Art:

- Die einer Bibliothek: `uml:comment` oder `bpmn:annotation`.
- Eine eigene, auf der Grundlage von `note`: `kind remark = note { }`.

`style note` in einem Design färbt die Notizen der Ansicht und die Elemente der Arten, die auf der Grundlage von note deklariert sind.

## Eine Form oder eine andere Groß- und Kleinschreibung als Art

| Geschrieben                                             | Die Warnung                                 |
| ------------------------------------------------------- | ------------------------------------------- |
| Eine Form als Art: `a = cylinder "DB"`                  | Nennt die Art, die sie zeichnet, `database` |
| Eine Art in anderer Groß- und Kleinschreibung: `Person` | Nennt die Art, die gemeint ist              |

## Eine Form, die ihrer Art widerspricht

Bei Arten, deren Umriss ihre Bedeutung ist, ergibt ein `shape` mit dem Umriss einer anderen solchen Art eine Warnung: `style check { shape person }` für `check = decision "In stock?"`. Das sind die Familien:

| Familie                | Formen                         |
| ---------------------- | ------------------------------ |
| Die Person             | `person`, `actor`              |
| Die Entscheidung       | `rhombus`                      |
| Der Start und das Ende | `stadium`, `circle`, `ellipse` |

Innerhalb einer Familie ist jede Form in Ordnung: ein `start` mit `shape circle`.

Eine Art einer eingebauten Bibliothek zeichnet ihr eigenes Aussehen, also ist ihr Umriss eine eigene Familie, wenn er nicht einer von diesen ist. Auch `style paid { shape person }` für ein `uml:state` ergibt eine Warnung. Eine von der Festplatte gelesene Bibliothek wird noch nicht geprüft.

Jede andere Art nimmt jede Form an.

## Wie eine Person gezeichnet wird

Eine `person` wird als Strichmännchen gezeichnet, mit der Beschriftung darunter in der Farbe `labelText` des Designs, denn die Beschriftung liegt auf der Zeichenfläche. `fontColor` in einem Stil ersetzt diese Farbe, und der eigene `style` eines draw.io-Imports behält das Schwarz von draw.io.

Ihre Füllung färbt den Kopf. `style person { fontColor }` im Design färbt die Beschriftung nur, wenn ein `shape` die Person als gefüllten Kasten zeichnet.
