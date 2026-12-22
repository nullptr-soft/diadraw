# Notizen, Dekorationen und Konnektoren

## Notizen und Dekorationen

Notizen, freier Text, Rahmen und Legenden gehören zu einer Ansicht, nicht zum Modell. Sie erläutern ein Diagramm, ohne Elemente hinzuzufügen. Andere Ansichten desselben Modells bleiben dadurch aufgeräumt.

```
view checkout of shop {
  include *
  layout layered direction right
  text "Checkout, container level" { fontSize 18 bold true }
  note consistency "Orders are eventually consistent" below db
  note "Owned by team Web" left of web
  box pci "PCI scope" around api db
  legend below db
  note "Check the cache TTL"
  note "Draft" at 40, -80 size 160, 60
  note legacy "Legacy: remove in Q3" below db {
    fill "#fee2e2"
    stroke "#dc2626"
  }
}
```

| Objekt                                              | Darstellung und Platzierung                                                            |
| --------------------------------------------------- | -------------------------------------------------------------------------------------- |
| `note [name] "text" [anchor] [{ look }]`            | Haftnotiz; an ein Element angeheftet erhält sie eine gestrichelte Verbindungslinie     |
| `text [name] "text" [anchor] [{ look }]`            | freier Text, Titel oder Bildunterschrift                                               |
| `box [name] ["label"] around a b … [{ look }]`      | gestrichelter, abgerundeter Rahmen um die Kästen der Elemente, Beschriftung oben links |
| `box [name] ["label"] at X, Y size W, H [{ look }]` | Rahmen an festen Koordinaten                                                           |
| `legend [name] [anchor] [{ look }]`                 | ein Schlüssel zu dem, was die Ansicht zeichnet (siehe unten)                           |

Die Verankerung erfolgt `below`, `above`, `left of` oder `right of` relativ zu einem Element der Ansicht oder mit `at X, Y` und optionalem `size W, H`. Ohne Anker werden Texte über dem Diagramm gestapelt, Notizen und Legenden in einer Spalte rechts daneben. Dekorationen werden nach dem Layout platziert und verschieben daher nie Elemente. Würde eine Dekoration einen Knoten, eine Kantenbeschriftung oder eine andere Notiz verdecken, rückt sie weiter von ihrem Bezugselement ab. Notizen brechen bei 200 px um.

- Der Name ist optional und muss innerhalb der Ansicht eindeutig sein. Über ihn können Bearbeitungsvorgänge und Hosts das Objekt ansprechen (im SVG steht er als `data-name`; jede Dekoration hat `data-decoration="<index>"` und die Klasse `dd-decoration dd-note|dd-text|dd-box|dd-legend`).
- Das Aussehen ist ein Block aus `key value`-Einträgen wie in einem Stilblock, in der Zeile der Dekoration oder einer pro Zeile: `fill`, `stroke`, `strokeWidth`, `dashed` (Rahmen sind gestrichelt, außer bei `dashed false`), `dashPattern`, `rounded`, `opacity`, `fontColor`, `fontSize`, `bold`, `italic`, `align`, `verticalAlign`. Jeder andere Schlüssel ergibt eine Warnung und wird weggelassen, da eine Dekoration ihn nicht zeichnet; ein `fontStyle` mit fett oder kursiv ergibt eine Warnung, da eine Dekoration diese als `bold true` und `italic true` schreibt; fett und kursiv werden so gelesen, die übrigen Bits bleiben `fontStyle`. Der Drucker lässt das Aussehen in der Zeile der Dekoration, solange diese höchstens 100 Spalten lang ist, und schreibt ein längeres mit einem Schlüssel pro Zeile. Eine Dekoration ohne eigenes Aussehen bleibt eine Zeile. Das Aussehen aller Notizen zugleich kommt aus dem Design: aus seiner Regel `style note`. Der Block `style note` des Dokuments gestaltet Elemente der Art `note`, nicht diese Notizen.
- `style "…"` an einer Dekoration ist ein Fehler, der den stattdessen zu schreibenden Block zeigt (`text "Title" style "fontSize=18;fontStyle=1"` ergibt `{ fontSize 18 bold true }`), oder, wenn der Block ebenfalls dasteht, der sagt, den String zu löschen. Der gezeigte Block enthält nur die Schlüssel, die eine Dekoration zeichnet, ein `shape=…` im String wird also nicht übernommen; ein String ohne einen davon (`style "shape=hexagon"`) sagt, ihn zu löschen.
- Wird ein Element entfernt, entfallen auch Dekorationen, die daran befestigt sind oder es einrahmen.
- `note`, `text`, `box`, `legend` und `around` sind kontextabhängige Schlüsselwörter: Elemente dürfen weiterhin diese Namen tragen. In einer Liste von Namen ist `legend` immer ein Name (`include api legend db`), da eine Legende ihre eigene Zeile beginnt. Ist der Name einer Dekoration zugleich die ID eines Elements, gibt es eine Warnung: `note customer "VIP"` ist eine freie Notiz namens `customer`, und die Warnung zeigt `note "VIP" below customer`, das sie an das Element hängt. In einem Szenario sind `note "…" over …` und `note "…" left of …` Schritte, keine Dekorationen.

### Legende

Eine Legende ist ein Schlüssel zur Ansicht, gebildet aus dem, was die Ansicht zeichnet, und veraltet daher nie. Sie hat keinen eigenen Text: Unter der Überschrift „Legend“ listet sie, jeweils mit einem Muster, das so gezeichnet ist wie in der Ansicht, im Design der Ansicht und mit den Stilregeln des Dokuments (aber ohne C4-Typzeile, die die Beschriftung daneben nennt):

- jede Elementart, die die Ansicht als Kasten zeichnet (ein Element, das als Begrenzung um seine Kinder gezeichnet wird, zählt nicht), mit ihrer Bibliotheksbeschriftung (`User task`), dem C4-Typ einer eingebauten C4-Art (`Software System`) oder ihrem Namen (`Process`). Eine `c4:instance` wird als das aufgeführt, wovon sie eine Instanz ist, außer die Stilregeln ihrer eigenen Art oder eine an ihr deklarierte Art geben ihr ein eigenes Aussehen oder eine eigene Form: `Container instance`, oder `Container replica` für eine `kind replica = c4:instance`;
- jeden Tag, dem eine Stilregel ein eigenes Aussehen gibt, mit der Art, an der er steht: `Software System (external)`, `Container instance (hot)` (oder `Container (hot) instance`, wenn der Tag an dem steht, wovon sie eine Instanz ist, und `Container (hot) instance (hot)`, wenn an beiden). Ein Element mit einem solchen Tag steht dort und nicht unter seiner einfachen Art, und ein Tag, den keine Regel anders zeichnet, wird nicht aufgeführt;
- jede Linienart (`Inherits`, `Aggregates`) und jeden Linien-Tag mit einem Aussehen (`Relationship (async)`), mit einer einfachen Linie (`Relationship`) daneben, wenn die Ansicht auch eine zeichnet.

Innerhalb jeder dieser Gruppen kommen die Zeilen in der Reihenfolge, in der die Elemente und Linien der Ansicht geschrieben sind. In einer Ansicht eines Szenarios listet sie die Arten der Teilnehmer; die Nachrichten werden noch nicht aufgeführt.

Ihr Aussehen nimmt `fill` (der Hintergrund des Designs, wenn nichts anderes gesagt ist), `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded` und `opacity` für ihren Rahmen sowie `fontColor`, `fontSize` und `italic` für ihren Text; jeder andere Schlüssel ist eine Warnung, und ein `fontStyle` wird nur auf Kursiv gelesen. Ihre Zeilen wachsen mit `fontSize`. Eine `size`, die kleiner als ihre Zeilen ist, schneidet sie nicht ab: Sie laufen über den Rahmen hinaus. Eine an einem Element platzierte Legende hat keine gestrichelte Linie zu ihm und verschwindet mit dem Element, wenn es entfernt wird, wie eine Notiz; ein Name, der zugleich die ID eines Elements ist, erzeugt eine Warnung, die `legend below <element>` zeigt. Ein Wort, mit dem ein Anker (`below`, `above`, `left`, `right`, `at`) oder ein Aussehens-String (`style "…"`) beginnt, ist nie der Name einer Legende; `legend left` ist also ein Anker, dem `of` und Element fehlen.

```
view containers of shop {
  include **
  legend key below db { fontSize 12 }
}
```

## Konnektoren

Eine lange Linie oder eine Linie zu einem Schritt, den eine andere Ansicht zeigt, kann als Konnektoren gezeichnet werden: kleine beschriftete Symbole, die sagen „weiter beim Symbol mit derselben Beschriftung“. Im Modell bleibt die Linie eine Linie; nur diese Ansicht zeichnet sie in zwei Teilen.

```
view main {
  exclude archive
  connector "A" err -> read         // ein Paar Kreise mit der Beschriftung A
  connector "P2" post -> archive    // archive fehlt: ein Seitenverbinder bei post
}
```

- `connector "Beschriftung" Linie` nennt die Linie wie `route`: über ihre Enden, mit `#n` für die n-te Linie dazwischen, oder über den Namen der Beziehung. Die Beschriftung ist Pflicht; sie ist das, was die beiden Konnektoren eines Paares gemeinsam haben.
- Zeigt die Ansicht beide Enden, zeichnet sie ein Paar: eine kurze Linie von der Quelle in einen Kreis und aus einem zweiten Kreis ins Ziel; Beschriftung und Klassifizierer stehen am ersten Teil; jeder Teil zeichnet das Ende, das er berührt (Rolle, Multiplizität, Qualifizierer und Zeichen wie Raute, Pfeilspitze oder Kreuz, ob sie vom Ende, einem Stil oder der Art der Linie kommen), und nichts vom anderen Ende. Am Konnektor wiederholt ein Teil die Pfeilspitze, die die Linie am anderen Ende hat (eine klassische, offene oder gefüllte Block-Spitze), damit die Richtung auch dort zu sehen ist: Der Teil von `a -> b` an der Quelle läuft mit ihr in seinen Kreis, der Teil von `a <-> b` am Ziel verlässt seinen Kreis mit einer. Kein anderes Zeichen steht an einem Konnektor: keine Raute, kein Krähenfuß und nicht UMLs hohles Dreieck. Geprüft wird die Form: Eine Art, die ihre Richtung mit einem anderen Zeichen zeichnet (BPMNs `message` mit hohler Spitze, eine halbe `async`-Spitze), zeigt am Konnektor noch keine Richtung. Zeigt sie nur ein Ende, zeichnet sie dort einen Seitenverbinder: ein nach unten zeigendes Fünfeck, an das die kurze Linie so stößt wie ein Teil des Paars an seinen Kreis.
- Ein Klick auf einen Konnektor wählt die Linie. Wer die Linie entfernt, umbenennt oder neu verbindet, ändert ihre Konnektoren mit, wie ihre `route`.
- Jedes automatische Layout platziert die Konnektoren wie Knoten, jeden im Container und in den Bahnen seines Endes. Ein festes Layout lässt Container und Bahnen, wie sie gezeichnet sind, und setzt jeden Konnektor knapp neben eine Seite seines Endes, aus der Quelle in Richtung der Ansicht, ins Ziel gegen sie und bei einer Linie an einem Port aus dessen Seite; dort kann ein Konnektor außerhalb der Bahn seines Endes liegen.
- SVG gibt den Konnektoren die `data-id` der Linie und die Klasse `dd-edge dd-connector`. Der draw.io-Export schreibt sie als Verweise auf derselben bzw. einer anderen Seite, jeweils mit eigener kurzer Linie.
- Eine Linie zwischen ausgeblendeten Nachfahren wird wie jede Linie zwischen ihren sichtbaren Vorfahren gezeichnet, ebenso ihre Konnektoren.
- Ein Konnektor ist für seine Beschriftung in der Größe des Designs bemessen; ein größeres `fontSize` aus dem Aussehen der Linie wird im Konnektor nur so groß gezeichnet, wie es hineinpasst.
- Eine Beschriftung steht für eine Stelle, an der es weitergeht: Linien mit derselben Beschriftung müssen am selben Element enden, so wie die Ansicht es zeichnet.
- Warnungen: ein zweiter `connector` für dieselbe Linie (der letzte gilt), eine `route` für eine Linie, die als Konnektoren gezeichnet wird, eine leere Beschriftung, eine Beschriftung für Linien, die an verschiedenen Elementen enden, und ein Konnektor, den die Ansicht nicht zeichnen kann (kein Ende in der Ansicht; keine eigene Linie zwischen den Enden, weil beide in einem Element liegen, eines im anderen liegt oder schon eine andere Linie dieselben zwei Elemente verbindet; oder die Ansicht eines Szenarios).
- Eine Linie, die an einer Linie endet, hat kein eigenes Ende für einen Konnektor: Die Ansicht zeichnet sie ganz, mit einer Warnung. Eine Linie oder Verbindung (`on`) zu einer als Konnektoren gezeichneten Linie geht zur Mitte ihrer kurzen Linie an der Quelle, oder am Ziel, wenn nur dieses gezeichnet wird; der draw.io-Export lässt sie dort ebenfalls enden.
- Das ist nicht UMLs Konnektor zwischen Teilen oder Ports; der ist eine Linie der Art `uml:connects`.
- `connector` ist ein kontextabhängiges Schlüsselwort: in einer Liste wie `include api connector db` ist es der Name eines Elements, außer es folgt eine Beschriftung in Anführungszeichen.
