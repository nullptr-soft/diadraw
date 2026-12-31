# Co nowego

Co dodała każda wersja DiaDraw, od najnowszej, i co zmienić w diagramie zapisanym w starszej.

[Aplikacja internetowa](https://nullptr-soft.github.io/diadraw/app/) jest zawsze w najnowszej wersji. Aplikacja na komputer i wiersz poleceń są na [stronie wydań](https://github.com/nullptr-soft/diadraw/releases), na której nie ma każdej wersji. **Help ▸ About DiaDraw** pokazuje, którą masz.

## Otwieranie starszego diagramu

DiaDraw nie ma jeszcze wersji 1.0, więc jego język wciąż się zmienia.

### Co jest teraz błędem

Komunikat błędu pokazuje, co napisać, a reszta diagramu jest nadal rysowana. Wszystko to przyszło z wersją 0.0.27:

| Przedtem                                     | Teraz                                                                                                       |
| -------------------------------------------- | ----------------------------------------------------------------------------------------------------------- |
| `use "uml"`                                  | `import "uml"`                                                                                              |
| Kilka instrukcji w jednym wierszu            | [Jedna instrukcja w wierszu](../dsl/lines.md#4-jedna-instrukcja-w-wierszu)                                  |
| `tag "x"` pod elementem, bez wcięcia         | [Z wcięciem pod nim](../dsl/lines.md#2-głębszy-wiersz-ciągnie-instrukcję-dalej)                             |
| Element wewnątrz osoby, decyzji lub portu    | [Obok](../dsl/what-can-contain-other-elements.md)                                                           |
| `n = note "…"` w modelu                      | [Notatka w widoku](annotating-a-view.md)                                                                    |
| Pin lub punkt wejścia z `uml` sam dla siebie | [Wewnątrz swojej akcji lub stanu](uml.md#piny-punkty-wejścia-i-punkty-wyjścia)                              |
| Diagram zaimportowany z draw.io              | Zaimportuj go jeszcze raz albo przenieś wygląd do bloków stylu pod [`theme drawio`](themes.md#motyw-drawio) |

### Co jest rysowane inaczej

Tu nie ma błędów:

| Od        | Co                                            | Teraz                                                                                              |
| --------- | --------------------------------------------- | -------------------------------------------------------------------------------------------------- |
| 0.0.20    | Element bez własnego koloru                   | Jest szary, a nie indygo                                                                           |
| 0.0.27    | `exclude shop`                                | Obejmuje też [to, co jest wewnątrz `shop`](../dsl/views-and-scenarios.md#znika-też-to-co-w-środku) |
| 0.0.27    | `size shop 600, 400` na kontenerze            | [Daje mu co najmniej taki rozmiar](resize-and-rotate.md#zmiana-rozmiaru-kontenera)                 |
| 0.0.27    | Pin z `uml` wewnątrz akcji                    | [Leży na krawędzi](uml.md#piny-punkty-wejścia-i-punkty-wyjścia)                                    |
| Po 0.0.32 | `pin shop.db at 40, 40`                       | [Liczy od rogu `shop`](fixed-views.md#prostokąty-wewnątrz-kontenera), a nie strony                 |
| Po 0.0.32 | `rotate shop 90` na kontenerze                | [Obraca go](resize-and-rotate.md#obracanie-kontenera)                                              |
| Po 0.0.32 | Atrybuty elementu, który ma elementy w środku | [Są rysowane nad nimi](../dsl/compartments-and-ends.md#z-dziećmi-w-widoku)                         |

## Po 0.0.32

Jeszcze nie w wersji z numerem.

### Rozmieszczanie i grupowanie

| Nowość                                                                   | Przeczytaj                                                                 |
| ------------------------------------------------------------------------ | -------------------------------------------------------------------------- |
| Grupowanie kształtów, przenoszenie ich do grupy i z grupy, rozgrupowanie | [Grupowanie kształtów](grouping.md)                                        |
| Obracanie kontenera razem z zawartością                                  | [Obracanie kontenera](resize-and-rotate.md#obracanie-kontenera)            |
| Umieszczanie kształtów w jednej warstwie albo w pierwszej lub ostatniej  | [Wybór warstwy](moving.md#wybór-warstwy-z-menu)                            |
| Przesuwanie kształtu w górę i w dół w tekście                            | [Kolejność w tekście](moving.md#zmiana-kolejności-w-tekście)               |
| Przesuwanie widoku w górę i w dół wśród widoków                          | [Kolejność widoków](what-a-view-shows.md#kolejność-widoków)                |
| Ustalanie, w którym miejscu linia dochodzi do prostokąta                 | [Ustalone końce](fixed-views.md#gdzie-linia-dochodzi-do-prostokątów)       |
| Kończenie linii na innej linii                                           | [Kończenie linii na linii](reconnecting-lines.md#kończenie-linii-na-linii) |

### Tekst i właściwości

| Nowość                                                                            | Przeczytaj                                                     |
| --------------------------------------------------------------------------------- | -------------------------------------------------------------- |
| Przegląd i pięć samouczków w **Help ▸ Tutorials**                                 | [Samouczki w aplikacji](tutorials.md)                          |
| Edycja wielowierszowych etykiet na płótnie i w panelu **Properties**              | [Właściwości](element-properties.md)                           |
| Przyłączanie notatki przez upuszczenie i edycja jej całej w panelu **Properties** | [Adnotacje w widoku](annotating-a-view.md)                     |
| Zmiana nazwy i usuwanie motywu                                                    | [Motywy](themes.md#zmiana-nazwy-i-usuwanie-motywu)             |
| Edycja tytułu scenariusza                                                         | [Tytuł scenariusza](scenario-steps.md#tytuł-scenariusza)       |
| Usuwanie scenariusza razem z jego widokami                                        | [Usuwanie scenariusza](scenario-steps.md#usuwanie-scenariusza) |

Zmiana na płótnie zachowuje teraz komentarze i niedokończone wiersze w tekście.

### Język, import i eksport

| Nowość                                                                             | Przeczytaj                                                                                            |
| ---------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------- |
| `align`, `pin … first` i `pin … last` dla wszystkich elementów z danym znacznikiem | [Wskazówki, które wybierają po znaczniku](../dsl/semantics.md#wskazówki-które-wybierają-po-znaczniku) |
| Interfejsy komponentu jako lista w jego prostokącie                                | [Interfejsy jako listy](../dsl/provided-and-required-interfaces.md#interfejsy-jako-listy)             |
| Eksport do PDF bez okna drukowania przeglądarki                                    | [Eksport](exporting.md#pdf)                                                                           |
| Usuwanie właściwości, które zostawił import                                        | [Właściwości z importu](import-properties.md)                                                         |
| Diagramy stanów PlantUML w notacji UML                                             | [Import i eksport](import-export.md#plantuml)                                                         |

## Od 0.0.30 do 0.0.32

29 grudnia 2026.

- W panelu **Properties** wybiera się, [co pokazuje widok](what-a-view-shows.md#wybór-tego-co-pokazuje).
- W panelu **Properties** ustawia się [strzałkę linii](relationship-properties.md).

## 0.0.29

29 grudnia 2026. Prostokąt przeniesiony do kontenera jest [umieszczany przez układ](moving.md#gdzie-trafia-prostokąt).

## 0.0.27 i 0.0.28

29 grudnia 2026. Największa dotąd zmiana. Aplikacja na komputer to teraz [aplikacja internetowa we własnym oknie](install.md#aplikacja-na-komputer), na macOS, Linuksie i Windows, a starszych aplikacji dla poszczególnych systemów już nie ma.

### Płótno i VS Code

| Nowość                                                                  | Przeczytaj                                                                             |
| ----------------------------------------------------------------------- | -------------------------------------------------------------------------------------- |
| Płótno, **Add shape** i **Properties** w VS Code                        | [DiaDraw w VS Code](vscode.md)                                                         |
| Notatki, teksty, ramki i legendy w **Add shape**                        | [Dodawanie](annotating-a-view.md#dodawanie)                                            |
| Strzałka od notatki                                                     | [Rysowanie strzałki](annotating-a-view.md#rysowanie-strzałki)                          |
| Układ widoku, jego kierunek i odstępy ustawiane w panelu **Properties** | [Układy](layouts.md#ustawianie-układu-z-płótna)                                        |
| Usuwanie kształtu z jednego widoku lub dodawanie go do jednego          | [Co pokazuje widok](what-a-view-shows.md#usuwanie-kształtu-z-jednego-widoku)           |
| Upuszczanie prostokąta do każdego prostokąta, który może go mieścić     | [Przenoszenie prostokąta do kontenera](moving.md#przenoszenie-prostokąta-do-kontenera) |

### Język

| Nowość                                                       | Przeczytaj                                                      |
| ------------------------------------------------------------ | --------------------------------------------------------------- |
| Model w kilku plikach                                        | [Modele w kilku plikach](../dsl/models-in-several-files.md)     |
| Kolory podawane z nazwy, z ostrzeżeniem o nieznanej          | [Kolory](../dsl/styles-and-themes.md#kolory)                    |
| `labelAt`: etykieta na początku, w środku lub na końcu linii | [Klucze stylu linii](../dsl/line-style-keys.md)                 |
| `kindText`: ukrywa `[Container]` pod nazwą                   | [Wygląd jednego elementu](element-look.md)                      |
| Motyw, który rysuje tak jak draw.io, dla importów z niego    | [Motyw draw.io](themes.md#motyw-drawio)                         |
| Ostrzeżenie o wskazówce układu, której nie można spełnić     | [Wskazówki nadal działają](layouts.md#wskazówki-nadal-działają) |

## Od 0.0.24 do 0.0.26

24 grudnia 2026.

- Nowy wygląd aplikacji i jej okien oraz jedno okno **Export** dla jednego widoku albo wszystkich.
- [Tytuł i opis](element-properties.md#tytuł-i-opis-modelu) modelu.
- Linie wychodzące z jednego portu już się nie krzyżują.

## Od 0.0.20 do 0.0.23

23 grudnia 2026.

| Nowość                                                      | Przeczytaj                                                          |
| ----------------------------------------------------------- | ------------------------------------------------------------------- |
| Sprawdzanie, czy widok trzyma się jednej notacji            | [Sprawdzanie notacji widoku](notation-check.md)                     |
| Prowadnice, które wyrównują przeciągany prostokąt do innych | [Prowadnice wyrównania](alignment-guides.md)                        |
| Interfejsy UML jako kula i gniazdo                          | [Łączenie gniazda z kulą](relationships.md#łączenie-gniazda-z-kulą) |
| Diagram sekwencji z menu widoków                            | [Edycja kroków diagramu sekwencji](scenario-steps.md)               |
| Proste linie                                                | [Prowadzenie linii](line-styles.md#prowadzenie-linii)               |
| Linie na jednym torze rysowane obok siebie                  | [Linie na jednym torze](../dsl/routes.md#linie-na-jednym-torze)     |

## Od 0.0.17 do 0.0.19

20 i 21 grudnia 2026.

| Nowość                                                                          | Przeczytaj                                                                 |
| ------------------------------------------------------------------------------- | -------------------------------------------------------------------------- |
| Pasek menu i pasek narzędzi zamiast wstążki                                     | [Przegląd aplikacji](tour.md)                                              |
| **Add shape** przeszukuje wszystkie biblioteki i otwiera się klawiszami Shift+A | [Dodawanie kształtu](tour.md#dodawanie-kształtu)                           |
| Tekst oznacza to, co zaznaczono na płótnie, i odwrotnie                         | [Jeden diagram, dwie strony](tour.md#jeden-diagram-dwie-strony)            |
| **Present** pokazuje diagram na pełnym ekranie                                  | [Prezentowanie](panels.md#prezentacja)                                     |
| Gotowe style nadawane przez znacznik                                            | [Gotowe style](../dsl/predefined-styles.md)                                |
| Przesuwanie i usuwanie notatek, tekstów, ramek i legend na płótnie              | [Przesuwanie](annotating-a-view.md#przesuwanie-zmiana-rozmiaru-i-usuwanie) |
| Przeciągnięcie wzdłuż rzędu zapisuje `order`                                    | [Ustawianie względem sąsiadów](moving.md#ustawianie-względem-sąsiadów)     |
