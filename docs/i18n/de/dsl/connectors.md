# Konnektoren

Eine lange Linie oder eine Linie zu einem Schritt, den eine andere Ansicht zeichnet, lässt sich stattdessen als Konnektoren zeichnen: kleine beschriftete Symbole, die sagen „weiter bei dem mit derselben Beschriftung“. Im Modell bleibt die Linie eine Linie; nur diese Ansicht zeichnet sie in zwei Teilen.

```
view main {
  exclude archive
  connector "A" err -> read         // a pair of circles labelled A
  connector "P2" post -> archive    // archive is left out: an off-page connector at post
}
```

## Einen Konnektor schreiben

`connector "label" line` nennt seine Linie so wie `route`: über ihre Enden, wenn keine andere Linie sie verbindet (`connector "A" a -> b`), oder über den Namen der Beziehung (`connector "A" retry`). Die Beschriftung ist Pflicht; sie ist das, was die beiden Konnektoren eines Paares gemeinsam haben.

Eine Beschriftung steht für eine Stelle, an der es weitergeht: Linien mit derselben Beschriftung müssen an demselben Element enden, so wie die Ansicht es zeichnet.

`connector` ist ein kontextabhängiges Schlüsselwort: In einer Liste wie `include api connector db` ist es der Name eines Elements, denn eine Liste endet mit ihrer Zeile.

Das ist nicht der Konnektor aus UML zwischen Teilen oder Ports; der ist eine Linie der Art `uml:connects`.

## Was die Ansicht zeichnet

| Die Ansicht zeigt                 | Sie zeichnet                                                                                             |
| --------------------------------- | -------------------------------------------------------------------------------------------------------- |
| Beide Enden der Linie             | Ein Paar: eine kurze Linie von der Quelle in einen Kreis und von einem zweiten Kreis zum Ziel            |
| Ein Ende und lässt das andere weg | Einen Konnektor zu einer anderen Seite an dem Ende, das sie zeigt: ein Fünfeck mit der Spitze nach unten |

Der Konnektor zu einer anderen Seite hat die Beschriftung der Linie an seiner kurzen Linie, die auf das Fünfeck trifft wie der Teil eines Paares auf seinen Kreis.

Eine Linie zwischen ausgeblendeten Nachfahren wird zwischen deren sichtbaren Vorfahren gezeichnet, wie jede Linie, und ihre Konnektoren ebenso.

Die Größe eines Konnektors richtet sich nach seiner Beschriftung in der Textgröße des Designs. Eine größere `fontSize` aus dem Aussehen der Linie wird im Konnektor nur so groß gezeichnet, wie sie hineinpasst.

### Was jeder Teil eines Paares zeigt

- Die Beschriftung und die Klassifikatoren der Linie kommen an den ersten Teil.
- Jeder Teil zeichnet das Ende, das er berührt, mit dessen Rolle, Multiplizität, Qualifizierern und Zeichen, und nichts vom anderen Ende.
- Ein Zeichen ist eine Raute, eine Pfeilspitze oder ein Kreuz, egal ob es vom Ende, aus einem Stil oder von der Art der Linie kommt.

An seinem Konnektor wiederholt ein Teil die Pfeilspitze, die die Linie am anderen Ende hat (klassisch, offen oder als gefüllter Block), sodass man auch dort sieht, wohin die Linie geht:

| Die Linie | Der Teil                 | An seinem Kreis                             |
| --------- | ------------------------ | ------------------------------------------- |
| `a -> b`  | auf der Seite der Quelle | kommt dort mit der Pfeilspitze der Linie an |
| `a <-> b` | auf der Seite des Ziels  | geht dort mit einer Pfeilspitze ab          |

An einem Konnektor wird kein anderes Zeichen gezeichnet: keine Raute, kein Krähenfuß und nicht das leere Dreieck aus UML.

Es kommt auf die Form des Zeichens an. Eine Art, deren Richtung ein anderes Zeichen zeigt, zeigt an einem Konnektor daher noch keine Richtung: `bpmn:messageflow` aus BPMN mit der leeren Spitze oder ein halber Pfeil bei `async`.

## Wo die Konnektoren liegen

Jedes automatische Layout ordnet die Konnektoren an wie Knoten, jeden im Container und in den Lanes seines Endes.

Ein festes Layout lässt seine Container und Lanes, wie sie gezeichnet sind, und setzt jeden Konnektor dicht neben eine Seite seines Endes:

- von der Quelle weg in der Richtung der Ansicht und zum Ziel hin entgegen dieser Richtung;
- von der Seite eines Ports weg, wenn die Linie an einem Port liegt.

Ein Konnektor kann dort also außerhalb der Lane seines Endes liegen.

## Die Konnektoren sind Teil der Linie

- Ein Klick auf einen Konnektor wählt die Linie aus.
- Das SVG gibt den Konnektoren die `data-id` der Linie und die Klasse `dd-edge dd-connector`.
- Der draw.io-Export schreibt sie als Verweise von draw.io auf derselben Seite und zu einer anderen Seite, jeden mit seiner eigenen kurzen Linie.
- Wenn du die Linie entfernst, werden auch ihre Konnektoren entfernt.
- Wenn du die Linie umbenennst oder neu verbindest, wird die Linie, die der Konnektor nennt, neu geschrieben, wie bei einer Route.

## Warnungen

| Geschrieben                                                          | Die Warnung                                              |
| -------------------------------------------------------------------- | -------------------------------------------------------- |
| Ein zweiter `connector` für dieselbe Linie                           | Der letzte gewinnt                                       |
| Ein `route` für eine Linie, die die Ansicht als Konnektoren zeichnet | Die Linie hat keine eigene Route, die sich knicken ließe |
| Eine leere Beschriftung                                              | Fragt nach einer Beschriftung                            |
| Eine Beschriftung für Linien, die an verschiedenen Elementen enden   | Fragt nach einer anderen Beschriftung                    |
| Ein Konnektor, den die Ansicht nicht zeichnen kann                   | Sagt, dass der Konnektor nichts zeichnet                 |

Die Ansicht kann einen Konnektor nicht zeichnen, wenn:

- keines der Enden der Linie in der Ansicht ist;
- die Ansicht zwischen ihren Enden keine eigene Linie zeichnet: Beide liegen in einem Element, eines liegt im anderen, oder eine andere Linie verbindet schon dieselben zwei Elemente;
- die Ansicht die eines Szenarios ist, die Schritte zeichnet.

## Linien, die an einer Linie enden

Eine Linie, die an einer Linie endet, hat dort kein eigenes Ende für einen Konnektor: Die Ansicht zeichnet sie ganz, mit einer Warnung.

Eine Linie oder Verbindung (`on`) zu einer Linie, die als Konnektoren gezeichnet ist, geht zur Mitte von deren kurzer Linie an der Quelle, oder am Ziel, wenn nur das Ziel gezeichnet ist. Auch der draw.io-Export lässt sie an dieser kurzen Linie enden.
