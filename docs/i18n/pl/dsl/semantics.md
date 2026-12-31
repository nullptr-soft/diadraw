# Semantyka

Co oznacza każda instrukcja i jakie zasady obowiązują wszędzie tam, gdzie pisze się klauzulę.

| Temat                                              | Zobacz                                                       |
| -------------------------------------------------- | ------------------------------------------------------------ |
| Rodzaje wbudowane i jaka może być nazwa rodzaju    | [Rodzaje elementów](element-kinds.md)                        |
| Rodzaje C4, UML, BPMN i pozostałych bibliotek      | [Rodzaje z wbudowanych bibliotek](built-in-library-kinds.md) |
| Jak rysuje się te rodzaje                          | [Co rysują wbudowane biblioteki](library-drawings.md)        |
| Jak rysuje się element z dziećmi i jaki ma rozmiar | [Granice](boundaries.md)                                     |
| Co obraca `rotate`                                 | [Obrócone elementy](turned-elements.md)                      |
| Skąd liczy się punkt wewnątrz kontenera            | [Przypięcia wewnątrz kontenera](pins-inside-a-container.md)  |

## Co oznacza każda instrukcja

### Model i jego elementy

| Piszesz                              | To znaczy                                                                                        |
| ------------------------------------ | ------------------------------------------------------------------------------------------------ |
| `model "Shop" description "…"`       | Jak nazywa się model i czego dotyczy                                                             |
| `web = container "Web app"` w `shop` | Element o identyfikatorze `shop.web`, rodzaju `container` i etykiecie `Web app`, wewnątrz `shop` |
| Bez etykiety                         | Etykietą jest nazwa elementu, `web`                                                              |
| `description`                        | Dłuższy tekst o elemencie. W relacji jest pomijany, z ostrzeżeniem                               |
| `classifier`, `tag`                  | Jego klasyfikatory i znaczniki, w kolejności zapisu                                              |
| `prop "k" "v"`                       | Właściwość elementu lub relacji                                                                  |
| `group "Build" { … }`                | Grupa elementów, które są w środku                                                               |
| `attribute "x"` pod elementem        | Wiersz przegródki `attribute` elementu                                                           |

Nazwa rodzaju nie jest identyfikatorem, więc żaden element, linia ani scenariusz nie może nazywać się jak rodzaj: zobacz [Nazwa rodzaju nie jest identyfikatorem](element-kinds.md#nazwa-rodzaju-nie-jest-identyfikatorem).

### Relacje i scenariusze

| Piszesz                           | To znaczy                                                                                                    |
| --------------------------------- | ------------------------------------------------------------------------------------------------------------ |
| `a -> b "label"`                  | Relacja o identyfikatorze `a->b` (`a->b#2`, `#3`, … dla powtórzeń)                                           |
| `pay = a -> b`                    | Relacja o identyfikatorze `pay`                                                                              |
| `a.http -> b`                     | Z `http = port` w `a`: linia kończy się na tym porcie, na krawędzi `a` (zobacz [Porty](ports-and-groups.md)) |
| `login = scenario "Log in" { … }` | Scenariusz o identyfikatorze `login`. W elemencie `shop` identyfikatorem jest `shop.login`                   |

### Widoki

| Piszesz                     | To znaczy                                                                                             |
| --------------------------- | ----------------------------------------------------------------------------------------------------- |
| `view v of shop`            | Widok dzieci elementu `shop`                                                                          |
| `view v of login`           | Widok scenariusza `login`, rysowany jako diagram sekwencji albo na prostokątach                       |
| `include *`                 | Każdy element w zakresie. Brak `include` znaczy to samo, a w widoku scenariusza każdego uczestnika    |
| `include **`                | W `view … of x`: `*`, `x` jako obrys oraz elementy z linią do `x` lub czegokolwiek w nim albo od nich |
| `include container tag "x"` | Elementy w zakresie, które mają ten rodzaj i ten znacznik                                             |
| `notation er:chen`          | Notacja, w której rysowany jest widok                                                                 |

### Układ i wskazówki

| Piszesz                                        | To znaczy                                                                                                                                                                      |
| ---------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `layout …`                                     | Algorytm, kierunek i odstępy widoku: zobacz [Układ](#układ)                                                                                                                    |
| `layout of api direction right`                | Dzieci `api` i ich dzieci biegną w prawo (widoki warstwowe)                                                                                                                    |
| `pin a below b`                                | `a` jest pod `b`                                                                                                                                                               |
| `pin a b first`, `pin c last`                  | W pierwszej (lub ostatniej) warstwie swojego kontenera albo rzędu siatki torów (widoki warstwowe)                                                                              |
| `pin a at 10, 20 size 120, 60`                 | Pozycja i, jeśli chcesz, rozmiar. W kontenerze liczy się [od jego rogu](pins-inside-a-container.md)                                                                            |
| `route a -> b via 1, 2 from … to …`            | Zgięcia linii oraz miejsca, w których wychodzi i wchodzi: punkt każdego prostokąta, od 0 do 1 w prawo i od 0 do 1 w dół                                                        |
| `size a 200, 80`                               | Rozmiar elementu w tym widoku, zachowany w każdym układzie. Dla kontenera [najmniejszy, jaki zajmuje](boundaries.md#rozmiar-kontenera)                                         |
| `rotate a 30`                                  | Obrócony o 30° zgodnie z ruchem wskazówek zegara wokół środka, [ze wszystkim, co jest w nim narysowane](turned-elements.md)                                                    |
| `connector "A" a -> b`                         | Linia rysowana jako para łączników albo z łącznikiem do innej strony na jednym końcu                                                                                           |
| `align a b`                                    | W jednej linii w poprzek przepływu: jedna warstwa w widoku warstwowym, w którąkolwiek stronę biegnie                                                                           |
| `align a b horizontally`                       | W rzędzie (albo z `vertically` w kolumnie)                                                                                                                                     |
| `align tag "db"`, `pin database tag "db" last` | `align` lub `pin` elementów z tym znacznikiem albo tego rodzaju i z tym znacznikiem: zobacz [Wskazówki, które wybierają po znaczniku](#wskazówki-które-wybierają-po-znaczniku) |
| `order a b c`                                  | Kolejność elementów. W sekwencji kolejność linii życia                                                                                                                         |

#### Wskazówki, które wybierają po znaczniku

`align` oraz `pin … first` lub `last` przyjmują wśród nazw `tag "db"` albo rodzaj i znacznik (`database tag "db"`). Wybiera to elementy z tym znacznikiem, które rysuje widok, na każdym poziomie, w kolejności deklaracji:

- Element z tym znacznikiem narysowany później dołącza do linii bez żadnej zmiany.
- Port ani obrys sąsiada nie jest wybierany.
- W `align` nie jest wybierane nic, co jest wewnątrz innego elementu tej linii lub wokół niego, bo oba nie mogą stać w jednej linii.
- Nazwa tuż przed `tag` jest czytana jako jego rodzaj, więc samodzielny znacznik stoi przed nazwami: `pin tag "db" cache last`.
- Rodzaj wymaga tu znacznika: `align database` to błąd. `include database` wybiera każdą bazę danych, ale wiersz, który ustawia prostokąty, mówi, które to mają być.
- Selektor, który nic nie dodaje do swojego wiersza, daje ostrzeżenie, podobnie jak `align`, w którym został jeden element.
- Znaczniki w wierszach jednego widoku wybierają łącznie najwyżej 100 000 elementów. Element liczy się raz dla każdego wiersza, który go wybiera, a wiersz ponad limit niczego nie ustawia i daje ostrzeżenie.

Przeciągnięcie elementu wybranego przez selektor zapisuje w jego miejsce nazwy pozostałych, więc wiersz mówi to, co jest narysowane.

### Motywy, rodzaje i style

| Piszesz                              | To znaczy                                   |
| ------------------------------------ | ------------------------------------------- |
| `theme dark`                         | Motyw dokumentu, a w widoku motyw widoku    |
| `theme brand extends dark { … }`     | Własny motyw, zbudowany na `dark`           |
| `kind phase = process { … }`         | Własny rodzaj, zbudowany na `process`       |
| `style container { fill "#438dd5" }` | Wygląd każdego elementu rodzaju `container` |

### Dekoracje

| Piszesz                            | To znaczy                                                   |
| ---------------------------------- | ----------------------------------------------------------- |
| `note n "x" right of a`            | Notatka o nazwie `n`, na prawo od `a`                       |
| `note "x" right of a size 200, 80` | To samo z rozmiarem. Bez `size` jest tak duża jak jej tekst |
| `box "x" around a b`               | Ramka wokół `a` i `b`                                       |
| `legend below a`                   | Legenda pod `a`                                             |
| `memo -> a`                        | Strzałka od notatki `memo` do `a`                           |

Co program znajduje pod każdą z tych instrukcji, mówi [Kod DiaDraw](../guide/code.md#nazwy-w-modelu).

## Układ

Algorytm układu to jeden z: `layered` (domyślny), `tree`, `grid`, `radial`, `force`, `fixed` i `sequence` (co robi każdy z nich, mówi [przewodnik po edytorze](../guide/layouts.md)). Każda inna nazwa zostaje w tekście, ale działa wtedy silnik warstwowy, z ostrzeżeniem w wierszu `layout`.

Każda część `layout` jest opcjonalna, byle jedna była zapisana:

| Część       | Bez niej                                                  |
| ----------- | --------------------------------------------------------- |
| Algorytm    | `sequence` w widoku scenariusza, `layered` w każdym innym |
| `direction` | `down`                                                    |
| `spacing`   | Odstęp dobiera silnik                                     |

`diadraw format`, płótno i importy pomijają wartości domyślne, a widok z samymi domyślnymi nie dostaje wiersza `layout`. Zapisanie wartości domyślnej znaczy to samo.

`sequence` nie przyjmuje ani kierunku, ani odstępu. Każdy z nich, z wyjątkiem `direction down`, daje tam ostrzeżenie.

## Klauzula zapisana dwa razy

Klauzula, która przyjmuje jedną wartość, zapisana dwa razy daje ostrzeżenie przy późniejszej, a wygrywa ostatnia poprawna wartość. Zasada jest wszędzie taka sama:

| Gdzie                                                 | Klauzule, które przyjmują jedną wartość                                                       |
| ----------------------------------------------------- | --------------------------------------------------------------------------------------------- |
| Element                                               | `description` i `on`                                                                          |
| Element lub linia                                     | `in` oraz `prop` z jednym kluczem                                                             |
| Koniec linii                                          | Każdy fakt podany dla tego końca                                                              |
| Fakt rodzaju z biblioteki                             | Fakt, któremu jego rodzaj daje jedną wartość: wszystkie oprócz `elements`                     |
| Blok `style`, treść rodzaju, motyw i wygląd dekoracji | Klucz ustawiony dwa razy                                                                      |
| Model                                                 | Jego tytuł i `description`, w jednym nagłówku `model` albo w kilku blokach `model`            |
| Dokument                                              | Jego `theme`                                                                                  |
| Widok                                                 | `layout`, `theme`, `notation` i `autonumber` oraz `direction` lub `spacing` w jednym `layout` |
| Widok, dla jednego elementu                           | `pin … at`, `size`, `rotate`, `layout of` albo `pin … first` lub `last`                       |
| Widok, dla jednej linii                               | `route` lub `connector`                                                                       |

Druga klauzula `source` lub `target` też daje ostrzeżenie i dodaje swoje fakty do faktów tego końca.

`size` i `pin … at … size` dla jednego elementu oba nadają mu rozmiar, co też daje ostrzeżenie. Decyduje wtedy układ, a nie kolejność: układ `fixed` rysuje rozmiar z przypięcia, pozostałe ten z `size`.

### Wartość, której klauzula nie przyjmuje

Wartość, której klauzula nie przyjmuje i o której mówi osobny komunikat, nie zastępuje poprawnej zapisanej przed nią:

- Po `trigger timer` i `trigger timr`, słowie, którego rodzaj nie wymienia, zdarzenie jest licznikiem czasu.
- Po `layout tree` i `layout treee` widok jest ułożony jako drzewo.

To samo dotyczy:

- Nieznanego `theme` oraz motywu lub notacji, których biblioteka nie ma.
- `notation`, której aliasu nie deklaruje żaden `import`.
- Wartości stylu, której jej klucz nie przyjmuje: `fontSize big`.
- `on` lub `in`, które nie podaje elementu, jaki może przyjąć.
- Wartości faktu w cudzysłowie tam, gdzie rodzaj przyjmuje słowo, albo odwrotnie.

Ostrzeżenie przy późniejszej klauzuli mówi wtedy, żeby jedną usunąć. Gdy żadna wartość nie jest poprawna, zostaje ostatnia, tak jak zostałaby zapisana sama.

### Klauzule, które dodają

Klauzule, które dodają, a nie ustawiają, można powtarzać dowolnie:

- `tag`, `classifier`, `qualifier` i fakt `elements`
- wiersze przegródki
- `include` i `exclude`
- wskazówki, które umieszczają element względem innych: `pin … below`, `align` i `order`

`pin … first` lub `last` podaje element raz. Jeśli późniejszy wiersz znów przypina go jako pierwszy lub ostatni, daje ostrzeżenie i wygrywa późniejszy wiersz.
