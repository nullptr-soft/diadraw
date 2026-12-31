# Fakty rodzajów

Rodzaj z biblioteki może deklarować fakty, czyli klauzule, które jego elementy (lub linie) podają o sobie, na przykład co uruchamia zdarzenie albo czy przepływ jest domyślny. Fakt zapisuje się po deklaracji jako jego nazwę i jedną wartość, tak jak inne klauzule:

```
import "team-flows@^1" as flow

model {
  buyer = person
  seller = person
  paid = flow:event "Paid" trigger message
  review = flow:task "Review" loop standard
  late = flow:event "2 days" on review trigger timer interrupting false
  done = flow:end "Done"
  deal = flow:exchange "Deal" party buyer party seller initiator buyer
  review -> paid "rework" condition "missing items"
  review -> done default true
}
```

`team-flows` to przykładowy manifest z rozdziału [Fakty w manifeście](../libraries/facts.md).

## Typ faktu

| Typ faktu  | Zapisane jako                                       | Przykład                    |
| ---------- | --------------------------------------------------- | --------------------------- |
| wartości   | jedno ze słów, które wymienia rodzaj                | `trigger message`           |
| `bool`     | `true` lub `false`                                  | `interrupting false`        |
| `text`     | tekst w cudzysłowie                                 | `condition "missing items"` |
| `element`  | element, wskazany tak, jak wskazuje go koniec linii | `initiator buyer`           |
| `elements` | jeden element na klauzulę; klauzulę się powtarza    | `party buyer party seller`  |

Manifest rodzaju mówi, jakie ma on fakty i jakiego są typu ([Fakty w manifeście](../libraries/facts.md)). Fakt, którego nie ustawiono, ma wartość domyślną rodzaju, jeśli manifest ją podaje.

## Jakie fakty ma element lub linia

| Co zadeklarowano                                    | Fakty                                                                  |
| --------------------------------------------------- | ---------------------------------------------------------------------- |
| Element rodzaju z biblioteki                        | Fakty tego rodzaju                                                     |
| Element rodzaju zbudowanego na rodzaju z biblioteki | Także fakty tego rodzaju z biblioteki                                  |
| Linia rodzaju z biblioteki, `-[flow:message]->`     | Fakty tego rodzaju                                                     |
| Linia bez rodzaju, `->` lub `<->`                   | Fakty linii z biblioteki, z której pochodzi rodzaj elementu źródłowego |

Rodzaj zbudowany na rodzaju z biblioteki to zadeklarowany rodzaj albo kształt z biblioteki, który rysuje rodzaj. Linia bez rodzaju przyjmuje fakty z `plainRelationship` w manifeście, więc `review -> done default true` mówi, że ten przepływ jest domyślny.

## Gdzie zapisuje się fakt

Klauzule mogą stać we własnych wierszach z wcięciem pod pierwszym wierszem deklaracji, po kilka w wierszu (`party buyer party seller`). Edytowany fakt zostaje na swoim miejscu, a DiaDraw zapisuje fakty po `on`, a przed znacznikami i `in`.

Wiersz bez wcięcia to osobna instrukcja: `b person` jest tam deklaracją, w której brakuje `=`, i tak mówi błąd. Z wcięciem `b person` to fakt. Gdy fakty rodzaju są znane i żaden nie jest podobny do `b`, także wtedy jest to zgłaszane jako deklaracja, w której brakuje `=`.

### Przed `in` i przed końcami linii

Fakt, którego wartością jest słowo lub nazwa, stoi przed `in` w tym samym wierszu, bo lista grup po nim wzięłaby jego słowa za grupy: `a = er:attribute "a" key true in g`. Fakt tekstowy kończy tę listę, tak jak wiersz przegródki.

W linii fakt stoi w jej pierwszym wierszu albo w wierszu z wcięciem pod nim. Nie stoi po `source` ani `target`, bo ich fakty ciągną się do końca wiersza.

| Zapis                               | Błąd                                                                                                             |
| ----------------------------------- | ---------------------------------------------------------------------------------------------------------------- |
| Fakt ze słowem lub nazwą po `in`    | `` `key` is a fact of er:attribute: write it before `in` ``                                                      |
| Fakt linii po `source` lub `target` | `` `identifying` is a fact of the line: write it before `source`, or on a line indented under the line's head `` |

Edycja, która dodaje fakt, wstawia go przed `in`, a po `in` uzupełnianie nie proponuje żadnego faktu.

## Fakt tekstowy czy wiersz przegródki

Fakt tekstowy wygląda jak wiersz przegródki (`alternate "AK1"`). Przy elemencie o tym, czym jest, decyduje pierwszy pasujący wiersz tabeli:

| Rodzaj elementu                                                         | Klauzula to       |
| ----------------------------------------------------------------------- | ----------------- |
| Deklaruje fakt o tej nazwie                                             | Fakt              |
| Ma taką przegródkę, własną lub z biblioteki przekazanej przez aplikację | Wiersz przegródki |
| Deklaruje jakieś fakty                                                  | Fakt              |

Zgodnie z ostatnim wierszem błędnie wpisane `alternat "AK1"` to ostrzeżenie, które pyta `did you mean alternate?` i wymienia też przegródki rodzaju. Przy rodzaju z biblioteki, której parser nie dostał (tak jest w bibliotece języka programowania, która czyta tekst bez bibliotek swojej aplikacji), zostaje wiersz przegródki.

Linia nie ma przegródek, więc tam klauzula jest faktem. Wyjątkiem jest słowo, które oznacza przegródkę, a nie jest faktem linii: to błąd, który mówi, że przegródki należą do elementów.

Biblioteka nigdy nie nadaje rodzajowi faktu i przegródki o tej samej nazwie, licząc też rodzaje, na których jest on zbudowany. Rodzaj z dokumentu, który deklaruje przegródkę nazwaną jak fakt jego podstawy, wywołuje ostrzeżenie.

## Co jest zgłaszane

| Zapis                                              | Zgłaszane jako                                                    |
| -------------------------------------------------- | ----------------------------------------------------------------- |
| Fakt, którego rodzaj nie deklaruje                 | Ostrzeżenie, które wymienia fakty rodzaju                         |
| Wartość, której fakt nie przyjmuje                 | Ostrzeżenie, które wymienia przyjmowane wartości                  |
| Słowo tam, gdzie fakt przyjmuje tekst              | Ostrzeżenie, które pokazuje ten tekst w cudzysłowie               |
| Tekst tam, gdzie fakt przyjmuje słowo              | Ostrzeżenie, które wymienia przyjmowane słowa                     |
| Fakt przyjmujący jedną wartość, zapisany dwa razy  | Ostrzeżenie, a liczy się ostatnia wartość, którą rodzaj przyjmuje |
| Element wskazany w fakcie, którego nie ma w modelu | Błąd                                                              |
| Nazwa faktu na końcu wiersza, bez wartości         | Błąd                                                              |

Przy ostrzeżeniu element i tak trafia do modelu. O fakcie zapisanym dwa razy mówi [Klauzula zapisana dwa razy](semantics.md#klauzula-zapisana-dwa-razy). Fakty biblioteki z dysku sprawdzają edytor, `diadraw check` i `render`, tak samo jak jej rodzaje.

## Fakty to nie wygląd ani właściwości

Fakty nie opisują wyglądu: żaden fakt nie może nazywać się tak jak klucz stylu elementu lub linii. Klucz stylu zapisany jako klauzula (`fill "#fde68a"` albo samo `fill`) to błąd, który mówi, żeby napisać regułę stylu.

Fakt zapisuje się jako klauzulę, a nie jako właściwość. `prop "trigger" "timer"` przy rodzaju z wbudowanej biblioteki, który deklaruje `trigger`, to ostrzeżenie, które pokazuje klauzulę.

## Fakt, który wskazuje element

Fakt przyjmujący element wskazuje go od najbliższego zakresu na zewnątrz, tak jak `on`. Zmiana nazwy elementu zmienia też fakt, a usunięcie elementu usuwa go z faktu.

Dotyczy to także biblioteki z dysku, jeśli aplikacja przekazuje swoje biblioteki parserowi. Robią to edytory, serwer języka, MCP i CLI.

## W panelu Properties i w modelu JSON

Panel Properties pokazuje fakty w polu Facts, po jednej klauzuli `name value` w wierszu, a pod nim to, co deklaruje rodzaj. Pod polem Facts elementu jest lista rozwijana dla każdego faktu jego rodzaju, który wskazuje jeden element. Lista ustawia wiersz tego faktu.

| Fakt                 | Co zawiera lista                                                                  |
| -------------------- | --------------------------------------------------------------------------------- |
| `of` w `c4:instance` | Systemy, kontenery, bazy danych i kolejki: rodzaje, których może to być instancja |
| Każdy inny           | Pozostałe elementy                                                                |

Uzupełnianie po `of` (lub po nazwie innego takiego faktu) proponuje te same elementy.

W modelu JSON `facts` elementu lub linii to lista obiektów `{ "name", "values", "valueKind" }`. `valueKind` ma wartość `text` lub `element`, a przy słowie go nie ma.
