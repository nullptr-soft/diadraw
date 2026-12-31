# Eigene Arten

Ein Dokument deklariert eine Art mit einer Grundlage, einer Form und einem Aussehen und deklariert Elemente davon wie von jeder Art:

```
kind phase = process {
  shape ellipse
  fill "#fef3c7"
  strokeWidth 2
}

model {
  draft = phase "Draft"
  review = phase "In review"
}
```

| Geschrieben            | Was der Teil sagt                                                                                                   |
| ---------------------- | ------------------------------------------------------------------------------------------------------------------- |
| `= base`               | Die Art, zu der sie gehört: eine eingebaute, die einer Bibliothek (`acme:service`) oder eine andere deklarierte Art |
| `shape`                | Als welche Form ihre Elemente gezeichnet werden, wenn sie kein eigenes `shape` setzen                               |
| `compartment name`     | Ein [Abschnitt](#abschnitte), den ihre Elemente zeichnen                                                            |
| Jeder andere Schlüssel | Ein Schlüssel eines Stilblocks, für [ihr Aussehen](#das-aussehen)                                                   |

Eine Beziehungsart wird genauso deklariert, auf der Grundlage von `relationship` oder einer anderen Beziehungsart: siehe [Beziehungsarten](relationship-kinds.md#eigene-arten).

## Die Grundlage

Ihre Elemente werden wie die der Grundlage gezeichnet, in den Farben, die das Design der Grundlage gibt, bis die Deklaration etwas anderes sagt. Ohne Grundlage wird eine Art als Kasten in den Standardfarben des Designs gezeichnet.

Eine Art baut auf ihrer Grundlage auf, also wählt ein Stilblock oder Selektor für eine Art auch die Arten aus, die darauf aufbauen: `style process { … }` und `include process` erreichen auch die phase-Elemente. Von zwei Blöcken für Arten einer Kette gewinnt der für die nähere Art: `style phase` vor `style process`.

## Die Form

`shape` nimmt eine Grundform oder `alias:shape` einer Bibliothek an. Ein Element setzt seine eigene Form in einem [`style`-Block](styles-and-themes.md#shape), und das `shape` jedes Blocks gewinnt gegen das der Art.

## Das Aussehen

Die anderen Schlüssel sind die eines Stilblocks.

- Sie werden über das Design gezeichnet, auch über `style phase { … }` in einem Design.
- Die Stilblöcke des Dokuments werden über sie gezeichnet.
- Die Schlüssel einer Art gewinnen gegen die ihrer Grundlage.

[Welcher Stil gewinnt](which-style-wins.md) nennt die ganze Reihenfolge.

## Abschnitte

`compartment name` deklariert einen Abschnitt, den die Elemente der Art zeichnen, in der geschriebenen Reihenfolge und nach denen ihrer Grundlage (siehe [Abschnitte](compartments-and-ends.md)). Ihre Elemente fügen ihm Zeilen mit seinem Namen hinzu: Mit `compartment risk` kannst du `req = requirement "Login" risk "high"` schreiben.

Er kann einen Titel in Anführungszeichen und einen Block mit Optionen haben, wie in `compartment risk "risks" { keepEmpty true }`: siehe [Titel und Optionen eines Abschnitts](compartments-and-ends.md#titel-und-optionen-eines-abschnitts).

Ein Element mit Abschnittszeilen nennt seine Klassifikatoren über seinem Namen, wie eine Klasse. Eine Bibliotheksart, die ihre Beschriftung unter dem Namen zeichnet, zeichnet diese Beschriftung dann nicht mehr ([`kindLabel`](../libraries/kind-text.md#was-die-beschriftung-ersetzt)).

Eine als `table` oder `row` gezeichnete Art nimmt keine Abschnittszeilen an, denn ihre Zeilen sind Elemente darin. Ein Abschnitt an einer solchen Art ergibt eine Warnung, eine Zeile darin einen Fehler.

## Was gemeldet wird

| Geschrieben                                | Was geschieht |
| ------------------------------------------ | ------------- |
| Der Name einer eingebauten Art             | Ein Fehler    |
| Ein zweimal deklarierter Name              | Ein Fehler    |
| Eine Grundlage, die keine Art ist          | Eine Warnung  |
| Eine Art, die eine Art von sich selbst ist | Ein Fehler    |

`print` schreibt die Deklarationen nach den Designs und vor den Stilblöcken. In der App bearbeitest du sie in [den Eigenschaften des Diagramms](../guide/styles-and-themes.md#eigene-arten).
