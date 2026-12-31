# Ports

Ein Port ist ein Punkt am Rand eines Elements, an dem Linien enden. Er ist ein Kind der eingebauten Art `port`, deklariert im Rumpf des Elements, an dem er sitzt:

```
model {
  api = component "API" {
    http = port
    admin = port "Admin"
  }
  client = container
  client -> api.http "calls"
}
style api.http { side north }
```

Zwei Kapitel führen das weiter. [Bereitgestellte und benötigte Schnittstellen](provided-and-required-interfaces.md) behandelt die Kugeln und Buchsen von UML, [Zugehörigkeit zu Gruppen](belonging-to-groups.md) behandelt `in` für Lanes und andere Gruppen.

## Ein Port ist ein Element

- `api.http` bezeichnet den Port wie jedes andere Kind: als Linienende, in einem Selektor, einem Stilblock oder einem Hinweis.
- Als Element hat ein Port die Angaben eines Elements: einen `classifier` für seinen Typ, Tags, eine Beschreibung.
- Ein Port außerhalb eines Elements oder mit eigenen Kindern ist ein Fehler.
- Sein Besitzer bleibt ein Kasten: Ports machen ihn nicht zum [Container](containers.md).

## Wie er gezeichnet wird

Ein Port wird als kleines Quadrat auf dem Rand seines Besitzers gezeichnet, mit seinem Namen außen daneben.

| Geschrieben                         | Was gezeichnet wird                                                          |
| ----------------------------------- | ---------------------------------------------------------------------------- |
| `style api.http { labelAt inside }` | Der Name innerhalb des Besitzers, neben dem Port. `outside` ist der Standard |
| Ein Port mit der Beschriftung `""`  | Kein Text daneben, denn UML erlaubt einen Port ohne Namen                    |

Steht der Name innen, wächst ein Besitzer ohne geschriebene Größe, um ihm Platz zu machen; gemessen wird der Name in der Standardschriftgröße des Designs.

## In einer Ansicht

| Die Ansicht                                                               | Was gezeichnet wird                                                                                  |
| ------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------- |
| Zeichnet den Besitzer                                                     | Auch seine Ports, außer sie schließt sie aus: `exclude api.http` oder für alle `exclude port`        |
| Nennt einen Port: `include api.http`, `include port`                      | Mit ihm auch den Besitzer des Ports                                                                  |
| Schließt den Besitzer aus oder zeichnet ihn nur als Umriss eines Nachbarn | Den Port nicht. Eine Linie zu ihm geht wie bei jedem Kind zu einem Element, das die Ansicht zeichnet |

In einer Sequenz ist ein Port nur dann eine Lebenslinie, wenn ein Schritt ihn nennt. Nennt ihn nur die Ansicht, steht er für die seines Besitzers.

## Wo ein Port sitzt

Wo er sitzt, ist eine Frage der Darstellung, also ein Stilschlüssel. `side` (`north`, `south`, `east` oder `west`) setzt den Port auf diese Seite, und Linien zu ihm gehen dort ab und kommen dort an. Ein anderes Wort ergibt eine Warnung.

Ohne `side` sitzt ein Port auf der Seite, auf der seine erste Linie auf den Besitzer trifft, oder auf der Westseite, wenn er keine Linie hat.

- Ports auf einer Seite behalten die Reihenfolge ihrer Deklaration: Der erste ist oben und unten der linke, links und rechts der oberste.
- Ports auf einer Seite halten Abstand voneinander.
- `order` führt Kästen auf, keine Ports.
- Ein Port mit mehr Linien, als im Abstand von 2 px an ihn passen, wächst entlang seiner Seite, außer seine Größe ist geschrieben: `size` oder `pin … at … size` ([Routen](routes.md#ein-bündel-das-für-die-seite-zu-breit-ist)).

### Ports und das Layout

Der Fluss ist die `direction` der Ansicht oder des Containers, in dem der Besitzer des Ports angeordnet wird.

| Eine Linie                                                                                                          | Was das geschichtete Layout tut                                                                    |
| ------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------- |
| Verlässt ihren Port auf der Seite, auf der der Fluss hinausläuft, oder erreicht ihn auf der, auf der er hereinläuft | Setzt die Elemente, zu denen solche Linien führen, möglichst in dieselbe Reihenfolge wie die Ports |
| Ist an einem Port auf einer anderen Seite                                                                           | Führt die Linie danach. Sie ordnet die Elemente nicht, zu denen sie führt                          |

In einer fixed-Ansicht behalten die Ports ihre Reihenfolge, auch wenn sich dadurch zwei Linien kreuzen; mit einem `pin` am Port änderst du sie.

### Einen Port anheften

`pin api.http at X, Y` verschiebt den Port, und das Ziehen auf der Zeichenfläche schreibt eine solche Zeile. Der Punkt zählt von der linken oberen Ecke von `api` aus.

- Mit `side` bewegt sich der Port entlang dieser Seite zum nächstgelegenen Punkt.
- Ohne diesen Schlüssel bewegt er sich zum nächstgelegenen Punkt am Rand seines Besitzers.
- Die anderen Ports behalten um ihn herum ihre Reihenfolge.

## Portarten

Auch eine Art auf der Grundlage von `port` ergibt Ports: `kind socket = port { … }`, deren Aussehen `labelAt inside` für alle ihre Ports sagen kann, oder eine darauf aufbauende Bibliotheksart. Die Pins der Bibliothek `uml` (`uml:inputpin`, `uml:outputpin`) sowie `uml:entrypoint` und `uml:exitpoint` sind solche Arten, also bleibt eine Aktion mit Pins der Kasten, der sie ist:

```
import "uml"

model {
  ship = uml:action "Ship order" {
    order = uml:inputpin "order"
    parcel = uml:outputpin "parcel"
  }
}
```

Jeder behält das Symbol, das ihm seine Art gibt (das Quadrat eines Pins, den Kreis eines Eintrittspunkts), mit seinem Namen dort, wo der eines Ports steht.

### Eine andere Form und die Größe

Ein Port, dem das Dokument ein anderes `shape` gibt, in einem Stilblock oder in einer Art auf der Grundlage von `port`, wird in dieser Form gezeichnet, in der Größe des Ports oder der seiner Art und ebenfalls mit dem Namen dort, wo der eines Ports steht.

- Die Form ändert, wie der Port aussieht, nicht, wie groß er ist. Größer wird er mit `size api.http 20, 20` in einer Ansicht.
- Eine Bibliotheksart auf der Grundlage von `port` ohne Größe enthält ihren Namen, wie [Wie eine Art gezeichnet wird](../libraries/kind-looks.md#größe) erklärt.

Die Schlüssel, die die Beschriftung einer Form platzieren (`labelPosition`, `verticalAlign`, `spacingLeft`, …), verschieben keinen Portnamen. In einem Aussehen, das einen Port oder eine Portart nennt, ergeben sie eine Warnung.

## Die entfernte Angabe

Die Angabe `port http north`, die ein Port als Kind ersetzt, ist ein Fehler. Er zeigt das Kind, das du schreibst, `http = port`, und den Stilblock für seine Seite.

## Was die Importe schreiben

| In der Datei                                                                                                         | Was der Import schreibt                                                                                         |
| -------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------- |
| PlantUML: `port`, `portin` und `portout` in einer Komponente                                                         | Die Ports der Komponente                                                                                        |
| draw.io: ein Pin oder ein Eintritts- oder Austrittspunkt am Rand einer Form                                          | Einen Port dieser Form                                                                                          |
| draw.io: ein Pin oder ein Eintritts- oder Austrittspunkt, der an keinem Formrand liegt oder selbst eine Form enthält | Eine einfache Form, mit einer Meldung im Importbericht                                                          |
| draw.io: ein kleines leeres Quadrat (höchstens 20 × 20) am Rand einer Form                                           | Den Port dieser Form, auf einer UML-Seite, die eine Komponente hat und keine Zustands- oder Aktivitätsseite ist |
| draw.io: ein Quadrat mit einem Namen darin, auf einer solchen Seite                                                  | Einen Port nur am Rand einer Komponente oder eines Kastens mit der Überschrift «component»                      |
| draw.io: jedes andere Quadrat                                                                                        | Eine einfache Form, ohne Meldung                                                                                |
