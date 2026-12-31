# Bereitgestellte und benötigte Schnittstellen

UML zeichnet eine Schnittstelle, die ein Element oder ein Port bereitstellt, als Kugel (ein Lollipop) an einer Linie von ihm aus, und eine, die es benötigt, als Buchse (ein Halbkreis). Wo ein Element die Schnittstelle von einem anderen bekommt, zeichnet es eine Kugel in einer Buchse. DiaDraw zeichnet sie nach den Linien zu einem `uml:interface`:

```
import "uml"

model {
  shop = component "Shop" {
    pay = port
  }
  billing = component "Billing" {
    api = port
  }
  ipayment = uml:interface "IPayment"
  billing.api -[uml:provides]-> ipayment   // a ball on Billing's port
  shop.pay -[uml:requires]-> ipayment      // a socket on Shop's port, round that ball
}
```

Um nur ihre Namen im Kasten der Komponente aufzuführen, schreibst du [`provided` und `required`](compartments-and-ends.md#die-schnittstellen-einer-komponente). Um die Linien selbst als solche Listen zu zeichnen, wählst du für die Ansicht eine [Notation](#schnittstellen-als-listen).

## Was gezeichnet wird

| Linien, die an der Schnittstelle enden | Sie wird gezeichnet als    |
| -------------------------------------- | -------------------------- |
| Nur `uml:provides`-Linien              | Eine Kugel                 |
| Nur `uml:requires`-Linien              | Eine Buchse                |
| Beide                                  | Eine Kugel in einer Buchse |

Die Schnittstelle ist in einer Ansicht ein einziges Symbol. Alle, die sie bereitstellen, und alle, die sie benötigen, treffen sich also dort, wie in der gemeinsamen Zeichnung von Kugel und Buchse in UML. Beide Linien sind einfach, und eine benötigende Linie endet an der Buchse.

- Eine Buchse öffnet sich von der Linie weg, die die Schnittstelle benötigt.
- Linien, die von einer Seite kommen, teilen sich eine Buchse. Linien von einer anderen Seite bekommen dort eine eigene.
- Der Name bleibt einfacher Text unter dem Symbol, oder darüber oder daneben, wenn eine Linie von unten kommt.
- Die automatischen Layouts legen eine benötigende Linie von der Schnittstelle aus an. Eine Kugel in einer Buchse steht also zwischen dem Element, das sie bereitstellt, und dem, das sie benötigt.

### Ein Name, der auch geschrieben ist

Eine Komponente kann den Namen einer Schnittstelle, mit der eine Linie sie verbindet, auch [aufführen](compartments-and-ends.md#die-schnittstellen-einer-komponente). Es ist dieselbe Schnittstelle, also wird sie nur einmal gezeichnet:

```
import "uml"

model {
  shop = uml:component "Shop"
    provided "IOrders"    // drawn as the ball below
    provided "IAdmin"     // a row in Shop's box
  orders = uml:interface "IOrders"
  shop -[uml:provides]-> orders
}
```

| In einer Ansicht, die zeichnet                        | Der Name ist                  |
| ----------------------------------------------------- | ----------------------------- |
| Die Schnittstelle und die Linie                       | Die Schnittstelle, ohne Zeile |
| Die Linie als Zeile (`uml:interfacelists`)            | Eine Zeile                    |
| Keins von beiden, weil sie die Schnittstelle weglässt | Eine Zeile                    |

- Eine Linie von einem Port der Komponente zählt als Linie der Komponente. Eine Linie von einer anderen Komponente in ihr zählt nicht.
- `provided` gehört nur zu `uml:provides`-Linien, `required` nur zu `uml:requires`-Linien.

#### Namen ohne Linie

| Der Name in der Liste                                                         | Was geschieht                                                          |
| ----------------------------------------------------------------------------- | ---------------------------------------------------------------------- |
| Keine Schnittstelle hat ihn                                                   | Er ist nur Text                                                        |
| Eine Schnittstelle hat ihn, und keine Linie dieser Sorte verbindet die beiden | Eine Warnung, die die passende Linie zeigt                             |
| Mehrere Schnittstellen haben ihn                                              | Keine Warnung, sobald eine Linie dieser Sorte zu einer von ihnen führt |

Eine Liste in einer [importierten Datei](models-in-several-files.md) wird mit den Schnittstellen verglichen, die diese Datei hat oder importiert.

#### Die Schnittstelle umbenennen

Eine Liste folgt den Linien ihrer eigenen Sorte: `provided` denen von `uml:provides`, `required` denen von `uml:requires`.

| Wo du sie umbenennst | Die Listen, die sie nennen                                                                                                                  |
| -------------------- | ------------------------------------------------------------------------------------------------------------------------------------------- |
| In der App           | Die der Komponenten, die eine solche Linie mit ihr verbindet, ändern sich mit. Einmal Rückgängig stellt den Namen und die Listen wieder her |
| Im Text              | Ändere sie selbst: Keine Warnung findet einen Namen, den keine Schnittstelle mehr hat                                                       |

Eine Liste in einer importierten Datei bleibt, wie sie ist, wenn eine Schnittstelle der importierenden Datei einen anderen Namen bekommt. Ändere sie in ihrer eigenen Datei.

### Eine als Kasten gezeichnete Schnittstelle

Eine Schnittstelle mit Attributen oder Operationen ist stattdessen ein Kasten, der sie enthält. Eine mit einem anderen `shape` wird in dieser Form gezeichnet. Die Linien zu beiden werden so gezeichnet, wie UML sie zu einem Kasten zeichnet:

| Linie                      | Gezeichnet als                                          |
| -------------------------- | ------------------------------------------------------- |
| Eine bereitstellende Linie | Eine Realisierung: gestrichelt, mit leerem Dreieck      |
| Eine benötigende Linie     | Eine Abhängigkeit: gestrichelt, mit offener Pfeilspitze |

### Das Aussehen ändern

Dieses Aussehen geht vor den Linienarten der Bibliothek uml, aber nach den eigenen Schlüsseln einer deklarierten Art und den Stilblöcken. `kind uses = uml:requires { dashed true }`, `style relationship uml:requires { … }` und der eigene Block einer Linie ändern es also weiterhin.

### Eine Linie, die anderswo endet

Eine `uml:provides`- oder `uml:requires`-Linie, die nicht an einer Schnittstelle endet, ergibt eine Warnung: Sie hat keine Kugel oder Buchse, an der sie enden könnte. Eine Schnittstelle ist die Art der Bibliothek oder eine darauf deklarierte Art, und eine Linie ist keine.

### Im SVG

Die Kugel gehört zur Schnittstelle, ebenso eine Buchse für sich allein. Eine Buchse um eine Kugel gehört zur benötigenden Linie (Klasse `dd-socket`, in der Gruppe der Linie), also wählt ein Klick darauf die Linie aus.

## Schnittstellen als Listen

UML zeichnet die Schnittstellen einer Komponente auch als zwei Listen in ihrem Kasten. `notation uml:interfacelists` zeichnet eine Ansicht so, aus denselben Linien:

```
import "uml"

model {
  shop = uml:component "Shop"
  billing = uml:component "Billing"
  ipayment = uml:interface "IPayment"
  billing -[uml:provides]-> ipayment
  shop -[uml:requires]-> ipayment
}

view lists {
  include *
  notation uml:interfacelists   // Billing lists IPayment as provided, Shop as required
}
```

Die Schnittstelle und ihre Linien werden nicht gezeichnet. Jede Komponente hat eine Zeile mit dem Namen der Schnittstelle, unter „provided interfaces“ oder „required interfaces“. [In der Komponente geschriebene](compartments-and-ends.md#die-schnittstellen-einer-komponente) Namen stehen zuerst, und jeder Name steht nur einmal da.

### Eine Schnittstelle, die gezeichnet bleibt

Eine Schnittstelle behält ihre Kugel oder Buchse mit allen ihren Linien, wenn eine Zeile etwas weglassen würde:

| Was                       | Behält die Kugel oder Buchse, wenn                                                                                                                                                                          |
| ------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Die Schnittstelle         | Sie Attribute, Operationen, einen Klassifikator, einen Tag oder einen eigenen Stilblock hat oder wenn eine Notiz, ein Rahmen oder ein Pfeil der Ansicht sie nennt                                           |
| Wo sie liegt              | Sie in einem Paket oder einer Gruppe der Ansicht liegt, in der keine Komponente ist, die sie aufführt                                                                                                       |
| Was ihre Linien verbinden | Etwas anderes als eine `uml:component` (oder eine darauf aufbauende Art) sie bereitstellt oder benötigt, etwa ein Port oder eine Klasse, oder eine andere Linie an ihr endet oder beginnt                   |
| Eine Linie zu ihr         | Die Linie eine Beschriftung, einen Klassifikator, einen Tag, einen Stil, eine Endangabe oder eine Notiz hat, als Konnektor gezeichnet wird oder für etwas in der Komponente steht, das die Ansicht weglässt |
| Die Komponente            | Sie andere Elemente enthält und in einer Form gezeichnet wird, die [keinen Platz für die Listen](compartments-and-ends.md#mit-kindern-in-der-ansicht) hat, etwa als `frame`                                 |

Eine Schnittstelle, an der keine Linie endet, wird wie in jeder Ansicht als Kugel gezeichnet.

### In einer solchen Ansicht arbeiten

- Ein Hinweis, der eine aufgeführte Schnittstelle nennt (`pin ipayment at 200, 0`), hat nichts zu platzieren. Er bleibt im Text für den Fall, dass die Notation wieder wegfällt.
- **Add provided interface** und **Add required interface** an einer Komponente fügen eine Zeile hinzu. Die neue Schnittstelle erscheint in den Eigenschaften, damit du ihr einen Namen gibst.
- Der draw.io-Export schreibt die Ansicht mit Kugeln und Buchsen und weist in einer Meldung darauf hin.

## Auf der Zeichenfläche

| Eine Linie zwischen einer Schnittstelle und                                                                                                  | Wird geschrieben als                       |
| -------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------ |
| Einem Port oder einer Klasse, einer Komponente, einem Teil, einem Knoten, einem Gerät, einer Ausführungsumgebung oder einem Artefakt aus uml | `-[uml:provides]->` von diesem Element aus |
| Allem anderen                                                                                                                                | Eine einfache Linie                        |

**Diagram ▸ Add provided interface** und **Add required interface** schreiben eine Schnittstelle und ihre Linie, und **Switch interface** wechselt die Linie zwischen den beiden Arten. In VS Code sind das die Befehle **DiaDraw: Add Provided Interface**, **DiaDraw: Add Required Interface** und **DiaDraw: Switch Provided / Required**.

### Eine Schnittstelle auf einer anderen ablegen

Eine als Kugel oder Buchse gezeichnete Schnittstelle, die du auf eine andere ziehst, wird in einer einzigen Änderung mit ihr verbunden:

1. Die Linien, die die gezogene Schnittstelle bereitstellen oder benötigen, gehen auf die andere über. Dazu gehören auch Linien einer deklarierten Art wie `kind uses = uml:requires`.
2. Eine Komponente, die auch den Namen der gezogenen Schnittstelle aufführt, führt stattdessen den der anderen auf.
3. Eine Linie, die eine schon vorhandene Wort für Wort wiederholt, ohne Namen und ohne etwas daran, fällt weg.
4. Auch die gezogene Schnittstelle fällt weg, es sei denn, etwas anderes nennt sie noch oder sie sagt mehr als ihren Namen.

Sie bleibt zum Beispiel, wenn sie eine Beschreibung, Tags, einen Stilblock, eine Notiz oder einen Hinweis neben sich oder eine Linie anderer Art hat oder wenn eine andere Ansicht sie mit Namen einschließt.

- Durch Ziehen lassen sie sich nicht wieder trennen.
- Zwei Schnittstellen, die die Ansicht als Kugeln (beide nur bereitgestellt) oder als Buchsen (beide nur benötigt) zeichnet, werden nicht verbunden, denn das würde nichts zusammenbringen. Stattdessen verschiebt das Ablegen die Schnittstelle.
- Mehrere Elemente können weiterhin eine Schnittstelle bereitstellen oder benötigen, im Text geschrieben oder durch Ziehen eines Linienendes.

## draw.io

### Was der Import liest

Der draw.io-Import liest die Kugel (`lollipop`), die Buchse (`requiredInterface`) und die Kugel in einer Buchse (`providedRequiredInterface`) von draw.io als `uml:interface`.

| Eine einfache Linie verbindet ein Element und | Die Linie wird gelesen als                                                                                                                                                     |
| --------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Eine Kugel                                    | `uml:provides`                                                                                                                                                                 |
| Eine Buchse                                   | `uml:requires`                                                                                                                                                                 |
| Eine Kugel in einer Buchse                    | `uml:provides` von der Seite der Kugel aus und `uml:requires` von der Seite der Buchse oder gerade gegenüber, je nachdem, wie `direction` und Spiegelungen der Form sie drehen |

Eine Linie, die Pfeilspitzen hat, gestrichelt ist oder ein «keyword» trägt, sagt dadurch, was sie ist. In jedem Fall geht die Linie vom Element aus. Eine Buchse allein, gezeichnet in der Hälfte des Kastens um die Kugel, zu der sie gehört, wird als dieser ganze Kasten angeheftet.

Eine Linie kann das Zeichen auch selbst tragen, eine Buchse (`halfCircle`) oder eine leere Kugel (`oval`) an ihrem Ende:

| Die Linie endet an                          | Als was das Zeichen gelesen wird                                                                                                     |
| ------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------ |
| Einer Schnittstelle                         | `uml:requires` oder `uml:provides`. An einer Kugel- oder Buchsenform sagt das Zeichen nur das und bleibt nicht im Aussehen der Linie |
| Etwas anderem, etwa einer einfachen Ellipse | Als nichts: Das Zeichen bleibt das Aussehen der Linie                                                                                |

Auf einer UML-Seite mit einer Komponente kann ein kleiner Kreis (höchstens 20 × 20) eine von Hand gezeichnete Schnittstelle sein, so wie die Komponentenvorlagen von draw.io sie zeichnen. Er ist eine, wenn eine Linie mit einem solchen Zeichen an ihm endet oder wenn er gefärbt ist und eine einfache durchgezogene Linie an ihm endet.

Auch ein solcher Kreis ist ein `uml:interface`, und eine einfache Linie zu ihm ist `uml:provides`.

### Was der Export schreibt

| Eine Schnittstelle, gezeichnet als | Wird wieder zu              |
| ---------------------------------- | --------------------------- |
| Eine Kugel                         | `lollipop`, ohne Stiel      |
| Eine Buchse                        | `requiredInterface`         |
| Eine Kugel in einer Buchse         | `providedRequiredInterface` |

Eine Buchse und eine Kugel in einer Buchse werden zu der Seite gedreht, die die meisten ihrer Linien angeben, denn die Buchsen von draw.io öffnen sich nur in eine Richtung.

Die Linien der Schnittstelle sind einfach, außer einer Linie, die sich allein anhand der Form nicht als ihre Art zurücklesen ließe: eine mit einem «keyword» oder eine zu einer Kugel in einer Buchse von einer Seite, die als die andere Art gelesen wird. Eine solche Linie endet in der Buchse (`halfCircle`) oder der leeren Kugel (`oval`) von draw.io, die es sagt.

Eine Schnittstelle, die aus einem von Hand gezeichneten Kreis gelesen wurde und ihre draw.io-Eigenschaften behalten hat, wird wieder zu diesem Kreis, und ihre Linien bekommen die Enden, die dort die Kugel und die Buchse zeichnen.

## Mermaid und PlantUML

| In einer Mermaid- oder PlantUML-Datei                                            | Was daraus wird                                 |
| -------------------------------------------------------------------------------- | ----------------------------------------------- |
| Der Lollipop einer Klasse: `Pay ()-- Shop` oder `Shop --() Pay`                  | Eine Schnittstelle, die die Klasse bereitstellt |
| Der Halbkreis von PlantUML an einer Klasse: `Pay ))-- Shop` oder `Shop --(( Pay` | Eine Schnittstelle, die die Klasse benötigt     |

PlantUML zeichnet jeden Lollipop als eigenes Symbol. Hier ist ein Name eine Schnittstelle, und eine als `interface` deklarierte Klasse, die ein Lollipop nennt, ist diese Schnittstelle.

In einem PlantUML-Komponentendiagramm ist eine Schnittstelle `() Pay` oder `interface Pay`, was gleich gezeichnet wird. Eine Linie zwischen einem Element und einer Schnittstelle wird so gelesen:

| Die Linie                                                                    | Was daraus wird                             |
| ---------------------------------------------------------------------------- | ------------------------------------------- |
| Einfach                                                                      | Das Element stellt die Schnittstelle bereit |
| Endet an der Schnittstelle in einer Buchse, `[Shop] -( Pay`                  | Das Element benötigt sie                    |
| Eine gestrichelte Verwendung in Richtung der Schnittstelle, `[Shop] ..> Pay` | Das Element benötigt sie                    |

Die Linie geht vom Element aus, und eine Komponente `[Shop]` ist dann eine `uml:component`. Eine Buchse an jeder anderen Linie oder an einer mit Multiplizitäten wird gemeldet und weggelassen.
