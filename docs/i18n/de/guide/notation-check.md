# Die Notation einer Ansicht prüfen

Ein Diagramm liest sich am besten, wenn alles darauf eine Notation spricht: die Personen, Systeme und Container von C4, die Klassen von UML und ihre Linien oder die Schritte eines Flussdiagramms. Manchmal ist eine Form aus einer anderen Notation genau das, was du willst, und manchmal rutscht versehentlich eine hinein.

Die Notationsprüfung findet sie, und du entscheidest. Sie ist aus, bis du sie einschaltest.

```diadraw example
import "uml"

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
  }
  order = uml:class "Order"
}

view context {
  include *
}
```

Hier warnt die Prüfung vor `order`, einer UML-Klasse in einer Ansicht mit C4-Arten:

```text
"order" is of kind uml:class, but view "context" draws mostly c4 kinds (3 of 4 counted elements)
```

## Einschalten

| Wo                                              | Wie                                                                                     |
| ----------------------------------------------- | --------------------------------------------------------------------------------------- |
| In der Web-App und der Desktop-App, einmalig    | Wähle **Edit ▸ Check notation**                                                         |
| In der Web-App und der Desktop-App, beim Tippen | Setze ein Häkchen bei **Check notation** im Menü **⋯** neben der Überschrift **Source** |
| In VS Code                                      | Schalte die Einstellung `diadraw.checkNotation` ein                                     |
| Auf der Befehlszeile                            | Führe `diadraw check --lint file.draw` aus                                              |
| Mit einem KI-Agenten                            | Übergib `lint: true` an das Werkzeug `check` des [MCP-Servers](agents.md)               |

**Edit ▸ Check notation** prüft das Diagramm einmal. Eine Meldung unten auf der Zeichenfläche zählt die Probleme des Diagramms auf, darunter die der Notation, oder sagt **No problems**.

Das Häkchen hält die Prüfung beim Tippen eingeschaltet, und die App merkt es sich für jedes Diagramm.

## Wo die Warnungen erscheinen

| Wo                                                             | Was du siehst                                                                  |
| -------------------------------------------------------------- | ------------------------------------------------------------------------------ |
| Im Text, in der App mit gesetztem Häkchen                      | Eine Wellenlinie. Zeig darauf, um die Warnung zu lesen                         |
| In der [Statuszeile](panels.md#die-statuszeile-unter-dem-text) | Die Anzahl, etwa `1 warning`. Klicke darauf, um zum ersten Problem zu springen |
| In VS Code                                                     | Die Warnung neben den übrigen Problemen des Textes                             |
| Auf der Befehlszeile                                           | `file.draw:8:11: warning:` und die Meldung, eine Zeile für jede                |

Eine Warnung ist nur ein Rat. Das Diagramm wird genauso gezeichnet, und `diadraw check --lint` gelingt trotzdem.

## Wovor sie warnt

Für jede Ansicht ermittelt die Prüfung deren Notation: die Bibliothek, aus der die meisten Kästen stammen. Dann warnt sie vor dem, was aus einer anderen Bibliothek kommt.

| Sie meldet                                                        | Zum Beispiel                                          | Unterstrichen ist    |
| ----------------------------------------------------------------- | ----------------------------------------------------- | -------------------- |
| Ein Element einer Art aus einer anderen Bibliothek                | Eine `uml:class` in einer Ansicht mit Containern      | Die Art des Elements |
| Eine Linie einer Art aus einer anderen Bibliothek                 | `web -[uml:inherits]-> api` zwischen zwei Containern  | Der Pfeil der Linie  |
| Ein Element, das als Form einer anderen Bibliothek gezeichnet ist | `style order { shape c4:person }` an einer UML-Klasse | Der Eintrag `shape`  |

Eine Linie wird dort geprüft, wo die Ansicht sie zeichnet: zwischen ihren beiden Enden oder zwischen den Kästen, die diese enthalten. Eine Form, die eine von dir deklarierte Art nennt, wird geprüft wie die eines Stilblocks.

Jede Warnung nennt alle Ansichten, in die das Element oder die Linie nicht passt:

```text
"order" is of kind uml:class, but views "context" and "containers" draw mostly c4 kinds
```

## Wie die Notation einer Ansicht bestimmt wird

Die Prüfung zählt die Kästen, die eine Ansicht zeichnet, nach der Bibliothek ihrer Arten und nimmt die Bibliothek mit den meisten.

| Art eines Kastens                                                           | Zählt als                                             |
| --------------------------------------------------------------------------- | ----------------------------------------------------- |
| Eine aus einer Bibliothek, etwa `uml:class`, `er:entity` oder `bpmn:task`   | Diese Bibliothek, egal welchen Alias ihr `import` hat |
| `person`, `system`, `container` oder `component`                            | `c4`                                                  |
| Eine von dir deklarierte, etwa `kind service = container { }`               | Das, worauf sie aufbaut, hier `c4`                    |
| `process`, `decision`, `start`, `end`, `group`, `port`, `database`, `queue` | Nichts                                                |
| Eine, die auf `note` aufbaut                                                | Nichts                                                |

Ein Kasten, der als nichts zählt, bleibt außen vor, und seine Art bekommt nie eine Warnung.

Weil die Notation aus dem kommt, was die Ansicht zeichnet, kann ein hinzugefügter oder entfernter Kasten sie ändern. Eine Ansicht mit drei Containern und zwei Klassen warnt vor den Klassen. Eine Klasse mehr ergibt Gleichstand, und bei Gleichstand gibt es keine Warnung.

Die Anweisung [`notation`](../dsl/notations.md) einer Ansicht entscheidet einen Gleichstand zugunsten ihrer Bibliothek. Zwei Entitäten und zwei Klassen in einer Ansicht mit `notation er:chen` ergeben Warnungen vor den Klassen, und die Warnung sagt, dass die Anweisung den Gleichstand entschieden hat.

## Was nicht geprüft wird

| Nicht geprüft                                             | Warum                                                        |
| --------------------------------------------------------- | ------------------------------------------------------------ |
| Ein Sequenzdiagramm                                       | Seine Lebenslinien sind alles, was am Szenario beteiligt ist |
| Der Umriss, den `include **` um einen Nachbarn zeichnet   | Er zeigt nur, wo der Nachbar liegt                           |
| Formen in einem Dokument mit `theme drawio`               | Ein Import aus draw.io behält das Aussehen von draw.io       |
| Eine Form ohne den Alias einer Bibliothek, etwa `ellipse` | Sie gehört zu keiner Notation                                |

Der Nachbar selbst wird gezählt, und in einem Dokument mit `theme drawio` werden die Arten weiterhin gezählt.

Ein Dokument ohne Ansicht wird als die Ansicht geprüft, die es von selbst bekommt. Eine Warnung nennt sie `default`.

## Wenn es Absicht ist

Ist eine Form aus einer anderen Notation genau das, was du willst, lass sie. Schalte die Prüfung aus, wenn du sie nicht mehr brauchst: Nimm das Häkchen weg oder schalte in VS Code die Einstellung aus.
