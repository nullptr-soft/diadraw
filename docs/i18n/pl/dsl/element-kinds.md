# Rodzaje elementów

Rodzaj mówi, czym element jest. Wybierają po nim bloki stylu i motywy, a czyta go eksport do BPMN:

```
model {
  ann = person "Ann"
  shop = system "Shop" {
    web = container "Web app"
    orders = database "Orders"
    jobs = queue "Jobs"
  }
  ann -> shop.web "orders"
}
```

Rodzaje elementów to otwarte identyfikatory. Każdy rodzaj, który nie jest wbudowany ani zadeklarowany, jest przyjmowany z ostrzeżeniem.

- Biblioteki dodają kolejne: zobacz [Rodzaje z wbudowanych bibliotek](built-in-library-kinds.md).
- Dokument deklaruje swoje: zobacz [własne rodzaje](your-own-kinds.md).

## Rodzaje wbudowane

Wbudowanych jest dwanaście rodzajów, słów, które nie należą do żadnej biblioteki. [Sprawdzanie notacji](../guide/notation-check.md) zalicza `person`, `system`, `container` i `component` do C4. Każdy rysuje własny kształt, który zastępuje `shape` w bloku stylu:

| Rodzaj                             | Kształt    |
| ---------------------------------- | ---------- |
| `person`                           | `person`   |
| `system`, `container`, `component` | `rounded`  |
| `database`                         | `cylinder` |
| `queue`                            | `queue`    |
| `process`                          | `rounded`  |
| `decision`                         | `rhombus`  |
| `start`, `end`                     | `stadium`  |
| `group`                            | `rect`     |
| `port`                             | `port`     |

`person`, `decision`, `start` i `end` nie mogą zawierać innych elementów, tak samo jak rodzaj zbudowany na jednym z nich, chyba że jego biblioteka mówi, że może. Port dowolnego rodzaju nie może nigdy ([co może zawierać inne elementy](what-can-contain-other-elements.md)).

## Nazwa rodzaju nie jest identyfikatorem

Żaden element, linia ani scenariusz nie może nazywać się jak rodzaj, na żadnym poziomie zagnieżdżenia. Rodzajem jest tutaj każdy z poniższych:

| Nazwany jak                                                   | Na przykład                            |
| ------------------------------------------------------------- | -------------------------------------- |
| Rodzaj wbudowany                                              | `queue`, `decision`, …                 |
| Słowo oznaczające każdą relację albo wbudowany rodzaj relacji | `relationship`, `async`                |
| Słowo, które zaczyna znacznik w selektorze                    | `tag`                                  |
| Rodzaj zadeklarowany w pliku                                  | `phase`, po `kind phase = process { }` |
| Rodzaj, z którym zapisano element lub linię                   | `widget`, po `a = widget "A"`          |
| Alias biblioteki, której używa plik                           | `uml`                                  |

Każda taka kolizja to błąd przy nazwie, podobnie jak linia nazwana jak element. Dzięki temu słowo w selektorze znaczy jedno. Importy dają takiemu elementowi inny identyfikator (`queue1`).

## Notatka nie jest rodzajem

Notatka nie jest rodzajem żadnego elementu. Objaśnia jeden obraz, więc należy do widoku: `note "…" right of a` (zobacz [dekoracje](decorations-and-connectors.md)). `x = note` to błąd, który pokazuje taki wiersz.

Uwaga, która jest częścią modelu, to rodzaj rysowany jako notatka:

- Z biblioteki: `uml:comment` lub `bpmn:annotation`.
- Własny, zbudowany na podstawie `note`: `kind remark = note { }`.

`style note` motywu koloruje notatki widoku i elementy rodzajów zadeklarowanych na note.

## Kształt albo inna wielkość liter jako rodzaj

| Zapis                                    | Ostrzeżenie                                |
| ---------------------------------------- | ------------------------------------------ |
| Kształt jako rodzaj: `a = cylinder "DB"` | Podaje rodzaj, który go rysuje, `database` |
| Rodzaj z inną wielkością liter: `Person` | Podaje rodzaj, który miał być napisany     |

## Kształt, który przeczy rodzajowi

W rodzajach, których obrys jest ich znaczeniem, `shape` z obrysem innego takiego rodzaju daje ostrzeżenie: `style check { shape person }` dla `check = decision "In stock?"`. Te rodziny to:

| Rodzina           | Kształty                       |
| ----------------- | ------------------------------ |
| Osoba             | `person`, `actor`              |
| Decyzja           | `rhombus`                      |
| Początek i koniec | `stadium`, `circle`, `ellipse` |

W obrębie rodziny każdy kształt jest dobry: `start` z `shape circle`.

Rodzaj z wbudowanej biblioteki rysuje własny wygląd, więc jego obrys to osobna rodzina, chyba że jest jednym z powyższych. `style paid { shape person }` dla `uml:state` też daje ostrzeżenie. Biblioteka odczytana z dysku nie jest jeszcze sprawdzana.

Każdy inny rodzaj przyjmuje dowolny kształt.

## Jak rysuje się osobę

`person` jest rysowana jako ludzik z etykietą pod spodem w kolorze `labelText` motywu, bo etykieta leży na płótnie. `fontColor` stylu zastępuje ten kolor, a własny `style` z importu z draw.io zachowuje czerń draw.io.

Jej wypełnienie koloruje głowę. `style person { fontColor }` motywu koloruje etykietę tylko wtedy, gdy `shape` rysuje osobę jako wypełniony prostokąt.
