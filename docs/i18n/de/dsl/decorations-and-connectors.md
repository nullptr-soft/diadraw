# Notizen und Dekorationen

Notizen, freier Text, Rahmen, Legenden und die Pfeile dazwischen gehören zu einer Ansicht, nicht zum Modell: Sie erläutern ein Diagramm, ohne ihm Elemente hinzuzufügen, und andere Ansichten desselben Modells bleiben übersichtlich.

```
view checkout of shop {
  include *
  layout direction right
  text "Checkout, container level" { fontSize 18 bold true }
  note consistency "Orders are eventually consistent" below db
  note "Owned by team Web" left of web
  box pci "PCI scope" around api db
  note "Check the cache TTL"
  note "Draft" at 40, -80 size 160, 60
  note "Two people review each change" right of web size 120, 90
  note legacy "Legacy: remove in Q3" below db {
    fill "#fee2e2"
    stroke "#dc2626"
  }
  legend below db
  consistency -> api
}
```

| Eintrag                                             | Was es ist                                                                                                      |
| --------------------------------------------------- | --------------------------------------------------------------------------------------------------------------- |
| `note [name] "text" [anchor] [size] [{ look }]`     | eine Notiz; an ein Element angehängt, bekommt sie eine gestrichelte Linie                                       |
| `text [name] "text" [anchor] [size] [{ look }]`     | freier Text, ein Titel oder eine Erläuterung                                                                    |
| `box [name] ["label"] around a b … [{ look }]`      | ein gestrichelter Rahmen mit runden Ecken um die Kästen der Elemente, die Beschriftung oben links               |
| `box [name] ["label"] at X, Y size W, H [{ look }]` | ein Rahmen an festen Koordinaten                                                                                |
| `legend [name] [anchor] [size] [{ look }]`          | eine Legende zu dem, was die Ansicht zeichnet ([unten](#legende))                                               |
| `[name =] end -> end [{ look }]`                    | eine Linie von einer Dekoration zu einem Element oder einer anderen Dekoration ([Pfeile](decoration-arrows.md)) |

## Wohin eine Dekoration kommt

Ein Anker ist `below`, `above`, `left of` oder `right of` einem Element der Ansicht oder `at X, Y`. Ohne Anker stapeln sich Texte über dem Diagramm, Notizen und Legenden in einer Spalte rechts davon.

Dekorationen werden nach dem Layout gesetzt und verschieben daher nie Elemente. Eine, die einen Kasten, die Beschriftung einer Beziehung oder eine andere Notiz verdecken würde, rückt weiter von ihrem Element weg.

## Welche Größe sie hat

Eine Größe ist `size W, H`, nach dem Anker oder ohne einen. `note "Hi" right of api size 200, 80` bleibt in dieser Größe neben ihrem Element. Beide Zahlen sind größer als 0.

| Ohne Größenangabe             | Welche Größe sie hat                                                |
| ----------------------------- | ------------------------------------------------------------------- |
| Eine Notiz                    | So groß, wie ihr Text es braucht, umbrochen bei 200 px              |
| Ein Text                      | So groß wie sein Text                                               |
| Eine Legende                  | So groß wie ihre Zeilen                                             |
| Ein Rahmen `around` Elementen | So groß, wie diese es brauchen: Eine eigene Größe nimmt er nicht an |

Ein Rahmen `at X, Y` hat immer eine Größe.

## Namen

Der Name ist optional und muss in der Ansicht eindeutig sein. Über ihn finden Änderungen und Programme, die DiaDraw verwenden, die Dekoration:

| Im SVG                      | Inhalt                                                                                       |
| --------------------------- | -------------------------------------------------------------------------------------------- |
| `data-name`                 | der Name der Dekoration                                                                      |
| `data-decoration="<index>"` | der Index der Dekoration; jede hat einen                                                     |
| `class`                     | `dd-decoration` und eine der Klassen `dd-note`, `dd-text`, `dd-box`, `dd-legend`, `dd-arrow` |

Ein Name einer Dekoration, der auch die ID eines Elements ist, führt zu einer Warnung. `note customer "VIP"` ist eine freie Notiz mit dem Namen `customer`, und die Warnung zeigt `note "VIP" below customer`, was sie anhängt.

### Wörter, die auch Namen sind

`note`, `text`, `box`, `legend` und `around` sind kontextabhängige Schlüsselwörter: Elemente können weiterhin `text`, `box`, `legend` und `around` heißen. Ein Element kann nicht `note` heißen, denn so heißt auch die Grundlage der Arten, die als Notiz gezeichnet werden.

In einer Liste von Namen ist jedes davon ein Name (`include api legend db`), denn eine Liste endet mit ihrer Zeile, und eine Dekoration beginnt ihre eigene.

In einem Szenario sind `note "…" over …` und `note "…" left of …` Schritte, keine Dekorationen.

## Das Aussehen

Das Aussehen ist ein Block mit Einträgen `key value`, wie ihn ein Stilblock hat, in der Zeile der Dekoration oder einer pro Zeile. Es nimmt `fill`, `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded`, `opacity`, `fontColor`, `fontSize`, `bold`, `italic`, `align` und `verticalAlign` an.

- Rahmen sind gestrichelt, außer mit `dashed false`.
- Jeder andere Schlüssel führt zu einer Warnung und wird weggelassen, weil eine Dekoration ihn nicht zeichnet.
- Ein `fontStyle`, der Fett oder Kursiv enthält, führt zu einer Warnung, denn eine Dekoration schreibt das als `bold true` und `italic true`.
- Fett und Kursiv eines `fontStyle` werden als diese Schlüssel gelesen, seine übrigen Bits bleiben in `fontStyle`.
- DiaDraw schreibt ein Aussehen in die Zeile der Dekoration, solange diese in 100 Spalten passt, und ein längeres mit einem Schlüssel pro Zeile.
- Eine Dekoration ohne eigenes Aussehen bleibt eine einzige Zeile.

### Das Aussehen aller Notizen

Das Aussehen aller Notizen zugleich kommt aus dem Design, aus dessen Regel `style note`. Der Block `style note` des Dokuments gestaltet die Elemente der Arten, die das Dokument auf note aufbaut (`kind remark = note { }`), nicht diese Notizen, und warnt, wenn es keine solchen Elemente gibt.

### Ein Aussehen als Zeichenkette

`style "…"` an einer Dekoration ist ein Fehler:

| Geschrieben                                                                                    | Der Fehler                                 |
| ---------------------------------------------------------------------------------------------- | ------------------------------------------ |
| `text "Title" style "fontSize=18;fontStyle=1"`                                                 | zeigt `{ fontSize 18 bold true }`          |
| Eine Zeichenkette und ein Block                                                                | sagt, dass die Zeichenkette zu löschen ist |
| Eine Zeichenkette ohne einen Schlüssel, den eine Dekoration zeichnet (`style "shape=hexagon"`) | sagt, dass sie zu löschen ist              |

Der Block, den der Fehler zeigt, enthält nur die Schlüssel, die eine Dekoration zeichnet; ein `shape=…` aus der Zeichenkette wird also nicht übernommen.

## Auf der Zeichenfläche

Eine Dekoration wählst du mit einem Klick aus, wie ein Element, und Entf entfernt ihre Zeile. Einen Rahmen wählst du mit einem Klick in sein Inneres aus, wo nichts Kleineres liegt.

| Geste                                                                                               | Wirkung                                                                                                            |
| --------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| Eine Notiz, einen Text, eine Legende oder einen Rahmen `at X, Y` ziehen                             | Heftet die Dekoration dort an, wo du sie ablegst: Ihr Anker wird `at X, Y`, ihre linke obere Ecke in ganzen Zahlen |
| Eine Notiz, einen Text oder eine Legende auf einem Element ablegen                                  | Hängt sie stattdessen an das Element an: Ihr Anker wird die Seite des Elements, zu der der Zeiger liegt            |
| Eine Ecke einer ausgewählten Notiz, eines Textes, einer Legende oder eines Rahmens `at X, Y` ziehen | Schreibt `size W, H` in ganzen Zahlen hinter den Anker                                                             |
| Auf eine Ecke doppelklicken                                                                         | Nimmt die Größe wieder heraus, außer bei einem Rahmen                                                              |

- Eine Dekoration, die du an eine andere Stelle ziehst, behält ihre Größe und ihr Aussehen.
- Eine an einem Punkt angeheftete Notiz ist nicht mehr angehängt: Sie hat keine gestrichelte Linie und bleibt, wenn das Element entfernt wird.
- Beim Ablegen auf einem Port ist die Seite der Rand, an dem der Port sitzt, bei einer Tabellenzeile ihre linke oder rechte.
- An ein Element, in dem andere gezeichnet sind, hängt nur das Ablegen auf seinem Rand an. Hältst du beim Ablegen ⌘ (unter Linux und Windows Ctrl) gedrückt, wird die Dekoration immer angeheftet.
- Ein Rahmen `around` Elementen geht mit ihnen mit und lässt sich nicht ziehen, ein Pfeil ebenso wenig.
- Beim Ziehen an einer Ecke bleibt der Anker erhalten, nur eine Dekoration `at X, Y` bekommt ihre neue linke obere Ecke.
- Wenn du ein Element entfernst, werden auch die Dekorationen entfernt, die daran angehängt sind oder es umrahmen, und die Pfeile, die an ihm oder an einer von ihnen enden.

## Legende

Eine Legende erklärt die Ansicht und entsteht aus dem, was die Ansicht zeichnet; sie veraltet also nie. Eigenen Text hat sie nicht: Unter der Überschrift „Legend“ führt sie Zeilen auf, jede mit einem Muster, das so gezeichnet ist, wie die Ansicht es zeichnet.

```
view containers of shop {
  include **
  legend key below db { fontSize 12 }
}
```

Ein Muster hat das Design der Ansicht und die Stilregeln des Dokuments, aber keine Zeile mit dem C4-Typ, denn den nennt die Beschriftung daneben.

### Was sie aufführt

| Eine Zeile für                                                                                                    | Beschriftung                                                                                                                              |
| ----------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------- |
| Jede Elementart, die die Ansicht als Kasten zeichnet                                                              | Ihre Beschriftung aus der Bibliothek (`User task`), bei einer eingebauten C4-Art der C4-Typ (`Software System`) oder ihr Name (`Process`) |
| Jeden Tag, dem eine Stilregel ein eigenes Aussehen gibt                                                           | Die Art, an der er steht, und der Tag: `Software System (external)`                                                                       |
| Jede Linienart                                                                                                    | `Inherits`, `Aggregates`                                                                                                                  |
| Jeden Linien-Tag mit einem Aussehen                                                                               | `Relationship (async)`                                                                                                                    |
| Eine einfache Linie, wenn die Ansicht eine zeichnet und die Legende eine Linienart oder einen Linien-Tag aufführt | `Relationship`, neben ihnen                                                                                                               |

- Ein Element, das als Grenze um seine Kinder gezeichnet ist, zählt nicht als Kasten.
- Ein Element mit einem Tag, der ein Aussehen hat, steht dort und nicht unter seiner einfachen Art.
- Ein Tag, den keine Regel anders zeichnet, wird nicht aufgeführt.
- In jeder dieser Gruppen stehen die Zeilen in der Reihenfolge, in der die Elemente und Linien der Ansicht geschrieben sind.
- In einer Ansicht eines Szenarios führt sie die Arten der Teilnehmer auf. Die Nachrichten stehen noch nicht darin.

### Instanzen

Eine `c4:instance` steht als das in der Legende, wovon sie eine Instanz ist: `Container`, oder `Container (hot)`, wenn sie oder dieses Element einen Tag mit einem Aussehen hat.

Die Stilregeln ihrer eigenen Art oder eine darauf aufbauende deklarierte Art können einer Instanz ein eigenes Aussehen oder eine eigene Form geben. Dann hat sie eine eigene Zeile:

| Die Instanz                                           | Beschriftung                                                                    |
| ----------------------------------------------------- | ------------------------------------------------------------------------------- |
| Hat keinen Tag mit einem Aussehen                     | `Container instance`, oder `Container replica` bei `kind replica = c4:instance` |
| Hat einen solchen Tag                                 | `Container instance (hot)`                                                      |
| Ist eine Instanz eines Elements mit einem solchen Tag | `Container (hot) instance`                                                      |
| Beides                                                | `Container (hot) instance (hot)`                                                |

### Ihr Aussehen, ihr Platz und ihr Name

Ihr Aussehen nimmt `fill` (ohne Angabe der Hintergrund des Designs), `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded` und `opacity` für ihren Rahmen an, dazu `fontColor`, `fontSize` und `italic` für ihren Text.

- Jeder andere Schlüssel führt zu einer Warnung, und aus einem `fontStyle` wird nur das Kursive gelesen.
- Ihre Zeilen wachsen mit `fontSize`. Ein `size`, das kleiner ist als ihre Zeilen, schneidet sie nicht ab: Sie ragen über den Rahmen hinaus.
- Eine Legende neben einem Element hat keine gestrichelte Linie zu ihm und verschwindet mit ihm, wenn es entfernt wird, wie eine Notiz.
- Ein Name, der auch die ID eines Elements ist, führt zu einer Warnung, die `legend below <element>` zeigt.

Ein Wort, das einen Anker (`below`, `above`, `left`, `right`, `at`), eine Größe (`size`) oder eine Zeichenkette mit dem Aussehen (`style "…"`) beginnt, ist nie der Name einer Legende. `legend left` ist also ein Anker, dem `of` und das Element fehlen.
