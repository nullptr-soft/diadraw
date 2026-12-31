# Grenzen

Ein Element mit Kindern wird als Grenze um sie herum gezeichnet, unabhängig von seiner Form:

```
model {
  shop = system "Shop" {
    web = container "Web app"
    orders = database "Orders"
  }
}
```

`shop` ist ein gestrichelter Kasten um `web` und `orders`, mit seinem Namen oben. Was andere Elemente enthalten kann, steht unter [Container und Verschachtelung](containers.md).

## Was anders gezeichnet wird

Diese Elemente werden nicht als Grenze gezeichnet:

| Ein Element mit Kindern, das                                                                             | Wird gezeichnet als                                                                    |
| -------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------- |
| Im Design `drawio` ein eigenes Aussehen hat                                                              | Dieses Aussehen                                                                        |
| Die Form `frame`, `lifeline` oder `swimlane` hat                                                         | Diese Form                                                                             |
| Die Form `looplimit` hat                                                                                 | Eine Schleife mit ihren Begrenzungen über und unter den Kindern                        |
| Von einer UML-Art ist, die andere in einer eigenen Zeichnung enthält: ein Paket, ein Knoten, ein Zustand | [Die Zeichnung seiner Art](library-drawings.md#uml-arten-die-andere-enthalten)         |
| Abschnittszeilen hat                                                                                     | Ein Rahmen mit ihnen unter seinem Namen (siehe [Abschnitte](compartments-and-ends.md)) |
| Die Form `octagon` oder `folder` hat, die ihm eine seiner Arten gibt                                     | Diese Form, die es um die Kinder herum behält                                          |
| Eine `table` ist, deren Kinder alle `row`s oder Ports sind                                               | Eine Tabelle mit den Kindern als Zeilen unter ihrem Namen                              |

Die Art, die ein `octagon` oder einen `folder` gibt, ist die einer Bibliothek, etwa `cmmn:stage` und `cmmn:caseplan`, oder die des Dokuments. Ein Ordner mit eckigem Reiter schreibt seinen Namen in den Reiter.

Ein `octagon` oder ein `folder`, den nur ein Stilblock gibt, zeichnet die Grenze, ebenso wie ein `hexagon` oder `cylinder` aus einem Stilblock.

## Eine Tabelle und ihre Zeilen

Eine `table`, deren Kinder alle Zeilen sind, ist zum Beispiel eine `er:entity` mit ihren `er:attribute`s. Ihre Tabelle bestimmt Platz und Größe einer Zeile:

- `pin`, `size` oder `rotate` für eine Zeile und `route` für eine Linie zu ihr werden als ignoriert gemeldet.
- Eine Zeile auf der Zeichenfläche zu ziehen, bewirkt nichts.

Ein Port an einer Zeile macht die Tabelle zu einem gewöhnlichen Container, denn eine Zeile hat keinen eigenen Rand für ihn.

## Die Größe eines Containers

`size` in einer Ansicht ist für ein Element mit Kindern die kleinste Größe, die sein Kasten einnimmt.

- Er ist nie kleiner als seine Kinder samt dem Abstand um sie herum oder als [sein Titel](#wie-breit-eine-grenze-ist).
- Der zusätzliche Platz entsteht rechts und unten, sodass die Kinder ihren Platz unter dem Namen behalten.
- Ein `size`, das in keiner Richtung größer ist, bewirkt nichts und wird als ignoriert gemeldet.

Ein in einer fixed-Ansicht angehefteter Container hat genau die angegebene Größe: die des Pins, sonst die aus seinem `size`, auch wenn sie kleiner ist als seine Kinder. Ohne beides ist er so groß, wie seine Kinder es verlangen.

## Was in der Ecke steht

| Die Grenze von                             | Zeigt                                                                         | Wo                         |
| ------------------------------------------ | ----------------------------------------------------------------------------- | -------------------------- |
| Einer Bibliotheksart mit eigener Zeichnung | Diese Zeichnung, gefolgt vom Namen: die Flagge einer `aws:region`             | In der linken oberen Ecke  |
| Einem Element ohne eine solche Zeichnung   | Als Miniatur die Form, die das Element allein hätte, in seinen eigenen Farben | In der rechten oberen Ecke |

Die Zeichnung einer Bibliotheksart wird weggelassen, wenn das Element Abschnittszeilen hat (siehe [Wie eine Art gezeichnet wird](../libraries/kind-looks.md#ein-element-mit-kindern)).

Die Miniatur ist der Zylinder einer `database`, der liegende Zylinder einer `queue`, das `hexagon` oder die `cloud` aus einem Stilblock oder der Kasten einer UML-Klasse mit ihrem Namensabschnitt.

Ein einfacher Kasten (ein `system`, ein `container`) zeigt keine, denn die Grenze ist schon einer. Auch eine Form, die andere umrahmt, erläutert oder vertritt, zeigt keine: Text, ein Bild, eine Person, eine Tabelle, die mehr als Zeilen enthält.

Die Miniatur wird weggelassen, wo sie nicht passt: in einem Kasten, der neben dem Titel zu schmal oder zu niedrig für sie ist, oder wenn ein Kind in die Kopfzeile hineinragt.

## Wie breit eine Grenze ist

Eine Grenze ohne die Zeichnung einer Bibliotheksart und ebenso die eigene Zeichnung einer UML-Art ist mindestens so breit wie ihr Titel, samt der Miniatur oder dem Ecksymbol (dem einer `uml:component`) daneben, wenn es eines gibt.

Der Titel besteht aus dem Namen und der Schlüsselwortzeile, ohne den Text der Art bei `kindText false`.
