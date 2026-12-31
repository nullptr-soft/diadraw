# Stolperfallen für Structurizr-Nutzer

Wenn du von Structurizr kommst, sieht manches gleich aus und bedeutet etwas anderes, und manches heißt anders. Der Structurizr-Import (siehe [Architektur](../architecture.md#integrations)) schreibt das alles für dich, mit `include *` und den einzeln genannten Nachbarn.

```
model {
  user = person "User"
  shop = system "Shop" {
    api = container "API" classifier "Go"
    db = database "Orders"
    api -> db "reads" classifier "SQL"
  }
  user -> shop.api "orders"
}

view containers of shop {
  include **
}
```

## Ansichten

| Geschrieben oder gezeichnet            | In DiaDraw                                                                                                                                                                                        |
| -------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `include *` in einer `view … of shop`  | Nur die Kinder des Shops                                                                                                                                                                          |
| `include **` in einer `view … of shop` | Nimmt den Shop als Umriss um seine Kinder auf, dazu die Elemente außerhalb, die eine Linie mit irgendetwas darin verbindet. Der zweite Stern meint die Nachbarn, keine tiefere Ebene              |
| Ein benachbartes System                | Nicht ein einzelner Kasten, wie Structurizr es neben einer Containeransicht zeichnet. DiaDraw zeichnet den Nachbarn, den die Linie erreicht, etwa einen Container, in einem Umriss seines Systems |
| `exclude shop`                         | Reicht nach innen: Es lässt den Shop und alles darin weg, seine Container musst du also nicht einzeln nennen                                                                                      |

## Arten und Formen

| In Structurizr                  | In DiaDraw                                                                                                                         |
| ------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------- |
| `softwareSystem`                | `system`. Die eingebauten Arten sind `person`, `system`, `container` und `component`, daneben `database` und `queue`               |
| `technology`                    | Ein Klassifikator: `container "API" classifier "Go"`. Es gibt ihn bei Elementen wie bei Linien, und ein Element darf mehrere haben |
| Die Stile `cylinder` und `pipe` | Die Arten `database` und `queue`: `db = database "Orders"` statt eines Stils für einen Container mit Tag                           |

Weitere Arten kommen mit der [Bibliothek c4](../libraries/c4.md).

## Instanzen im Deployment

Instanzen erben ihre Linien in der Ansicht. Eine `c4:instance` übernimmt die Linien dessen, wovon sie eine Instanz ist (`of`), gezeichnet zwischen den Instanzen in einem `c4:environment`. Du musst also nichts kopieren. Eine Linie, die zwischen zwei Instanzen geschrieben ist, wird statt der geerbten gezeichnet.
