# Notationen im Manifest

Manche Diagramme zeichnet man auf mehrere Weisen aus demselben Modell: ein ER-Modell mit Krähenfüßen, nach Chen oder in IDEF1X. Eine Bibliothek zeichnet ihre Arten auf ihre eigene Weise, mit `kinds` und `relationships`. Unter `notations` kann sie andere Weisen deklarieren, und eine Ansicht wählt eine davon mit `notation alias:id` ([Notationen](../dsl/notations.md)).

```json
"kinds": {
  "attribute": { "label": "Attribute", "base": "rect" }
},
"relationships": {
  "relates": {
    "style": { "endArrow": "none" },
    "endArrows": { "1": { "arrow": "ERmandOne" }, "0..*": { "arrow": "ERzeroToMany" } }
  }
},
"notations": {
  "chen": {
    "label": "Chen",
    "description": "Attributes as ovals, multiplicities as text",
    "kinds": { "attribute": { "base": "ellipse", "width": 90, "height": 40 } },
    "relationships": { "relates": { "endArrows": {} } }
  }
}
```

In einer Ansicht mit dieser Notation ist ein Attribut ein Oval, und die Multiplizitäten einer Linie werden als Text geschrieben. Eine Ansicht ohne sie zeichnet einen Kasten und Krähenfüße.

Die Bibliothek `er` deklariert drei Notationen. Hier ist ein Modell in der eigenen Zeichnung der Bibliothek und darunter in `er:chen`:

```diadraw example
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id" key true
    name = er:attribute "name"
  }
  purchase = er:entity "Order" {
    number = er:attribute "number" key true
  }
  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
}

view crow {
  include *
}

view chen {
  include *
  notation er:chen
}
```

```diadraw render view=chen
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id" key true
    name = er:attribute "name"
  }
  purchase = er:entity "Order" {
    number = er:attribute "number" key true
  }
  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
}

view crow {
  include *
}

view chen {
  include *
  notation er:chen
}
```

## Die Schlüssel einer Notation

| Schlüssel              | Inhalt                                                                                   |
| ---------------------- | ---------------------------------------------------------------------------------------- |
| `label`, `description` | Der Name der Notation und ein Satz über sie, dort, wo ein Editor die Notationen anbietet |
| `kinds`                | Ein Eintrag für jede Art der Bibliothek, die die Notation anders zeichnet                |
| `relationships`        | Ein Eintrag für jede Beziehungsart, die sie anders zeichnet                              |

Ein Eintrag nimmt zwei Gruppen von Schlüsseln an:

| In einem Eintrag für                      | Schlüssel                                                                                                                             |
| ----------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| Eine Art, für ihr Aussehen                | `shape`, `base`, `fill`, `stroke`, `fontColor`, `style`, `width`, `height`, `drawing`, `hideName`, `kindLabel`, `marks`, `factStyles` |
| Eine Art, nur in einer Notation           | `keyArea`, `attached`, `hidden`, `listed`                                                                                             |
| Eine Beziehungsart, für ihr Aussehen      | `style`, `endArrows`, `sourceArrows`, `factStyles`                                                                                    |
| Eine Beziehungsart, nur in einer Notation | `participation`, `node`, `nest`                                                                                                       |

Ein Schlüssel für das Aussehen bedeutet dasselbe wie in einer Art ([Arten im Manifest](kinds.md)) oder in einer Beziehungsart ([Beziehungsarten im Manifest](relationships.md)). Die anderen sieben gehören nur zu einer Notation: [Was nur eine Notation zeichnet](notation-drawings.md).

## Eine Notation schreibt nur, was abweicht

Ein Eintrag wird über die eigene Zeichnung der Art gelegt:

| In der Notation                                          | Wird gezeichnet mit                                                  |
| -------------------------------------------------------- | -------------------------------------------------------------------- |
| Ein Schlüssel, den der Eintrag angibt                    | Dem Wert des Eintrags, anstelle des ganzen Werts der Art             |
| Ein `style`-Schlüssel, den der Eintrag angibt            | Dem Wert des Eintrags; die übrigen `style`-Schlüssel der Art bleiben |
| Ein Schlüssel, den der Eintrag weglässt                  | Dem eigenen Wert der Art                                             |
| Eine Art ohne Eintrag                                    | Ihrer eigenen Zeichnung                                              |
| Eine Art, die auf einer Art mit Eintrag aufbaut (`kind`) | Dem, was sie von jener Art übernimmt, so wie der Eintrag es zeichnet |

Auch ein leerer Wert ersetzt den der Art. `chen` aus der Bibliothek `er` gibt einem Attribut `"marks": {}`, ein Attribut zeigt also keine Zeichen. Mit `"endArrows": {}` zeichnet keine Multiplizität eine Pfeilspitze; die Multiplizität jedes Endes wird also als Text geschrieben.

Ein Schlüssel kann nicht `null` sein: Lass ihn weg, um den eigenen Wert der Art zu behalten.

## Was eine Notation nicht ändern kann

Eine Notation zeichnet nur die eigenen Arten und Beziehungsarten der Bibliothek und ändert nichts daran, was eine Art ist. Stilregeln und `include` wählen die Elemente einer Art wie zuvor aus.

Diese Schlüssel bleiben bei der Art, und jeder ist im Eintrag einer Notation ein Fehler:

| Im Eintrag für     | Schlüssel, die bei der Art bleiben                                                                                                              |
| ------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------- |
| Eine Art           | `label`, `description`, `category`, `keywords`, `stereotype`, `kind`, `facts`, `compartments`, `closed`, `canContain`, `abstract`, `on`, `owns` |
| Eine Beziehungsart | `label`, `description`, `ends`, `facts`, `targetFacts`, `participationEnd`, `twoWay`, `row`                                                     |

```text
team-model: error: notations.chen.kinds.attribute.label: `label` belongs to the kind, not a notation
```

## Das Modell bleibt, wie es geschrieben ist

Eine Notation ändert die Zeichnung, nicht das Modell:

- Das Dokument, die Gliederung und der Bereich Properties behalten die Elemente und Linien des Modells.
- Was nur die Notation zeichnet, etwa eine Chen-Raute, hat eine ID, die mit `~` beginnt und die kein Dokument schreiben kann. Die Zeichenfläche verschiebt es nicht.
- Das Layout einer Ansicht ist das Layout ihrer Zeichnung; eine Ansicht wird also neu angeordnet, wenn eine andere Notation gewählt wird.

## Was lib build meldet

`lib build` und der Kern prüfen einen Eintrag zusammen mit der Art, über die er gelegt wird, nach den Regeln für eine Art: dieselben Schlüssel und Typen.

| In einer Notation                                                              | Was gemeldet wird                                   |
| ------------------------------------------------------------------------------ | --------------------------------------------------- |
| Ein Name, der kein Bezeichner ist, etwa `my-way`                               | Ein Fehler                                          |
| Ein Eintrag für eine Art oder Beziehungsart, die nicht zur Bibliothek gehört   | Ein Fehler                                          |
| Ein Schlüssel, der bei der Art bleibt, oder ein auf `null` gesetzter Schlüssel | Ein Fehler                                          |
| Jeder andere Schlüssel im Eintrag einer Beziehungsart, etwa `connects`         | Ein Fehler, der die angenommenen Schlüssel aufführt |
| Jeder andere Schlüssel im Eintrag einer Art                                    | Nichts                                              |
| Ein Schlüssel der Notation selbst, der keiner ihrer vier ist                   | Eine Warnung                                        |
| Ein Zeichen oder ein Aussehen für einen Fakt, der in `facts` der Art fehlt     | Eine Warnung                                        |
| `marks` im Eintrag für eine Art, die nicht als Zeile gezeichnet wird           | Eine Warnung                                        |

Eine Art ohne `facts` bekommt keine Warnung wegen eines Fakts. Ein Fakt, den eine Linie ihrem Ziel gibt, ebenso wenig ([Was nur eine Notation zeichnet](notation-drawings.md#ein-fakt-den-eine-linie-ihrem-ziel-gibt)).

Wie die sieben Schlüssel geprüft werden, die nur eine Notation annimmt, steht unter [Was nur eine Notation zeichnet](notation-drawings.md).
