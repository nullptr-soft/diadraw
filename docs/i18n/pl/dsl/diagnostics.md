# Komunikaty

Czytanie tekstu nigdy się nie przerywa. Pomyłka dostaje komunikat, a reszta pliku jest czytana dalej. `diadraw check file.draw` wypisuje komunikaty jako `file:line:column: error|warning: message`:

```text
shop.draw:4:8: error: Unknown element "biling"; did you mean billing?
shop.draw:9:11: warning: Unknown style key "fil"; did you mean fill?
```

Wiersze i kolumny liczą się od 1. Kolumny liczą jednostki kodowe UTF-16, tak jak edytory.

Ten rozdział opisuje błędy. O ostrzeżeniach i sprawdzaniu notacji mówi rozdział [Ostrzeżenia](warnings.md).

## Jak parser radzi sobie z błędami

Parser sam podnosi się po błędach składni. Instrukcja, której nie da się odczytać, jest oznaczana, a tekst do końca jej wierszy jest pomijany (zobacz [Wiersze i instrukcje](syntax.md#wiersze-i-instrukcje)). Reszta pliku i tak trafia do modelu.

Wiersz, który zaczyna instrukcję najwyższego poziomu (`view v {`, `style …`) wewnątrz bloku, kończy ten blok. Brakujący `}` kosztuje więc jeden komunikat, a następny blok jest odczytywany.

## Błędy składni

Każdy błąd składni mówi, czego parser oczekiwał i co znalazł: `Expected an element kind after =, such as container, found "}"`. Pominięty tekst jest przytaczany raz i w całości: `Unexpected text "Handles orders"`. Wiersz dostaje jeden błąd składni, za pierwszą pomyłkę.

### Nawyki z innych języków

Na nawyki z innych języków parser odpowiada podpowiedzią, co napisać:

| Zapis                                                                                         | Podpowiedź pokazuje                                       |
| --------------------------------------------------------------------------------------------- | --------------------------------------------------------- |
| Dwukropek przed etykietą: `a -> b: "calls"`                                                   | `a -> b "label"`                                          |
| Komentarz z `#`                                                                               | `//` i `/*`                                               |
| `fill #fff` w bloku stylu                                                                     | Kolor w cudzysłowie: `fill "#438dd5"`                     |
| `fill: "#fff"` w bloku stylu                                                                  | Klucz i jego wartość bez dwukropka                        |
| Przecinki na liście: `include a, b`                                                           | `include a b`                                             |
| `person a "A"`                                                                                | `a = person "…"`                                          |
| `tech` lub `technology`                                                                       | `classifier`                                              |
| Łącznik w nazwie: `my-app`                                                                    | `my_app`                                                  |
| `<-` lub `--` zamiast strzałki                                                                | `b -> a` zamiast `a <- b`                                 |
| `a -> b -> c`                                                                                 | Każde `->` w osobnym wierszu                              |
| `a -> b` poza `model`                                                                         | Że elementy i relacje zapisuje się wewnątrz `model { … }` |
| Tytuł widoku: `view v "Title" {`                                                              | `text "Title"` w widoku                                   |
| `layout layered right`                                                                        | `layout layered direction right`                          |
| Ramka, która kończy się na `end`                                                              | Nawiasy klamrowe: `alt "ok" { … } else "failed" { … }`    |
| Klauzula inna niż tytuł i `description` w pierwszym wierszu `model`: `model "Shop" tag "x" {` | Że ten wiersz przyjmuje tylko tytuł i opis                |
| Drugi ciąg w pierwszym wierszu `model`: `model "Shop" "About" {`                              | `description`, które trzeba napisać                       |
| Wygląd zapisany w treści elementu: `a = process { fill "#f00" }`                              | Regułę stylu: `style a { fill "#f00" }`                   |

### Reguły wierszy

Gdy wiersz łamie [reguły wierszy](syntax.md#wiersze-i-instrukcje), komunikat mówi, którą:

| Wiersz                                                  | Komunikat mówi                                                                                                                        |
| ------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| Zawiera drugą instrukcję                                | `a line holds one statement: start the next one on a line of its own`. Na liście podaje to słowo: `start layout on a line of its own` |
| Ma wcięcie pod instrukcją, której nie kontynuuje        | Żeby zapisać wiersz z wcięciem tej instrukcji                                                                                         |
| Jest klauzulą zapisaną pod swoją instrukcją bez wcięcia | `a clause goes on a line indented under its statement`                                                                                |

### Wygląd w deklaracji

`shape` lub `style "…"` w deklaracji to błąd:

| Gdzie zapisano                                                                | Błąd                                                                                                                                  |
| ----------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| Przy elemencie lub linii z nazwą                                              | Podaje blok, który trzeba napisać zamiast tego, `style ID { shape X k v … }`, odczytując z ciągu części `k=v` oraz `k: v` w stylu CSS |
| Przy linii bez nazwy                                                          | Mówi, żeby najpierw nazwać linię                                                                                                      |
| Przy notatce, tekście, ramce lub strzałce                                     | Pokazuje własny blok dekoracji: `{ fontSize 18 bold true }`                                                                           |
| W deklaracjach pliku zaimportowanego z draw.io, gdy wygląd był jeszcze w nich | Jest zgłaszany raz, za wszystkie                                                                                                      |

## Błędy modelu

Błędy modelu pochodzą z operacji na modelu i ze szukania elementów, do których prowadzą odwołania. Wskazują fragment tekstu, którego dotyczą.

### Nazwy

- Nieznany element, z elementem, o którego nazwę pewnie chodziło, albo ze sposobem deklaracji.
- Nieznana relacja w `route` i `connector`.
- Powtórzony identyfikator.
- Element, linia lub scenariusz nazwany tak jak rodzaj.
- Linia nazwana tak jak element.

### Porty i kontenery

- Port poza elementem albo z własnymi dziećmi.
- Element wewnątrz elementu, [który nie może zawierać innych](what-can-contain-other-elements.md), albo z takim elementem w `in`.

### Usunięte zapisy

| Zapis                                       | Błąd pokazuje                                    |
| ------------------------------------------- | ------------------------------------------------ |
| Usunięta klauzula `port http north`         | Dziecko, które trzeba napisać, i jego blok stylu |
| Usunięta instrukcja `use`                   | `import`, który trzeba napisać                   |
| Stara nazwa rodzaju z wbudowanej biblioteki | Nową nazwę                                       |

### Importy

- Zła nazwa biblioteki w `import`.
- Powtórzony alias albo alias `tag` lub `relationship`.
- `as` w `import` pliku.

Te błędy są zgłaszane przy ścieżce importu (zobacz [Modele w kilku plikach](models-in-several-files.md)):

- `import` pliku, którego nie da się odczytać albo który wraca do pliku z tym importem.
- Nazwa zadeklarowana w dwóch plikach.
- Błąd wewnątrz importowanego pliku.

Nazwa, którą deklaruje też plik importujący, jest błędem przy jej deklaracji w tym pliku. Importowany element nazwany tak jak rodzaj z pliku importującego jest błędem przy ścieżce importu.

### Strzałki w widoku

Strzałka w widoku (`memo -> api`) jest błędem:

- Gdy zapisano ją inaczej niż `->`. Przy `<->` błąd pokazuje `{ startArrow classic }`.
- Gdy oba jej końce to elementy. Błąd pokazuje relację, którą trzeba napisać.
- Gdy łączy coś z samym sobą.
- Gdy koniec wskazuje inną strzałkę, linię albo coś, co nie jest ani dekoracją widoku, ani elementem.

Koniec będący elementem, którego widok nie rysuje, wywołuje ostrzeżenie (zobacz [Strzałki](decoration-arrows.md)).
