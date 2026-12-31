# Spickzettel

Der Teil der Sprache von DiaDraw, den die meisten Diagramme brauchen, auf einer Seite. [Die Sprachreferenz](../dsl/README.md) enthält den Rest, und [Schlüsselwörter](../dsl/keywords.md) nennt jedes Wort.

## Ein ganzes Dokument

```diadraw example
style tag "external" { fill "#e5e7eb" stroke "#6b7280" fontColor "#374151" }

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db = database "Orders DB"
    web -> db "saves orders"
  }
  bank = system "Bank" tag "external"
  customer -> shop.web "buys"
  shop.web ->> bank "charges"
}

view parts of shop {
  include **
  layout direction right
  pin bank below shop.web
}
```

`model` sagt einmal, was es gibt. Jede `view` wählt etwas davon aus, ordnet es an und zeichnet es, und ein `style`-Block gibt ein Aussehen.

`model`, `view`, `style`, `theme` und `import` stehen nebeneinander, nicht ineinander, in beliebiger Reihenfolge. Nur `theme` darf auch in einer Ansicht stehen.

## Elemente

| Ziel                                                     | Schreibe                                                            |
| -------------------------------------------------------- | ------------------------------------------------------------------- |
| Ein Element deklarieren                                  | `shop = system "Shop"`: sein Name, seine Art und seine Beschriftung |
| Sagen, womit es gebaut ist                               | `web = container "Web app" classifier "React"`                      |
| Elemente hineinsetzen                                    | `shop = system "Shop" { … }`, darin jedes auf einer eigenen Zeile   |
| Ein Element in einem anderen nennen                      | `shop.web`                                                          |
| Elemente markieren, um sie zu gestalten oder auszuwählen | `bank = system "Bank" tag "external"`                               |
| Elemente einrahmen, ohne sie zu verschachteln            | `group "Build" { … }`                                               |
| Eine Art aus einer Bibliothek verwenden                  | `import "uml"`, dann `order = uml:class "Order"`                    |
| Eine Beschriftung in Zeilen umbrechen                    | `"Web\napp"`                                                        |
| Einen Kommentar hinterlassen                             | `// to the end of the line` oder `/* … */`                          |

Diese Arten brauchen keinen Import: `person`, `system`, `container`, `component`, `database`, `queue`, `process`, `decision`, `start` und `end`.

## Linien

| Ziel                                           | Schreibe                               |
| ---------------------------------------------- | -------------------------------------- |
| Zwei Elemente verbinden                        | `web -> db`                            |
| Die Linie beschriften                          | `web -> db "saves orders"`             |
| Pfeile in beide Richtungen setzen              | `web <-> db`                           |
| Einen asynchronen Aufruf zeigen                | `web ->> bank`, gestrichelt gezeichnet |
| Eine Linie aus einer Bibliothek verwenden      | `book -[uml:inherits]-> item`          |
| Die Linie benennen, um sie später zu gestalten | `saves = web -> db "saves orders"`     |

## Ansichten

| Ziel                                           | Schreibe                                                                              |
| ---------------------------------------------- | ------------------------------------------------------------------------------------- |
| Alles zeichnen                                 | `view all { include * }` oder gar keine Ansicht                                       |
| Einige Elemente zeichnen                       | `include customer shop`                                                               |
| Eines weglassen                                | `exclude bank`                                                                        |
| Zeichnen, was in einem Element ist             | `view parts of shop { include * }`: `parts` ist ihr Name                              |
| Auch seinen Umriss und seine Nachbarn zeichnen | `include **` in dieser Ansicht                                                        |
| Von links nach rechts anordnen                 | `layout direction right`                                                              |
| Ein anderes Layout wählen                      | `layout tree`, `grid`, `radial`, `force`, `fixed` oder `layered`, das voreingestellte |

Jede Anweisung einer Ansicht steht auf einer eigenen Zeile. Mehr sagen [Was eine Ansicht zeigt](what-a-view-shows.md) und [Layouts](layouts.md).

## Platzieren und kommentieren

Diese Zeilen stehen in einer Ansicht:

| Ziel                                    | Schreibe                              |
| --------------------------------------- | ------------------------------------- |
| Einen Kasten neben einen anderen setzen | `pin db below web` oder `right of`    |
| Einen Kasten an einen Punkt setzen      | `pin db at 200, 80`                   |
| Kästen ausrichten                       | `align web db`                        |
| Die Reihenfolge nebeneinander ändern    | `order a b c`, für Kästen einer Ebene |
| Mehr Platz zwischen den Kästen lassen   | `layout spacing 60`                   |
| Eine Notiz hinzufügen                   | `note "Check the cache" right of web` |
| Einen Rahmen um einige Kästen zeichnen  | `box "In the cloud" around web db`    |
| Dem Bild eine Legende geben             | `legend below db`                     |

## Aussehen

| Ziel                              | Schreibe                               |
| --------------------------------- | -------------------------------------- |
| Alle Elemente einer Art gestalten | `style container { fill "#438dd5" }`   |
| Nach einem Tag gestalten          | `style tag "external" { dashed true }` |
| Ein einzelnes Element gestalten   | `style shop.web { shape hexagon }`     |
| Eine benannte Linie gestalten     | `style saves { stroke "#b91c1c" }`     |
| Alle Farben auf einmal ändern     | `theme dark`                           |

Die gebräuchlichsten Schlüssel: `fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`, `fontSize` und `shape`. [Stilschlüssel für Elemente](../dsl/element-style-keys.md) nennt alle.

## Sequenzdiagramme

Die Schritte sind ein `scenario` im Modell, und eine Ansicht `of` dieses Szenarios zeichnet sie:

```diadraw example
model {
  user = person "User"
  app = system "App"

  login = scenario "Log in" {
    user -> app "name and password"
    alt "correct" {
      app --> user "home page"
    } else "wrong" {
      app --> user "try again"
    }
  }
}

view login of login {
  autonumber
}
```

`->` ist ein Aufruf, `-->` eine Antwort und `->>` eine asynchrone Nachricht. [Sequenzdiagramme](sequence-diagrams.md) zeigt Rahmen, Notizen und Aktivierungen.

## Wenn etwas nicht stimmt

| Du siehst                                             | Meistens ist es                                                            |
| ----------------------------------------------------- | -------------------------------------------------------------------------- |
| Eine Warnung über eine unbekannte Art oder Bibliothek | Ein Tippfehler in der Art oder ein fehlendes `import`                      |
| Ein Fehler beim zweiten Teil einer Zeile              | Zwei Anweisungen auf einer Zeile: Gib jeder ihre eigene                    |
| Ein Fehler bei `queue = queue "Jobs"`                 | Der Name einer Art als Name eines Elements: Schreibe `jobs = queue "Jobs"` |
| Ein Fehler bei `shape` oder `fill` in `model`         | Ein Aussehen, das an einem Element steht: Setze es in einen `style`-Block  |
