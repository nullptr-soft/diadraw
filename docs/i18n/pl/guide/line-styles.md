# Zakończenia i style linii

Strzałka relacji (`->`, `->>`, `<->`) daje zwykły wygląd: linię ciągłą lub kreskowaną z wypełnionym grotem. W notacji takiej jak UML albo model encji i związków zakończenia i sama linia mają znaczenie, a wybiera je styl.

```diadraw example
style places { startArrow ERmandOne endArrow ERzeroToMany }
style notifies { dashed true dashPattern "1 3" endArrow open }

model {
  customer = process "Customer"
  order = process "Order"
  places = customer -> order "places"
  notifies = order -> customer "notifies"
}
```

Rodzaj relacji wnosi własną notację, jak w `book -[uml:inherits]-> item` (zobacz [Rodzaje relacji](../dsl/relationship-kinds.md)). Ta strona dotyczy wszystkich innych linii.

## Wybieranie ich w aplikacji

Zaznacz linię. Panel Properties pokazuje jej wygląd w sekcji **Connection style**, a każde pole w niej zapisuje jeden lub dwa klucze stylu linii.

| Pole                             | Co wybiera                                                                                                      | Jaki klucz zapisuje      |
| -------------------------------- | --------------------------------------------------------------------------------------------------------------- | ------------------------ |
| **Line**                         | Kolor                                                                                                           | `stroke`                 |
| **Line width**                   | Grubość linii                                                                                                   | `strokeWidth`            |
| **Line pattern**                 | Ciągła, kreskowana, kropkowana, krótkie lub długie kreski, kreska z kropką albo kreska z dwiema kropkami        | `dashed`, `dashPattern`  |
| **Double line**                  | Dwie cienkie linie zamiast jednej                                                                               | `double`                 |
| **Routing**                      | Jak linia biegnie między końcami (zobacz [Prowadzenie linii](#prowadzenie-linii))                               | `edgeStyle`              |
| **Corners**                      | Ostre, zaokrąglone albo gładka krzywa przez punkty zgięcia                                                      | `rounded`, `curved`      |
| **Source**, **Target**           | Zakończenie po każdej stronie, z czterech grup: Arrows, Shapes, Lines i Crow's foot                             | `startArrow`, `endArrow` |
| **Filled start**, **Filled end** | Bez zaznaczenia trójkąt, romb, kółko lub kwadrat jest pusty w środku. Widać je, gdy to zakończenie jest wybrane | `startFill`, `endFill`   |

Pole zapisuje swój klucz w bloku stylu, który wymienia linię (`style places { … }`), a resztę tekstu zostawia bez zmian. Powrót do wartości domyślnej usuwa klucz.

Do tego linia potrzebuje nazwy. Linia bez niej dostaje ją, gdy pierwszy raz nadajesz jej styl, z etykiety albo z końców (`customer_order`), a jej `route` używa nowej nazwy. Aby wybrać nazwę samodzielnie, najpierw wpisz ją w polu **Name** w sekcji **Advanced**.

## Zapisywanie ich w tekście

Te same klucze trafiają do bloku stylu, który wymienia linię, jak w przykładzie powyżej. Aby nadać styl wszystkim liniom danego rodzaju lub ze znacznikiem, podaj zamiast tego rodzaj lub znacznik (zobacz [Style i motywy](styles-and-themes.md)):

```
style relationship async { dashed true dashPattern "1 3" endArrow open }
style relationship tag "legacy" { stroke "#999999" }
```

Linia zaimportowana z draw.io bierze wygląd z bloku swojego znacznika, na przykład `style relationship tag "black line" { … }`.

### Zakończenia

`startArrow` i `endArrow` przyjmują te wartości. To nazwy z draw.io, więc diagram importowany z draw.io zachowuje swoje zakończenia.

| Wartość                                 | Jak jest rysowana                   | Typowe użycie                                  |
| --------------------------------------- | ----------------------------------- | ---------------------------------------------- |
| `classic`                               | Strzałka                            | Wywołanie lub zależność (zakończenie domyślne) |
| `block`                                 | Trójkąt                             | Dziedziczenie UML (pusty, `endFill false`)     |
| `open`                                  | Otwarta strzałka                    | Zależność UML, komunikat                       |
| `async`, `openAsync`                    | Pół strzałki, otwarte pół strzałki  | Komunikat asynchroniczny                       |
| `doubleBlock`                           | Podwójny trójkąt                    | Przepływ szybki lub priorytetowy               |
| `diamond`                               | Romb                                | Kompozycja UML (wypełniony), agregacja (pusty) |
| `oval`                                  | Kółko                               | Punkt połączenia                               |
| `box`                                   | Kwadrat                             | Port lub kwalifikator                          |
| `circlePlus`                            | Kółko z plusem                      | Zawieranie w UML                               |
| `halfCircle`                            | Gniazdo                             | Wymagany interfejs                             |
| `baseDash`, `dash`, `cross`             | Kreska poprzeczna, ukośnik, krzyżyk | Zatrzymanie, przerwa, przepływ zabroniony      |
| `ERone`, `ERmandOne`, `ERzeroToOne`     | Kurza stopka: jeden                 | Jeden, dokładnie jeden, zero lub jeden         |
| `ERmany`, `ERoneToMany`, `ERzeroToMany` | Kurza stopka: wiele                 | Wiele, jeden lub wiele, zero lub wiele         |
| `none`                                  | Nic                                 | Linia bez kierunku                             |

Bez `endArrow` linia kończy się strzałką. Bez `startArrow` nie ma zakończenia na początku, chyba że zapisano ją jako `<->`. `startFill false` i `endFill false` sprawiają, że kształt jest pusty w środku.

### Linia

| Klucz               | Skutek                                                                             |
| ------------------- | ---------------------------------------------------------------------------------- |
| `dashed true`       | Kreskuje linię, tak jak robi to `->>`                                              |
| `dashPattern "1 3"` | Kreski: `1 3` to kropki, `3 3` krótkie, `12 6` długie, a `8 3 1 3` kreska z kropką |
| `double true`       | Dwie linie z kolorem tła strony między nimi                                        |
| `strokeWidth 2`     | Grubość, domyślnie 1.25                                                            |
| `stroke "#999999"`  | Kolor                                                                              |
| `rounded true`      | Zaokrąglone narożniki                                                              |
| `curved true`       | Gładka krzywa przez punkty zgięcia                                                 |

Trzy z nich zależą od czegoś jeszcze:

- `dashPattern` widać tylko na linii kreskowanej. Pole **Line pattern** w aplikacji ustawia oba klucze.
- `rounded` i `curved` widać tylko tam, gdzie linia się zgina: pod kątem prostym, wokół prostokątów, wzdłuż `route` albo na krótkich odcinkach linii Straight+.
- Przerwa w linii podwójnej ma kolor strony także tam, gdzie linia przecina wypełnioną grupę lub kontener.

### Prowadzenie linii

`edgeStyle` wybiera, jak biegnie linia. Bez niego prowadzi ją układ.

| `edgeStyle`           | W aplikacji                   | Jak biegnie linia                                                                   |
| --------------------- | ----------------------------- | ----------------------------------------------------------------------------------- |
| nieustawiony          | Domyślnie                     | Tak, jak prowadzi ją układ                                                          |
| `none`                | Straight                      | Jedną prostą linią przez punkty zgięcia                                             |
| `perpendicular`       | Straight+ (prostopadłe końce) | Prosto, między dwoma krótkimi odcinkami prostopadłymi do boków, na których są końce |
| `orthogonalEdgeStyle` | Right angles                  | Pod kątem prostym                                                                   |

```diadraw example
style direct { edgeStyle none }
style square { edgeStyle perpendicular }
style angled { edgeStyle orthogonalEdgeStyle }

model {
  order = process "Order"
  stock = process "Stock"
  invoice = process "Invoice"
  parcel = process "Parcel"
  direct = order -> stock "Straight"
  square = order -> invoice "Straight+"
  angled = order -> parcel "Right angles"
}

view routing {
  include *
  layout fixed
  pin order at 0, 120
  pin stock at 320, 0
  pin invoice at 320, 190
  pin parcel at 320, 340
}
```

Linia Straight+ biegnie 16 pikseli prosto od każdego końca, a potem łączy oba odcinki jednym prostym, przez punkty zgięcia, jeśli je ma. To, skąd wychodzi krótki odcinek, zależy od końca:

| Koniec jest na                          | Skąd wychodzi jego odcinek                                                  |
| --------------------------------------- | --------------------------------------------------------------------------- |
| Prostokącie                             | Ze środka boku, który przecina linia od środka prostokąta do drugiego końca |
| Końcu ustalonym (`route … from … to …`) | Prostopadle do najbliższego boku                                            |
| Porcie                                  | Prostopadle do boku, na którym leży port                                    |

Niektóre linie są rysowane inaczej:

- W widoku rozmieszczanym automatycznie linia Straight lub Straight+ jest rysowana od miejsc, w których umieszczono jej końce, i nie omija innych prostokątów.
- Linia do samej siebie albo do wiersza tabeli zachowuje własną trasę.
- Gdyby krótki odcinek przy porcie miał przeciąć właściciela portu, linia obchodzi go między swoimi odcinkami, chyba że nadano jej punkty zgięcia.
- Drugi koniec takiej linii, przy prostokącie, zajmuje bok, do którego prowadzi najkrótsza droga wokół, chyba że ustala go `route` albo prostokąt jest obrócony.

## Do draw.io i z powrotem

| Co                                              | Eksport do draw.io                                                                              | Import z draw.io                                                             |
| ----------------------------------------------- | ----------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------- |
| Zakończenia, `dashPattern`, `curved`, `rounded` | Trafiają tam razem z linią                                                                      | Przychodzą                                                                   |
| `double`                                        | Jest pomijane: podwójna linia w draw.io to inny rodzaj linii, bez grotów                        | Podwójna linia z draw.io (`shape=link`) przychodzi jako `double`, bez grotów |
| Straight+                                       | Końce krótkich odcinków są zapisywane jako punkty pośrednie, więc draw.io rysuje linię tak samo | Te punkty są z powrotem usuwane                                              |

Podwójna linia zaimportowana z draw.io wraca tam taka, jaka przyszła, chyba że zaimportowano ją bez właściwości draw.io. Na linii ER podwójna linia w draw.io oznacza udział obowiązkowy, który rysuje notacja ER.
