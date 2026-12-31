# Style i motywy

`theme` wybiera kolory, w których rysowany jest dokument. Blok `style` nadaje wygląd wszystkim elementom danego rodzaju, wszystkim elementom lub liniom ze znacznikiem, wszystkim relacjom albo jednemu elementowi lub jednej linii:

```
theme dark

style container {
  fill "#438dd5"
  stroke "#3c7fc0"
}
style tag "external" { fill "#999999" dashed true }
style relationship async { endArrow open }   // every asynchronous flow
style component { shape hexagon }   // every component, as a hexagon
style shop.db { fill "#fee2e2" }    // one element, by its id

model { … }

view checkout of shop {
  include *
  theme default        // this view only
}
```

Pięć rozdziałów rozwija ten temat:

| Rozdział                                  | Zawartość                                                         |
| ----------------------------------------- | ----------------------------------------------------------------- |
| [Który styl wygrywa](which-style-wins.md) | Kolejność, w jakiej działają motywy, rodzaje i bloki              |
| [Gotowe style](predefined-styles.md)      | Znaczniki kolorów, które ma każdy motyw, na przykład `tag "blue"` |
| [Własne motywy](your-own-themes.md)       | `theme name { … }`, jego klucze i reguły                          |
| [Własne rodzaje](your-own-kinds.md)       | `kind name = base { … }` dla elementów                            |
| [Rodzaje relacji](relationship-kinds.md)  | `->>`, `-[kind]->` i `kind name = relationship { … }`             |

## Motywy

`theme` podaje wbudowany motyw, [motyw własny](your-own-themes.md) albo motyw z biblioteki:

| Motywy                                                                         | Jakie są                                                                      |
| ------------------------------------------------------------------------------ | ----------------------------------------------------------------------------- |
| `default`, `dark`, `mono`                                                      | Domyślny, na ciemnym tle oraz czerń na bieli z szarymi wypełnieniami do druku |
| `ocean`, `forest`, `sunset`, `lavender`, `sand`, `graphite`, `pastel`, `vivid` | Jasne                                                                         |
| `contrast`                                                                     | Jasny: czerń na bieli z większym tekstem, dla dostępności i na projektor      |
| `blueprint`, `midnight`, `aurora`, `ember`, `terminal`                         | Ciemne                                                                        |
| `drawio`                                                                       | Ustawienia domyślne draw.io, które wybiera import z draw.io                   |

W motywie `drawio` bloki elementu lub linii są ich własnym stylem z draw.io (zobacz [Diagramy zaimportowane z draw.io](drawio-diagrams.md#motyw-drawio)). Każdy motyw opisuje strona przewodnika [Style i motywy na płótnie](../guide/styles-and-themes.md#wbudowane-motywy).

| Zapis                                | Co się dzieje                                                       |
| ------------------------------------ | ------------------------------------------------------------------- |
| `theme dark` na najwyższym poziomie  | Dokument jest rysowany w tym motywie                                |
| `theme default` w widoku             | Ten widok jest rysowany w tym motywie: zastępuje on motyw dokumentu |
| Brak instrukcji `theme`              | Każdy widok używa `default`                                         |
| Nieznana nazwa                       | Ostrzeżenie, a rysunek używa `default`                              |
| Drugi `theme` na najwyższym poziomie | Ostrzeżenie, a wygrywa ostatni zapis                                |

## Selektory

Blok zaczyna się od selektora, który mówi, czemu nadaje styl:

| Selektor                                                       | Co wybiera                                                   |
| -------------------------------------------------------------- | ------------------------------------------------------------ |
| `*`                                                            | Każdy element                                                |
| `container`                                                    | Każdy element tego rodzaju                                   |
| `shop.db`                                                      | Element z tym identyfikatorem                                |
| `calls`                                                        | Linię z tą nazwą, `calls = a -> b`                           |
| `tag "legacy"`                                                 | Każdy element z tym znacznikiem                              |
| `container tag "legacy"`, `shop.db tag "legacy"`               | Elementy tego rodzaju albo ten element, gdy mają znacznik    |
| `relationship`                                                 | Każdą linię                                                  |
| `relationship async`, `relationship uml:inherits`              | Każdą linię tego [rodzaju relacji](relationship-kinds.md)    |
| `relationship tag "legacy"`, `relationship async tag "legacy"` | Każdą linię albo każdą linię tego rodzaju, która ma znacznik |

`include` i `exclude` w widoku przyjmują te same selektory elementów (zobacz [Widoki](views-and-scenarios.md#widoki-i-selektory)).

### Co wybiera nazwa

Słowo znaczy jedno, bo nazwa rodzaju nie jest identyfikatorem (zobacz [Semantyka](semantics.md)):

- Nazwa rodzaju wybiera ten rodzaj i każdy rodzaj na nim zbudowany. `style container` obejmuje `kind store = container`, `style bpmn:task` zadania użytkownika, a `style bpmn:event` każde zdarzenie.
- Każda inna nazwa wybiera jeden element lub jedną linię, które ją mają.

W selektorze `relationship` i `tag` są słowami kluczowymi, więc żaden rodzaj, element, linia, scenariusz ani alias biblioteki nie może się tak nazywać. `include`, `exclude`, `align` oraz `pin … first` i `last` czytają `tag` tak samo.

### Bloki, które niczego nie dotyczą

| Selektor                                                                                       | Co się dzieje                                                                           |
| ---------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------- |
| Rodzaj, który nie jest wbudowany, nie pochodzi z używanej biblioteki i nie ma go żaden element | Ostrzeżenie, bo blok niczego nie dotyczy                                                |
| Znacznik, którego nie ma żaden element                                                         | To samo ostrzeżenie. Gdy ten znacznik mają linie, pokazuje `style relationship tag "…"` |

### Gdy element zmienia nazwę lub jest usuwany

Zmiana nazwy elementu zmienia selektor, który go podaje, a usunięcie elementu usuwa jego blok. Tak samo działa nazwa linii.

Zmiana nazwy, której cofanie nie mogłoby odwrócić, jest odrzucana. Chodzi o zmianę na nazwę z bloku, której żaden element nie używa jako rodzaju, albo na nazwę używanego rodzaju, gdy jakiś blok podaje ten element.

## Co zawiera blok

Każdy wiersz bloku to `key value`. Klucze wymieniają [Klucze stylu elementów](element-style-keys.md) i [Klucze stylu linii](line-style-keys.md), a nieznane klucze są zachowywane. Blok zmienia tylko to, co ustawia: element zachowuje pozostałe kolory motywu i pogrubioną etykietę.

Wartość to ciąg, liczba, słowo, nazwa z kropkami albo, przy kluczu z kilkoma liczbami, liczby połączone przecinkami (`labelOffset 0, 10`). `true` i `false` są przechowywane jako `1` i `0`, tak jak zapisuje je draw.io. `1` lub `0` przy kluczu typu włącz/wyłącz to ostrzeżenie, które pokazuje właściwe słowo.

### `shape`

`shape` w bloku elementu podaje obrys: kształt podstawowy albo `alias:shape` (`style container { shape cylinder }`, `style review { shape c4:database }`).

- Blok, który podaje element, wygrywa z pozostałymi, a wszystkie wygrywają z kształtem rodzaju.
- W bloku `relationship` jest pomijany, z ostrzeżeniem.

### Ramka kontenera

Bloki dla rodzaju, który ma dzieci, zmieniają styl jego granicy: `fill`, `stroke`, `strokeWidth`, `dashed`, `rounded` i `fontColor`. Rogi ramki są zaokrąglone, chyba że `rounded` ma wartość `false` albo rodzaj rysuje w rogu ikonę, a `rounded` nie jest ustawione.

## Kolory

Te klucze przyjmują kolor:

| Gdzie                                     | Klucze                                                                          |
| ----------------------------------------- | ------------------------------------------------------------------------------- |
| Blok stylu                                | `fill`, `stroke`, `fontColor`, `bodyFill`, `iconBackground`                     |
| [Motyw](your-own-themes.md#klucze-motywu) | `background`, `boundary`, `boundaryText`, `surface`, `dividerFill`, `labelText` |

| Zapis                                                              | Czym jest                                                                   |
| ------------------------------------------------------------------ | --------------------------------------------------------------------------- |
| `"#dae8fc"`, `"#abc"`                                              | Zapis szesnastkowy                                                          |
| `"#dae8fc80"`, `"#abcd"`                                           | Zapis szesnastkowy z kanałem alfa                                           |
| `aliceblue`, `forestgreen`                                         | Jeden ze 148 nazwanych kolorów sieci WWW, małymi literami                   |
| `none`                                                             | Brak koloru: nic nie jest rysowane                                          |
| `rgb(…)`, `transparent`, `currentColor`, `inherit`                 | Przekazywane tak, jak zapisano                                              |
| `default`, `swimlane`, `fillColor`, `strokeColor`, `light-dark(…)` | Przekazywane tak, jak zapisano: to słowa, które draw.io zapisuje w imporcie |

SVG, PNG i PDF rysują każdą nazwę, a pokazują ją przyciski koloru. Uzupełnianie proponuje nazwy razem z ich zapisem szesnastkowym.

Każdy z tych zapisów wywołuje ostrzeżenie:

| Zapis                                                  | Co się dzieje                                                                                         |
| ------------------------------------------------------ | ----------------------------------------------------------------------------------------------------- |
| Nazwa zapisana inną wielkością liter, `ForestGreen`    | Mimo to jest rysowana. Ostrzeżenie pokazuje ją małymi literami, tak jak zapisują ją `print` i importy |
| Słowo, które nie nazywa żadnego koloru, `forrestgreen` | Ostrzeżenie podaje nazwę, o którą najpewniej chodziło: did you mean forestgreen?                      |
| Zapis szesnastkowy bez `#`, `"438dd5"`                 | Ostrzeżenie                                                                                           |
| Nazwa po `#`, `"#Orange"`, jak zapisuje ją PlantUML    | Ostrzeżenie                                                                                           |
| Kolor, który podaje adres, na przykład `url(…)`        | Nie jest rysowany                                                                                     |

Nazwa koloru to nie znacznik koloru: `fill red` to `#ff0000`, a `tag "red"` przyjmuje czerwony wygląd z motywu (zobacz [Gotowe style](predefined-styles.md)).

## Gdzie stoją te instrukcje

`style` i `theme` to instrukcje najwyższego poziomu, a `theme` może też stać w widoku. Wewnątrz `model { … }` są zwykłymi nazwami.

`print` zapisuje najpierw deklaracje motywów, potem wybrany motyw, potem [deklaracje rodzajów](your-own-kinds.md), a na końcu bloki stylu w kolejności, po jednym `key value` w wierszu.
