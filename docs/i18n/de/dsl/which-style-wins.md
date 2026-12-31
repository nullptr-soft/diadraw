# Welcher Stil gewinnt

Mehrere Dinge geben einem Element oder einer Linie ihr Aussehen: das Design, die Art und jeder `style`-Block, der sie erreicht. Jedes setzt nur seine eigenen Schlüssel. Wo zwei denselben Schlüssel setzen, gewinnt das, was in der Reihenfolge unten später kommt, und innerhalb eines Schritts der spätere Block.

## Ein Element

| Schritt | Was wirkt                                                                                                                                                    |
| ------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| 1       | Das Design                                                                                                                                                   |
| 2       | Das Aussehen [einer deklarierten Art](your-own-kinds.md)                                                                                                     |
| 3       | `*`-Blöcke                                                                                                                                                   |
| 4       | Art-Blöcke, die der Grundlage unter denen der Art                                                                                                            |
| 5       | Die Tag-Regeln des Designs außer der für `external`, in der eigenen Reihenfolge des Designs. Seine [vordefinierten Stile](predefined-styles.md) gehören dazu |
| 6       | Tag-Blöcke                                                                                                                                                   |
| 7       | Blöcke für eine Art mit Tag                                                                                                                                  |
| 8       | Blöcke, die das Element nennen                                                                                                                               |
| 9       | Blöcke, die das Element mit einem Tag nennen                                                                                                                 |

```
style * { fontColor "#334155" }          // step 3
style container { fill "#438dd5" }       // step 4
style tag "legacy" { fill "#999999" }    // step 6: a legacy container is grey
style shop.db { fill "#fee2e2" }         // step 8: shop.db is pink, legacy or not

model {
  shop = system "Shop" {
    db = container "Orders" tag "legacy"
    api = container "API" tag "legacy"
  }
}
```

Die `notation` einer Ansicht ändert darin das Aussehen einer Bibliotheksart in Schritt 2, dem Schritt für das eigene Aussehen einer Art: über dem Design, unter jedem Stilblock.

Eine `c4:instance`, die als ein anderes Element gezeichnet wird, wird wie dieses Element gestaltet und danach durch ihre eigenen Blöcke ab Schritt 4. Eine auf der Instanz aufbauende deklarierte Art kommt zuerst, also über den `*`-Blöcken.

## Eine Beziehung

| Schritt | Was wirkt                                                                                                                                    |
| ------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| 1       | Das Design                                                                                                                                   |
| 2       | `relationship`-Blöcke                                                                                                                        |
| 3       | Die Zeichnung ihrer [Beziehungsart](relationship-kinds.md), in der Notation der Ansicht, wenn sie eine hat                                   |
| 4       | Das Aussehen der Schnittstelle, an der sie endet (siehe [Bereitgestellte und benötigte Schnittstellen](provided-and-required-interfaces.md)) |
| 5       | Die eigenen Schlüssel einer deklarierten Art                                                                                                 |
| 6       | Art-Blöcke                                                                                                                                   |
| 7       | Die Tag-Regeln des Designs                                                                                                                   |
| 8       | Tag-Blöcke                                                                                                                                   |
| 9       | Blöcke für eine Art mit Tag                                                                                                                  |
| 10      | Blöcke, die die Linie nennen                                                                                                                 |

Schritt 3 liegt über Schritt 2; ein Block für alle Linien lässt das Dreieck einer Vererbung also in Ruhe.

## Wo die Regeln eines Designs stehen

Ein Design ist die unterste Schicht im Aussehen einer Zeichnung. Es liegt unter dem Aussehen einer Art, ob das einer deklarierten Art oder die Farben einer Bibliotheksart, und unter den eigenen `style`-Blöcken des Dokuments. Nur seine Tag-Regeln, außer der für `external`, stehen höher.

- Innerhalb des Designs gelten die Regeln in der Reihenfolge des Dokuments: `*`, Art, Tag, Art mit Tag, und die nähere Art gewinnt.
- Die Regeln eines Designs kommen nach denen des Designs, das es erweitert; von zwei gleich genauen gewinnt also seine eigene.
- `fill`, `stroke` und `fontColor` eines Designs sind die Farben des Elements, die jeder `style`-Block und jedes Aussehen einer Art ersetzt. Für seine Tag-Regeln gilt das nicht.
- Eine Beschriftung außerhalb ihrer Form, auf der Zeichenfläche, hat die Farbe `labelText`, außer wenn das Dokument `fontColor` setzt. Das betrifft die Beschriftung einer Strichfigur, die eines Akteurs und die unter einem Symbol.

### Die Tag-Regeln eines Designs

Die Tag-Regeln eines Designs, außer der für `external`, gelten beim Schritt der Tags in der Reihenfolge des Dokuments: in Schritt 5 für ein Element und in Schritt 7 für eine Linie.

| Sie stehen | Wem                                                                                                              |
| ---------- | ---------------------------------------------------------------------------------------------------------------- |
| Über       | Dem Aussehen einer Art, auch den eigenen Farben einer Bibliotheksart, und den `*`- und Art-Blöcken des Dokuments |
| Unter      | Den Tag-Blöcken des Dokuments und den Blöcken, die das Element oder die Linie nennen                             |

`style container { fill … }` verdeckt also keinen blauen Container, und ein eigenes `style tag "blue"` des Dokuments ändert dessen Stil.

- Auch die Regeln des Designs für eine Art mit Tag, etwa `style process tag "blue"`, gelten bei diesem Schritt.
- Untereinander behalten sie die eigene Reihenfolge des Designs; innerhalb des Designs gewinnt also weiterhin die genauere.
- Alle kommen vor den Tag-Blöcken des Dokuments.
- Die übrigen Regeln des Designs, darunter die für `external`, bleiben in der Schicht des Designs, unter jedem Block des Dokuments.

## Unter dem Design `drawio`

In einem Dokument mit dem Design `drawio` sind die Schritte ab den Tag-Blöcken der eigene draw.io-Stil des Elements oder der Linie:

| Ein Element oder eine Linie                               | Wie es gezeichnet wird                                                                                                      |
| --------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------- |
| Mit einem Tag-Block oder einem Block für eine Art mit Tag | Wie in draw.io, mit weißer Füllung und schwarzem Rand, bei allem, was diese Blöcke und die Blöcke mit dem Namen offenlassen |
| Ohne einen solchen                                        | Mit dem Aussehen des Designs, egal was ein Block mit dem Namen ändert                                                       |

Gemeint ist das Design des Dokuments: `theme drawio` in einer Ansicht ändert nur die Farben und Schriften der Ansicht.
