# Notatki i dekoracje

Notatki, wolny tekst, ramki, legendy i strzałki między nimi należą do jednego widoku, a nie do modelu: opisują diagram, nie dodając do niego elementów, więc inne widoki tego samego modelu pozostają czyste.

```
view checkout of shop {
  include *
  layout direction right
  text "Checkout, container level" { fontSize 18 bold true }
  note consistency "Orders are eventually consistent" below db
  note "Owned by team Web" left of web
  box pci "PCI scope" around api db
  note "Check the cache TTL"
  note "Draft" at 40, -80 size 160, 60
  note "Two people review each change" right of web size 120, 90
  note legacy "Legacy: remove in Q3" below db {
    fill "#fee2e2"
    stroke "#dc2626"
  }
  legend below db
  consistency -> api
}
```

| Pozycja                                             | Co to jest                                                                                |
| --------------------------------------------------- | ----------------------------------------------------------------------------------------- |
| `note [name] "text" [anchor] [size] [{ look }]`     | notatka; przyłączona do elementu dostaje kreskowaną linię                                 |
| `text [name] "text" [anchor] [size] [{ look }]`     | wolny tekst, tytuł lub podpis                                                             |
| `box [name] ["label"] around a b … [{ look }]`      | kreskowana, zaokrąglona ramka wokół prostokątów elementów, z etykietą w lewym górnym rogu |
| `box [name] ["label"] at X, Y size W, H [{ look }]` | ramka o stałych współrzędnych                                                             |
| `legend [name] [anchor] [size] [{ look }]`          | legenda tego, co rysuje widok ([niżej](#legenda))                                         |
| `[name =] end -> end [{ look }]`                    | linia od dekoracji do elementu lub innej dekoracji ([Strzałki](decoration-arrows.md))     |

## Gdzie staje dekoracja

Kotwica to `below`, `above`, `left of` lub `right of` elementu widoku albo `at X, Y`. Bez kotwicy teksty układają się nad diagramem, a notatki i legendy w kolumnie po jego prawej stronie.

Dekoracje są rozmieszczane po ułożeniu diagramu, więc nigdy nie przesuwają elementów. Ta, która zakryłaby prostokąt, etykietę relacji lub inną notatkę, odsuwa się dalej od swojego elementu.

## Jaki ma rozmiar

Rozmiar to `size W, H`, po kotwicy albo bez niej. `note "Hi" right of api size 200, 80` stoi obok swojego elementu w tym rozmiarze. Obie liczby są większe od 0.

| Bez podanego rozmiaru    | Jaki ma rozmiar                                               |
| ------------------------ | ------------------------------------------------------------- |
| Notatka                  | Taki, jakiego potrzebuje jej tekst, zawijany przy 200 px      |
| Tekst                    | Taki jak jego tekst                                           |
| Legenda                  | Taki jak jej wiersze                                          |
| Ramka `around` elementów | Taki, jakiego one potrzebują: nie przyjmuje własnego rozmiaru |

Ramka `at X, Y` zawsze ma rozmiar.

## Nazwy

Nazwa jest opcjonalna i musi być niepowtarzalna w widoku. Dzięki niej zmiany i programy korzystające z DiaDraw mogą wskazać dekorację:

| W pliku SVG                 | Zawartość                                                                              |
| --------------------------- | -------------------------------------------------------------------------------------- |
| `data-name`                 | nazwa dekoracji                                                                        |
| `data-decoration="<index>"` | indeks dekoracji; ma go każda dekoracja                                                |
| `class`                     | `dd-decoration` i jedna z klas `dd-note`, `dd-text`, `dd-box`, `dd-legend`, `dd-arrow` |

Nazwa dekoracji, która jest też identyfikatorem elementu, wywołuje ostrzeżenie. `note customer "VIP"` to wolna notatka o nazwie `customer`, a ostrzeżenie pokazuje `note "VIP" below customer`, które ją przyłącza.

### Słowa, które są też nazwami

`note`, `text`, `box`, `legend` i `around` to kontekstowe słowa kluczowe: elementy nadal mogą nosić nazwy `text`, `box`, `legend` i `around`. Element nie może nazywać się `note`, bo to także podstawa rodzajów rysowanych jako notatka.

Na liście nazw każde z nich jest nazwą (`include api legend db`), bo lista kończy się razem ze swoim wierszem, a dekoracja zaczyna własny.

Wewnątrz scenariusza `note "…" over …` i `note "…" left of …` to kroki, a nie dekoracje.

## Wygląd

Wygląd to blok wpisów `key value`, takich jak w bloku stylu, w wierszu dekoracji albo po jednym w wierszu. Przyjmuje `fill`, `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded`, `opacity`, `fontColor`, `fontSize`, `bold`, `italic`, `align` i `verticalAlign`.

- Ramki są kreskowane, chyba że podasz `dashed false`.
- Każdy inny klucz wywołuje ostrzeżenie i jest pomijany, bo dekoracja go nie rysuje.
- `fontStyle` zawierający pogrubienie lub kursywę wywołuje ostrzeżenie, bo dekoracja zapisuje je jako `bold true` i `italic true`.
- Pogrubienie i kursywa z `fontStyle` są odczytywane jako te klucze, a pozostałe jego bity zostają w `fontStyle`.
- DiaDraw zapisuje wygląd w wierszu dekoracji, dopóki ten wiersz mieści się w 100 kolumnach, a dłuższy zapisuje po jednym kluczu w wierszu.
- Dekoracja bez własnego wyglądu zostaje jednym wierszem.

### Wygląd wszystkich notatek

Wygląd wszystkich notatek naraz pochodzi z motywu, z jego reguły `style note`. Blok `style note` w dokumencie nadaje styl elementom tych rodzajów, które dokument buduje na note (`kind remark = note { }`), a nie tym notatkom, i ostrzega, gdy takich elementów nie ma.

### Wygląd zapisany jako ciąg

`style "…"` przy dekoracji to błąd:

| Zapis                                                                     | Błąd                                 |
| ------------------------------------------------------------------------- | ------------------------------------ |
| `text "Title" style "fontSize=18;fontStyle=1"`                            | pokazuje `{ fontSize 18 bold true }` |
| Ciąg i blok                                                               | mówi, żeby usunąć ciąg               |
| Ciąg bez żadnego klucza, który dekoracja rysuje (`style "shape=hexagon"`) | mówi, żeby go usunąć                 |

Blok pokazywany w błędzie zawiera tylko klucze, które dekoracja rysuje, więc `shape=…` z ciągu do niego nie przechodzi.

## Na płótnie

Dekorację zaznacza się kliknięciem, tak jak element, a Delete usuwa jej wiersz. Ramkę zaznacza kliknięcie w jej wnętrzu, w miejscu, w którym nie ma nic mniejszego.

| Gest                                                                                      | Do czego służy                                                                                                               |
| ----------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------- |
| Przeciągnięcie notatki, tekstu, legendy lub ramki umieszczonej `at X, Y`                  | Przypina ją tam, gdzie zostanie upuszczona: jej kotwicą staje się `at X, Y`, czyli jej lewy górny róg w liczbach całkowitych |
| Upuszczenie notatki, tekstu lub legendy na element                                        | Zamiast tego przyłącza ją do niego: jej kotwicą staje się ten bok elementu, przy którym jest wskaźnik                        |
| Przeciągnięcie rogu zaznaczonej notatki, tekstu, legendy lub ramki umieszczonej `at X, Y` | Zapisuje po kotwicy jej `size W, H` w liczbach całkowitych                                                                   |
| Podwójne kliknięcie rogu                                                                  | Usuwa ten rozmiar, ale nie rozmiar ramki                                                                                     |

- Dekoracja przeciągnięta w inne miejsce zachowuje swój rozmiar i wygląd.
- Notatka przypięta w punkcie nie jest już przyłączona: nie ma kreskowanej linii i zostaje po usunięciu elementu.
- Przy upuszczeniu na port liczy się krawędź, na której jest port, a na wiersz tabeli jego lewa lub prawa strona.
- Do elementu, w którego wnętrzu są narysowane inne, przyłącza tylko upuszczenie na jego krawędź. Przytrzymanie ⌘ (Ctrl w systemach Linux i Windows) przy upuszczaniu zawsze przypina.
- Ramka `around` elementów idzie za nimi i nie da się jej przeciągnąć, tak samo jak strzałki.
- Przeciągnięcie rogu zachowuje kotwicę, tylko dekoracja umieszczona `at X, Y` dostaje nowy lewy górny róg.
- Usunięcie elementu usuwa dekoracje, które są do niego przyłączone lub go obejmują, oraz strzałki, które kończą się na nim lub na jednej z nich.

## Legenda

Legenda objaśnia widok i powstaje z tego, co widok rysuje, więc nigdy się nie dezaktualizuje. Nie ma własnego tekstu: pod nagłówkiem „Legend” wymienia wiersze, każdy z próbką narysowaną tak, jak rysuje ją widok.

```
view containers of shop {
  include **
  legend key below db { fontSize 12 }
}
```

Próbka ma motyw widoku i reguły stylu dokumentu, ale bez wiersza z typem C4, bo mówi o nim etykieta obok.

### Co wymienia

| Wiersz dla                                                                    | Etykieta                                                                                                                |
| ----------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------- |
| Każdego rodzaju elementu, który widok rysuje jako prostokąt                   | Jego etykieta z biblioteki (`User task`), typ C4 wbudowanego rodzaju C4 (`Software System`) albo jego nazwa (`Process`) |
| Każdego znacznika, któremu reguła stylu nadaje własny wygląd                  | Rodzaj, przy którym stoi, i znacznik: `Software System (external)`                                                      |
| Każdego rodzaju linii                                                         | `Inherits`, `Aggregates`                                                                                                |
| Każdego znacznika linii, który ma wygląd                                      | `Relationship (async)`                                                                                                  |
| Zwykłej linii, gdy widok ją rysuje i wymienia jakiś rodzaj lub znacznik linii | `Relationship`, obok nich                                                                                               |

- Element rysowany jako granica wokół swoich dzieci nie jest prostokątem.
- Element ze znacznikiem, który ma wygląd, jest wymieniony tam, a nie pod swoim zwykłym rodzajem.
- Znacznik, którego żadna reguła nie rysuje inaczej, nie jest wymieniony.
- W każdej z tych grup wiersze idą w kolejności, w jakiej zapisane są elementy i linie widoku.
- W widoku scenariusza legenda wymienia rodzaje uczestników. Komunikatów jeszcze nie wymienia.

### Instancje

`c4:instance` jest wymieniana jako to, czego jest instancją: `Container` albo `Container (hot)`, gdy ona lub ten element ma znacznik z wyglądem.

Reguły stylu jej własnego rodzaju lub rodzaj zadeklarowany na jego podstawie mogą nadać instancji własny wygląd lub kształt. Wtedy ma ona własny wiersz:

| Instancja                                   | Etykieta                                                                       |
| ------------------------------------------- | ------------------------------------------------------------------------------ |
| Nie ma znacznika z wyglądem                 | `Container instance` albo `Container replica` dla `kind replica = c4:instance` |
| Ma taki znacznik                            | `Container instance (hot)`                                                     |
| Jest instancją elementu z takim znacznikiem | `Container (hot) instance`                                                     |
| Jedno i drugie                              | `Container (hot) instance (hot)`                                               |

### Jej wygląd, miejsce i nazwa

Jej wygląd przyjmuje `fill` (tło motywu, jeśli nie podasz innego), `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded` i `opacity` dla ramki oraz `fontColor`, `fontSize` i `italic` dla tekstu.

- Każdy inny klucz wywołuje ostrzeżenie, a z `fontStyle` odczytywana jest tylko kursywa.
- Jej wiersze rosną wraz z `fontSize`. `size` mniejszy niż wiersze ich nie obcina: wychodzą poza ramkę.
- Legenda umieszczona przy elemencie nie ma prowadzącej do niego kreskowanej linii i znika razem z nim, tak jak notatka.
- Nazwa, która jest też identyfikatorem elementu, wywołuje ostrzeżenie, a ono pokazuje `legend below <element>`.

Słowo, które zaczyna kotwicę (`below`, `above`, `left`, `right`, `at`), rozmiar (`size`) lub ciąg z wyglądem (`style "…"`), nigdy nie jest nazwą legendy. Dlatego `legend left` to kotwica, w której brakuje `of` i elementu.
