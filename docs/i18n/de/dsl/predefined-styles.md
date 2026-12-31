# Vordefinierte Stile

Jedes eingebaute Design gibt den Farb-Tags `grey`, `red`, `orange`, `yellow`, `green`, `teal`, `blue`, `purple` und `pink` ein Aussehen; ein Element oder eine Linie braucht also nur einen Tag, um eines davon anzunehmen:

```
model {
  api = container "API" tag "blue"
  db  = database "Orders DB" tag "green"
  api -> db "writes" tag "red"
}
```

## Was ein Element und was eine Linie annimmt

| Eintrag     | Was angenommen wird                         |
| ----------- | ------------------------------------------- |
| Ein Element | Füllung, Linie und Textfarbe dieser Farbe   |
| Eine Linie  | Linien- und Beschriftungsfarbe dieser Farbe |

Die Farbtöne kommen aus dem Design:

| Design                             | Farbtöne                                   |
| ---------------------------------- | ------------------------------------------ |
| Eingebaut, auf hellem Hintergrund  | Helle Füllungen mit dunklem Text           |
| Eingebaut, auf dunklem Hintergrund | Dunkle Füllungen mit hellem Text           |
| Von dir deklariert                 | Die Farbtöne des Designs, das es erweitert |

`external` sagt, was ein Element ist (ein externes System), und wird deshalb nicht als Stil angeboten.

## Wo sie in der Reihenfolge stehen

Die vordefinierten Stile sind die Tag-Regeln des Designs, die ohne Art geschrieben sind: `style tag "blue" { … }` und `style relationship tag "blue" { … }`.

Sie gelten beim Schritt der Tags in der Reihenfolge des Dokuments: über dem Aussehen einer Art und den `*`- und Art-Blöcken des Dokuments, unter seinen Tag-Blöcken und den Blöcken, die das Element oder die Linie nennen. Die ganze Regel steht unter [Die Tag-Regeln eines Designs](which-style-wins.md#die-tag-regeln-eines-designs).

`style container { fill … }` verdeckt also keinen blauen Container, und ein eigenes `style tag "blue"` des Dokuments ändert dessen Stil.

## Beschriftungen außerhalb einer Form

Die Textfarbe eines Stils ist für Text auf seiner Füllung gedacht. Eine Beschriftung auf der Zeichenfläche, etwa der Name einer Person unter der Figur oder der eines Symbols, nimmt eine andere Farbe:

| Das Dokument                                                                                                           | Die Farbe der Beschriftung  |
| ---------------------------------------------------------------------------------------------------------------------- | --------------------------- |
| Gibt dem Element oder der Linie auch ohne den vordefinierten Stil eine `fontColor`, in einem `*`-, Art- oder Tag-Block | Diese `fontColor`           |
| Gibt keine                                                                                                             | Der `labelText` des Designs |

## Eigene vordefinierte Stile

[Dein eigenes Design](your-own-themes.md) fügt eigene vordefinierte Stile hinzu, mit beliebigen Schlüsseln, und ändert einen eingebauten, indem es ihn neu schreibt:

```
theme brand extends default {
  style tag "critical" { fill "#fee2e2" strokeWidth 3 }
}

theme brand
```

## Auf der Zeichenfläche

Der Bereich Properties zeigt die vordefinierten Stile des Designs der Ansicht als Farbfelder, am Anfang der Rubrik **Advanced**. Die für Elemente zeigt er, wenn ein Element ausgewählt ist, die für Linien, wenn eine Linie ausgewählt ist.

| Du klickst auf                                                                                         | Was geschieht                                                             |
| ------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------- |
| Ein Farbfeld                                                                                           | Die Auswahl bekommt den Tag dieses Stils                                  |
| Das Farbfeld des Stils, den die Auswahl schon hat                                                      | Der Stil wird entfernt                                                    |
| Ein Farbfeld, wenn die Auswahl einen Stil hat, der mehr als eine Farbe sagt und dieselben Farben setzt | Der Klick wird abgelehnt, mit dem Hinweis, zuerst jenen Stil zu entfernen |

Der neue Stil ersetzt die anderen Stile, die nur Farben setzen und einen Schlüssel mit ihm gemeinsam haben. Eine Farbe ersetzt eine Farbe, und ein Stil, der die Linie nur strichelt, bleibt.

- Ein Stil, der mehr als eine Farbe sagt, wie `critical` mit seinem breiten Umriss, wird nie von einem anderen entfernt.
- Andere Tags bleiben.
- Ein Element oder eine Linie mit dem eigenen Aussehen aus einem draw.io-Import, also mit den Blöcken, die der Import dafür geschrieben hat, zeigt keine Farbfelder.

Auch die Vervollständigung nach `tag "` bietet die Stile an, in einer Deklaration und in `style … tag`, und an einer Linie die für Linien. Das Handbuch zeigt die Farbfelder unter [Vordefinierte Stile](../guide/styles-and-themes.md#vordefinierte-stile).
