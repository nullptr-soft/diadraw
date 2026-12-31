# Wie eine Art gezeichnet wird

Die Schlüssel einer Art geben ihren Elementen das Aussehen. Jeder Abschnitt sagt, was ein Dokument darüberlegen kann.

| Schlüssel                     | Was sie ergeben                                                     |
| ----------------------------- | ------------------------------------------------------------------- |
| `shape`, `base`               | Eine Zeichnung der Bibliothek oder eine Grundform                   |
| `fill`, `stroke`, `fontColor` | Die Farben der Art                                                  |
| `style`                       | Stilschlüssel für Elemente, mit denen die Art gezeichnet wird       |
| `width`, `height`             | Die Größe ihrer Elemente                                            |
| `factStyles`                  | Stilschlüssel, die ein Fakt hinzufügt                               |
| `drawing`                     | Eine Notation, die sich aus den Teilen der Bibliothek zusammensetzt |

## Form und Umriss

| Schlüssel | Zeichnet die Elemente der Art mit                                                           |
| --------- | ------------------------------------------------------------------------------------------- |
| `shape`   | Einer Zeichnung der Bibliothek, in Größe und Beschriftung wie bei einem Verweis mit `shape` |
| `base`    | Einer Grundform des Renderers, etwa `hexagon` oder `cylinder`                               |

Sind beide da, ist `base` der Umriss: Das Layout schneidet Linien an ihm ab, und die Exporte zeichnen ihn.

`shape` in einem Stilblock hat Vorrang. Eine Grundform ersetzt dort die Zeichnung und den Umriss.

Eine Zeichnung aus einer Bibliothek ersetzt nur die Zeichnung: Der Umriss bleibt der der Art. Eine [Form, die eine Art ist](kinds.md#formen-die-arten-sind-und-umbenannte-arten), bringt den Umriss dieser Art mit.

Eine Art ohne beides wird wie die Art gezeichnet, auf der sie aufbaut: siehe [Eine Art, die auf einer anderen aufbaut](kinds.md#eine-art-die-auf-einer-anderen-aufbaut).

## Farben

`fill`, `stroke` und `fontColor` sind die eigenen Farben der Art, wie bei einer deklarierten Art. Drei Dinge färben ein Element, und jedes zeichnet über das vorherige:

1. Die Regeln des Designs: seine Regel für die Art und auch seine Regel für `tag "external"`.
2. Die Farben der Art.
3. Die Stilblöcke des Dokuments.

## Stilschlüssel

`style` enthält Stilschlüssel für Elemente, mit denen die Art gezeichnet wird, unter den Stilblöcken des Dokuments.

| Die Art                     | Ihr `style`     | Was er ergibt               |
| --------------------------- | --------------- | --------------------------- |
| Die Schnittstelle von `uml` | `fontStyle 0`   | Einen einfachen Namen       |
| Der Endknoten von `uml`     | `strokeWidth 4` | Seinen Ring                 |
| Pool und Lane von `bpmn`    | `horizontal 0`  | Den Namen entlang der Seite |

Die übrige Notation von UML und BPMN zeichnen der Renderer und die Exporte nach dem Namen der Art in ihrer Bibliothek: ausgefüllte Aktivitätsknoten, die BPMN-Typen. Ebenso zeichnen sie den Zickzack der Verbindung aus der Bibliothek flowchart. Es ist also egal, welchen Alias ein Dokument der Bibliothek gibt.

## Größe

`width` und `height`, zusammen angegeben, sind die Größe, in der ihre Elemente gezeichnet werden, wenn eine Ansicht keine setzt: `size a 40, 40` hat Vorrang. Der Lollipop der Bibliothek `uml` ist 24 × 24 groß.

Die Größe sagt auch, wie eine Art gezeichnet wird, die auf `port` aufbaut (`"kind": "port"`):

| Die Portart                                     | Ihre Elemente                                           |
| ----------------------------------------------- | ------------------------------------------------------- |
| Hat eine Größe                                  | Ein Symbol am Rand des Besitzers, mit dem Namen daneben |
| Hat keine Größe und eine andere Form als `port` | Die Form enthält den Namen                              |

Die Pins der Bibliothek `uml` werden auf die erste Weise gezeichnet.

## Aussehen, das ein Fakt hinzufügt

`factStyles` nennt die Stilschlüssel für Elemente, die ein Fakt dem Aussehen der Art hinzufügt. Sie gelten, wenn ein Element den Fakt angibt und er nicht `false` ist, unter den Stilblöcken. `"factStyles": { "key": { "fontStyle": "4" } }` unterstreicht den Namen eines Schlüsselattributs.

## Eine Zeichnung aus Teilen

`drawing` setzt die Notation der Art aus den Teilen der Bibliothek (`parts`) zusammen, nach den Fakten, die ihre Elemente angeben.

| Schlüssel von `drawing` | Was er sagt                                                                                     |
| ----------------------- | ----------------------------------------------------------------------------------------------- |
| `width`, `height`       | Die Fläche, in der die Teile gezeichnet werden                                                  |
| `labelPosition`         | `inside` setzt den Namen hinein. Ohne es steht der Name darunter                                |
| `row`                   | `x`, `y` und `step`: wo die Mitten der Marker entlang einer Kante liegen und in welchem Abstand |
| `layers`                | Die Teile, die gezeichnet werden, der Reihe nach                                                |

### Eine Ebene

| Schlüssel einer Ebene | Was er sagt                                                                                     |
| --------------------- | ----------------------------------------------------------------------------------------------- |
| `part`                | Der Teil, der gezeichnet wird. Mit `{fact}` im Namen der Teil für den Wert des Fakts            |
| `if`                  | Zeichnet die Ebene nur bei diesen Werten: `{"interrupting": "false"}`, ein Wert oder eine Liste |
| `unlessStyle`         | Zeichnet sie nicht, wenn der Stil des Elements diesen Wert hat: `{"gatewayMarker": "0"}`        |
| `row: true`           | Setzt die Ebene in die Reihe                                                                    |

Mit `trigger timer` ist `marker_{trigger}` der Teil `marker_timer`. Ein Wert ohne eigenen Teil zeichnet nichts. Der Name eines Teils nennt seinen Wert bis zum nächsten `_`, deshalb passt `marker_timer_filled` nicht zu `marker_{trigger}`.

In `unlessStyle` nimmt ein Schlüssel, der nur ein oder aus kennt, `"1"` oder `"0"`, wie in `style` einer Art.

`lib build` prüft, ob die Fakten, die eine Ebene nennt, zu der Art gehören oder zu einer Art, auf der sie aufbaut.

### Ein Element mit Kindern

Ein Element der Art, das Kinder hat, wird als Grenze um sie gezeichnet. Die Zeichnung kommt in die linke obere Ecke der Grenze, 24 × 24 groß, dahinter der Name: so die Flagge von `aws:region` und das Symbol von `gcp:gke`. Ein solcher Rahmen hat eckige Ecken, sofern sein Stil nicht `rounded` sagt.

So wird das Element nicht gezeichnet, wenn einer dieser Punkte zutrifft:

- `labelPosition` der Zeichnung ist `inside`.
- Ein Stilblock gibt dem Element `shape`.
- Das Element hat Abschnittszeilen.
