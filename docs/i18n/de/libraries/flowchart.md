# Die Bibliothek flowchart

`import "flowchart" as fc` gibt dir die Flussdiagramm-Symbole aus Ecma-4, ISO 5807 und der Palette Flowchart von draw.io. Version 1.0.0 hat 27 Arten von Elementen und 5 Arten von Linien. `process`, `decision`, `start` und `end` bleiben eingebaut.

```diadraw example
import "flowchart" as fc

model {
  begin = start "Start"
  read = fc:data "Read order"
  each = fc:loop "For each line" {
    price = fc:predefined "Price the line"
  }
  invoice = fc:document "Invoice"
  finish = end "End"
  hint = fc:comment "One line per product"
  begin -> read
  read -> each
  each -> invoice
  invoice -[fc:transport]-> finish
  hint -[fc:annotates]-> each
}

view chart {
  include *
}
```

Wie du diese Symbole in den Apps hinzufügst, zeigt die Seite [Flussdiagramme auf der Zeichenfläche zeichnen](../guide/flowcharts.md).

## Alle Arten

Mit `import "flowchart" as fc` wird die Art `flowchart:data` als `fc:data` geschrieben.

[Alle Arten der Bibliothek flowchart](../../assets/builtin/flowchart/diadraw-library.json)

### Alle Arten von Linien

[Alle Arten von Linien der Bibliothek flowchart](../../assets/builtin/flowchart/diadraw-library.json#relationships)

## Operationen

Neun Arten bauen auf dem eingebauten `process` auf, daher erreicht `style process { … }` sie alle:

| Art           | Symbol                                         | Steht für                                                     |
| ------------- | ---------------------------------------------- | ------------------------------------------------------------- |
| `predefined`  | Ein Kasten mit einem Strich an jeder Seite     | Ein Unterprogramm, das als ein Schritt behandelt wird         |
| `preparation` | Ein Sechseck                                   | Das Setzen eines Schalters, das Initialisieren einer Routine  |
| `manual`      | Ein Trapez, die breite Seite oben              | Ein Schritt außerhalb des Systems, im Tempo eines Menschen    |
| `auxiliary`   | Ein Quadrat                                    | Ein Schritt außerhalb des Systems, auf eigenständigen Geräten |
| `merge`       | Ein Dreieck mit der Spitze nach unten          | Eine geordnete Menge, aus mehreren gebildet                   |
| `extract`     | Ein Dreieck mit der Spitze nach oben           | Die Teilmengen einer Menge, die ein Kriterium erfüllen        |
| `collate`     | Zwei Dreiecke, die sich an der Spitze berühren | Zusammenführen und Entnehmen zugleich                         |
| `sort`        | Eine Raute, quer durch die Mitte geteilt       | Eine Menge, nach einem Schlüssel geordnet                     |
| `delay`       | Ein Kasten mit runder rechter Seite            | Ein Warten, bevor der Ablauf weitergeht                       |

## Daten und Medien

`data` ist das Parallelogramm: Daten auf einem beliebigen Medium oder ein Schritt der Ein- oder Ausgabe. Vierzehn Medien bauen darauf auf, daher nimmt `include fc:data` sie alle in eine Ansicht auf:

| Art           | Symbol                                                                 | Medium                         |
| ------------- | ---------------------------------------------------------------------- | ------------------------------ |
| `document`    | Ein Blatt mit welliger Unterkante                                      | Ein gedrucktes Dokument        |
| `documents`   | Blätter, hintereinander gestapelt                                      | Mehrere Dokumente              |
| `manualinput` | Ein Kasten mit schräger Oberkante                                      | Eine Tastatur oder Konsole     |
| `card`        | Eine Karte mit abgeschnittener Ecke oben links                         | Lochkarten                     |
| `carddeck`    | Ein Kasten in Perspektive                                              | Ein Kartenstapel               |
| `cardfile`    | Eine Karte mit einem Eckzeichen dahinter                               | Eine Kartei                    |
| `papertape`   | Ein Streifen mit welliger Ober- und Unterkante                         | Lochstreifen                   |
| `tape`        | Eine Spule: ein Kreis mit einem Schwänzchen                            | Magnetband                     |
| `drum`        | Ein liegender Zylinder                                                 | Eine Magnettrommel             |
| `disk`        | Ein stehender Zylinder                                                 | Eine Magnetplatte              |
| `internal`    | Ein Kasten mit einer Linie innen an der Ober- und der linken Kante     | Interner Speicher              |
| `stored`      | Ein Kasten mit runder linker und nach innen gewölbter rechter Seite    | Gespeicherte Daten im System   |
| `offline`     | Ein Dreieck mit der Spitze nach unten und einem Strich nahe der Spitze | Speicher außerhalb des Systems |
| `display`     | Ein Kasten mit spitzer linker und runder rechter Seite                 | Ein Bildschirm                 |

## Ablaufsteuerung und Kommentare

| Art        | Symbol                                                 | Steht für                                         |
| ---------- | ------------------------------------------------------ | ------------------------------------------------- |
| `parallel` | Zwei parallele Balken, ohne Namen                      | Wege, die gleichzeitig laufen                     |
| `loop`     | Eine Anfangs- und eine Endgrenze, jede mit ihrem Namen | Eine Schleife um die Schritte, die sie wiederholt |
| `comment`  | Sein Text neben einer offenen Klammer                  | Mehr über einen Schritt oder eine Linie           |

## Arten, die Schritte enthalten

Zwei Arten enthalten andere Elemente. Die übrigen haben `canContain: false` oder bauen auf einer Art auf, die es hat.

| Art          | Ihre Kinder              | Wo sie gezeichnet werden                                 |
| ------------ | ------------------------ | -------------------------------------------------------- |
| `loop`       | Der Rumpf einer Schleife | Zwischen ihren beiden Grenzen                            |
| `predefined` | Ein Unterprogramm        | Nur in seiner Ansicht, zum Beispiel `view steps of bill` |

Dafür hat `predefined` den Wert `closed: true` ([Was die Elemente einer Art enthalten können](kind-contents.md#geschlossene-arten)).

## Arten von Linien

Ein einfaches `->` ist der Ablauf. Die Bibliothek fügt fünf Arten von Linien hinzu:

| Art         | Gezeichnet als                           | Steht für                                                           |
| ----------- | ---------------------------------------- | ------------------------------------------------------------------- |
| `transport` | Eine doppelte Pfeilspitze                | Ein Medium, das von Hand oder mit einem Fahrzeug transportiert wird |
| `link`      | Ein Zickzack in der Mitte                | Daten, die über ein Netzwerk gesendet werden                        |
| `deferred`  | Eine gepunktete Linie                    | Ein Ablauf außerhalb der Zeitachse des Diagramms                    |
| `jump`      | Ein Strich quer über den Anfang          | Ein Sprung am normalen Ablauf vorbei                                |
| `annotates` | Eine gestrichelte Linie ohne Pfeilspitze | Die Bindung eines Kommentars an einen Schritt oder eine Linie       |

`annotates` hat `connects` mit `comment` als Quelle. Eine Linie, die du auf der Zeichenfläche von einem Kommentar aus ziehst, wird daher als `-[fc:annotates]->` geschrieben.

## draw.io

Der Export nach draw.io schreibt jede Art als Form von draw.io, meist aus der Palette Flowchart, `mxgraph.flowchart.…`. Zwei Arten teilen sich die Form mit einer anderen: `offline` wird wie `merge` geschrieben und `cardfile` wie `card`.

Ein draw.io-Import liest die Formen einer Seite nur auf einer Flussdiagramm-Seite als diese Arten. Das ist eine Seite, die nicht als UML, ER oder BPMN gelesen wurde und auf der eines von beiden steht:

- eine Form, die nur in Flussdiagrammen gezeichnet wird, zum Beispiel eine Schleifengrenze, ein Konnektor zu einer anderen Seite oder eine der eigenen Formen der Palette, für die die Bibliothek eine Art hat
- eine Raute zusammen mit einem Parallelogramm, einem Sechseck oder einem Kasten mit seitlichen Strichen

| Auf einer Flussdiagramm-Seite                                       | Gelesen als                                     |
| ------------------------------------------------------------------- | ----------------------------------------------- |
| Eine Form der Palette, für die die Bibliothek eine Art hat          | Ihre Art                                        |
| Eine einfache Form, die die Palette auch hat: ein Parallelogramm    | Ihre Art: `data`                                |
| Eine Schleifengrenze und eine umgedrehte mit derselben Beschriftung | Ein `loop`, der die Schritte dazwischen enthält |
| Eine Schleifengrenze ohne Gegenstück                                | Ein `process` mit der Form der Grenze           |
