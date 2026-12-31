# Was die eingebauten Bibliotheken zeichnen

Die Arten der eingebauten Bibliotheken bringen ihre Zeichnung mit:

```
import "uml"

model {
  begin = uml:initial
  open = uml:state "Open"
  done = uml:final
  begin -> open
  open -> done
}
```

`begin` ist ein Punkt, `open` ein abgerundeter Kasten und `done` ein Ring. [Arten der eingebauten Bibliotheken](built-in-library-kinds.md) führt die Arten auf.

## UML

| Art                                                         | Gezeichnet als                                                                                                                                                                |
| ----------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Eine Klasse oder ein Objekt                                 | Ein Kasten mit den Abschnitten, die seine Art deklariert (siehe [Abschnitte](compartments-and-ends.md)). Der Name eines Objekts ist unterstrichen                             |
| Ein Datentyp, eine Aufzählung, ein Signal und ein Stereotyp | Ebenfalls ein solcher Kasten, mit dem Schlüsselwort darüber («dataType»)                                                                                                      |
| `uml:initial` und `uml:junction`                            | Punkte, gefüllt in der Textfarbe des Designs                                                                                                                                  |
| `uml:fork` und `uml:join`                                   | Balken, gefüllt in der Textfarbe des Designs                                                                                                                                  |
| `uml:final`                                                 | Ein Ring                                                                                                                                                                      |
| `uml:interface`                                             | Eine Kugel, eine Buchse oder eine Kugel in einer Buchse mit ihrem einfachen Namen (siehe [Bereitgestellte und benötigte Schnittstellen](provided-and-required-interfaces.md)) |
| Historienzustände                                           | Kreise mit H oder H\*                                                                                                                                                         |
| Ein Austrittspunkt und ein Ablaufende                       | Durchkreuzte Kreise                                                                                                                                                           |
| `uml:terminate`                                             | Ein Kreuz                                                                                                                                                                     |
| Ein Zeitereignis                                            | Eine Sanduhr                                                                                                                                                                  |
| Eingabe- und Ausgabepins sowie Ein- und Austrittspunkte     | [Ports](ports-and-groups.md) der Aktion oder des Zustands, zu dem sie gehören                                                                                                 |
| Ein Aktivitätsbereich                                       | Eine Bahn (Swimlane) mit ihrem Namen oben                                                                                                                                     |

| Art                                                      | Gezeichnet mit       |
| -------------------------------------------------------- | -------------------- |
| Eine Aktion zum Senden eines Signals                     | Einer Spitze         |
| Eine Aktion zum Empfangen eines Ereignisses              | Einer Kerbe          |
| Eine Aktion zum Aufruf eines Verhaltens                  | Einem Rechen         |
| Eine Komponente und ein Artefakt                         | Ihrem Symbol         |
| Geräte, Ausführungsumgebungen und Einsatzspezifikationen | Ihrem Schlüsselwort  |
| Eine n-äre Assoziation                                   | Ihrem Namen darunter |

Ein `uml:comment` ist eine Notiz, die zum Modell gehört und durch `-[uml:annotates]->` mit dem verbunden ist, was sie erklärt. Das `note` einer Ansicht ist eine Anmerkung zu einem einzelnen Bild.

### UML-Arten, die andere enthalten

Ein Element einer UML-Art, die andere enthält, wird mit der Zeichnung seiner Art gezeichnet:

| Art                                        | Gezeichnet als                                          |
| ------------------------------------------ | ------------------------------------------------------- |
| Ein Paket                                  | Ein Ordner mit dem Namen im Reiter                      |
| Ein Knoten                                 | Ein dreidimensionaler Kasten                            |
| Ein Zustand                                | Ein abgerundeter Kasten mit einer Linie unter dem Namen |
| Eine Aktivität                             | Ein abgerundeter Kasten                                 |
| Ein Unterbrechungs- oder Expansionsbereich | Ein gestrichelter abgerundeter Kasten                   |

Eine solche Zeichnung jeder UML-Art, die andere enthält, ist ungefüllt, damit ihr Inhalt zu sehen ist:

- Der Reiter eines Pakets nimmt `fill` an. Sein `bodyFill` färbt den Rest unter dem Reiter, wie das Innere eines Rahmens.
- Eine Zeichnung ohne Reiter (der Kasten eines Knotens, der abgerundete Kasten eines Zustands samt Name) besteht ganz aus diesem Rest, ihr `bodyFill` färbt sie also vollständig.
- Auch das Feld [eines Abschnitts in der Ecke](compartments-and-ends.md#mit-kindern-in-der-ansicht) nimmt `fill` an.

Ein Element, das nichts enthält, wird mit seinem `fill` gefüllt gezeichnet, und sein `bodyFill` bewirkt nichts, bis es etwas enthält.

## Flussdiagramme

Jede Art der Flussdiagramme zeichnet ihr Symbol:

| Art           | Gezeichnet als                                                                |
| ------------- | ----------------------------------------------------------------------------- |
| `fc:tape`     | Eine Bandspule                                                                |
| `fc:parallel` | Zwei Balken ohne Namen                                                        |
| `fc:comment`  | Ihr Text neben einer Klammer                                                  |
| `fc:loop`     | Eine Schleife um die Schritte, die sie wiederholt, mit Anfangs- und Endgrenze |

Die Kinder von `fc:predefined` sind seine Definition und werden nur in einer Ansicht davon gezeichnet. Eine Linie, die du auf der Zeichenfläche zu einem `fc:comment` ziehst, wird als `-[fc:annotates]->` von ihm aus geschrieben.

Eine Linienart der Flussdiagramme zeichnet ihr Zeichen: `-[fc:link]->` einen Zickzack und `-[fc:transport]->` eine doppelte Pfeilspitze.

## ER

Die Entität der Bibliothek `er` ist eine Tabelle ihrer Attribute. Ihre Linienarten (`-[er:relates]->`, `-[er:participates]->`, `-[er:subtype]->`) zeichnen die Multiplizität eines Endes als Krähenfuß statt als Text (siehe [Die Bibliothek er](../libraries/er.md)).

## BPMN

Die BPMN-Notation wird aus der Art eines Elements und den Fakten gezeichnet, die es angibt ([Die Bibliothek bpmn](../libraries/bpmn.md) führt die Fakten auf):

| Was gezeichnet wird                         | Was es bestimmt                                                               |
| ------------------------------------------- | ----------------------------------------------------------------------------- |
| Der Ring eines Ereignisses                  | Seine Art und `interrupting`                                                  |
| Das Zeichen in einem Ereignis               | `trigger`. Es ist bei einem sendenden Ereignis oder einem Endereignis gefüllt |
| Das Symbol einer Aufgabe                    | Ihre Art                                                                      |
| Die Zeichen am unteren Rand einer Aktivität | `loop` und `compensation`                                                     |
| Die Bänder einer Choreografie               | Ihre Fakten `party` und `initiator`                                           |

Das Band der ersten Partei liegt oben und das der zweiten unten; so lesen und schreiben Import und Export von BPMN sie.

Ein Pool ist eine Bahn (Swimlane) mit seinem Namen an der linken Seite, ebenso eine Lane in einer Ansicht, die nach rechts läuft. In einer Ansicht, die nach unten läuft, steht der Name einer Lane oben.

Ein exklusives Gateway zeichnet sein X, außer wenn sein Stil `gatewayMarker false` sagt.

```
import "bpmn"

model {
  review = bpmn:usertask "Review" loop parallel
  late = bpmn:boundary "2 days" on review trigger timer interrupting false
  ok = bpmn:exclusive "Approved?"
  review -> ok
}
```

## Arten mit eigener Größe

Einige Arten haben auch eine eigene Größe, die eine `size`-Zeile der Ansicht ersetzt:

| Art                            | Größe                                             |
| ------------------------------ | ------------------------------------------------- |
| Ein Lollipop                   | 24 × 24                                           |
| Ein Akteur                     | 48 × 64                                           |
| Ein Endknoten                  | 32 × 32                                           |
| Ein Startknoten                | Ein Punkt von 28 × 28, wie jeder Kreis ohne Namen |
| Historienzustände              | 28 × 28                                           |
| `uml:decision` und `uml:merge` | 40 × 40                                           |
| Ein Pin                        | 12 × 12                                           |
| Ein Ein- oder Austrittspunkt   | 16 × 16                                           |

## Arten, die keinen Namen zeichnen

Diese zeichnen keinen Namen, solange sie keinen bekommen: ein Startknoten, ein Endknoten, eine Gabelung, eine Vereinigung, eine Kreuzung, ein `uml:decision`, ein `uml:merge`, ein Historienzustand, ein Terminator, ein Ablaufende und ein Expansionsknoten.

`begin = uml:initial` ist ein Punkt, `begin = uml:initial "Start"` ein Punkt mit dem Namen Start.
