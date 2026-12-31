# Grundformen

`shape` nimmt in einem Stilblock eine Grundform an:

```
style db { shape cylinder }
style gate { shape rhombus }

model {
  db = container "Orders"
  gate = process "Paid?"
}
```

| Formen                                   | Namen                                                                                                                                                                                                                                                                                                                                                        |
| ---------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Umrisse und Symbole                      | `rect`, `rounded`, `ellipse`, `circle`, `rhombus`, `triangle`, `hexagon`, `octagon`, `cylinder`, `parallelogram`, `trapezoid`, `document`, `cloud`, `actor`, `person`, `note`, `card`, `step`, `arrow`, `process`, `stadium`, `cube`, `swimlane`, `folder`, `queue`, `interface`, `text`, `image`, `invisible`, `bar`, `frame`, `module`, `lifeline`, `port` |
| Umrisse für Flussdiagramme               | `delay`, `display`, `stored`, `internal`, `tape`, `drum`, `documents`, `papertape`, `manualinput`, `manual`, `merge`, `extract`, `collate`, `sort`, `offline`, `parallel`, `bracket`, `cardfile`                                                                                                                                                             |
| Die Schleifengrenze eines Flussdiagramms | `looplimit`                                                                                                                                                                                                                                                                                                                                                  |
| Eine Tabelle und ihre Zeilen             | `table`, `row`                                                                                                                                                                                                                                                                                                                                               |
| Aus ihren Linien gezeichnet              | `category`, `arc`                                                                                                                                                                                                                                                                                                                                            |
| Eine Pinnnadel                           | `pushpin`                                                                                                                                                                                                                                                                                                                                                    |

## Was einige davon zeichnen

| Form              | Was gezeichnet wird                                                                                                                   |
| ----------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| `bar`             | Ein gefüllter Balken: eine Gabelung oder Vereinigung in Aktivitätsdiagrammen                                                          |
| `pushpin`         | Eine Nadel, die du auf eine Karte steckst: ein Kopf in der Farbe `fill` auf einer Nadel in der Farbe `stroke`, mit dem Namen darunter |
| `table`           | Ihr Name in einer Kopfzeile und darunter ihre Kinder als Zeilen                                                                       |
| `row`             | Eine Zeile einer `table`                                                                                                              |
| `category`, `arc` | Der Kreis einer Kategoriemenge und der exklusive Bogen von Barker, gezeichnet aus den Linien, die über `in` dazugehören               |

Eine ER-Entität und ihre Attribute werden als `table` und deren `row` gezeichnet (siehe [Tabellen, Zeilen, Kategoriemengen und Bögen](../libraries/kind-tables.md)). `category` und `arc` stehen unter [Kategoriemengen und exklusive Bögen](category-sets-and-exclusive-arcs.md).

## Umrisse für Flussdiagramme

`delay` bis `cardfile` sind die Umrisse, die die Arten der Flussdiagramm-Bibliothek zeichnen. Jeder heißt wie die Art, die ihn zeichnet: `tape` ist die Spule von `fc:tape` und `papertape` der Streifen von `fc:papertape`.

| Form      | Was es ist                                                                                             |
| --------- | ------------------------------------------------------------------------------------------------------ |
| `bracket` | Die Ausnahme von dieser Benennung: die Klammer, die `fc:comment` neben seinen Text zeichnet            |
| `merge`   | Das Dreieck von `fc:merge`. Der Zusammenführungsknoten der UML (`uml:merge`) ist eine Raute, `rhombus` |

## Eine Schleifengrenze

`looplimit` ist die Schleifengrenze eines Flussdiagramms, ein Kasten mit abgeschnittenen oberen Ecken. Mit Kindern wird sie als Schleife um sie herum gezeichnet:

- Die Anfangsgrenze liegt über ihnen, die Endgrenze mit abgeschnittenen unteren Ecken darunter.
- Eine Flusslinie läuft von der Anfangsgrenze zu jedem Kind, in das keine Linie aus dem Inneren der Schleife führt.
- Eine Flusslinie läuft zur Endgrenze von jedem Kind, aus dem keine Linie innerhalb der Schleife herausführt.

Linien in die Schleife enden an ihrer Anfangsgrenze, und Linien aus ihr heraus beginnen an ihrer Endgrenze, außer wenn das `route` der Linie eines davon tut:

- Es legt dieses Ende an einer anderen Stelle der Schleife fest. Die Linie wird dann gezeichnet wie jede andere.
- Es hat Knickpunkte.
- Es legt das andere Ende dort fest, von wo die Linie nicht um die Kästen herumführt, etwa an einem gedrehten Kasten (siehe [Routen](routes.md#wo-die-linie-austritt-und-ankommt)).

Eine Linie zwischen einem `fc:loop` und einem Schritt darin führt zu einer Warnung, denn dieser Fluss ist schon gezeichnet.
