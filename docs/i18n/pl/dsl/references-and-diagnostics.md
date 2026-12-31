# Odwołania

Linię wskazują jej końce albo jej własna nazwa. Element wskazuje ścieżka nazw z kropkami, której szuka się od miejsca zapisu na zewnątrz, a z `.` na początku od najwyższego poziomu:

```
model {
  db = database "Top DB"
  shop = system "Shop" {
    web = container "Web"
    db = database "Shop DB"
    web -> db "inner"          // shop.db, the nearest db
    web -> .db "top"           // the top-level db
    pay = web -> .shop.db      // a named relationship
  }
}
```

Co zgłasza narzędzie, mówią [Komunikaty](diagnostics.md) i [Ostrzeżenia](warnings.md), a jak zmiana na płótnie zmienia tekst, [Zasady ponownego zapisu](round-trip-rules.md).

## Identyfikator relacji

Identyfikator relacji pochodzi od jej końców, chyba że ma ona nazwę. Wyprowadzony identyfikator idzie za relacją: przeniesienie końca go zmienia, a usunięcie pierwszej z dwóch równoległych zamienia `a->b#2` w `a->b`.

### Linia wskazywana przez końce

Trasa wskazuje linię bez nazwy przez jej końce, `route a -> b`, nigdy przez wyprowadzony identyfikator, i tylko wtedy, gdy tych końców nie łączy żadna inna linia. Końce idą za elementami:

- Zmiana nazwy elementu zmienia także nazwy tych końców.
- Przeniesienie elementu do innego kontenera zmienia je tak, jak zmienia się jego identyfikator.
- Przełączenie linii na płótnie zapisuje na nowo końce jej trasy.

Do jednej z kilku linii między tymi samymi końcami odwołuje się jej nazwa i nic innego. Dzięki temu usunięcie lub zmiana kolejności pozostałych nigdy nie przenosi trasy ani łącznika na inną linię.

`route` podana przez końce takiej linii to błąd, który prosi o nazwę linii, podobnie jak liczba po końcach (`route a -> b #2`). Wyprowadzony identyfikator w cudzysłowie (`route "a->b#2"`) to błąd, który pokazuje trasę do zapisania.

### Relacja z nazwą

Nadanie relacji nazwy, `pay = a -> b`, daje jej na stałe identyfikator `pay`: przetrwa on zmiany końców i kolejności, a `route pay …` nadal działa. Kiedy nazwać relację, mówią [Identyfikatory relacji](../guide/relationships.md#identyfikatory-relacji) w przewodniku po edytorze.

- Nazwa jest używana tak, jak ją napisano, gdziekolwiek zadeklarowano relację. Nie poprzedza jej ścieżka elementu, w którym stoi.
- Musi być niepowtarzalna wśród relacji.
- Nie może powtarzać identyfikatora elementu ani nazwy rodzaju, bo blok stylu wskazuje nią linię.
- Nadanie nazwy jednej relacji nie przesuwa wyprowadzonych identyfikatorów pozostałych.
- `print` zapisuje identyfikator, który jest nazwą, jako `name = …`. Identyfikatorów, które nie są nazwami (na przykład z JSON), nie da się zapisać i wracają jako wyprowadzone.

### Linia nazwana za Ciebie

Gdy trasa lub łącznik potrzebowałyby linii, która nie ma nazwy, nadają ją `print` (a więc i import) oraz zmiany na płótnie. Tak samo panel Properties nazywa linię bez nazwy, gdy nadaje jej styl.

| Nazwa                                                                                                                                                 | Na przykład                           |
| ----------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------- |
| Powstaje najwyżej z czterech słów etykiety linii, bez znaków diakrytycznych                                                                           | `authenticate`, `Prufen` dla „Prüfen” |
| Powstaje z końców linii, gdy jej etykieta nie daje nazwy                                                                                              | `a_b`                                 |
| Dostaje na końcu `_`, gdy jest słowem kluczowym                                                                                                       | `via_`                                |
| Dostaje `2`, `3`, …, gdy tę nazwę ma już linia, element, rodzaj lub blok stylu albo gdy czytający wziąłby ją za słowo instrukcji lub wartość (`true`) | `true2`                               |

Usunięcie nazwy takiej linii w panelu Properties jest odrzucane.

## Wskazywanie elementu

Odwołanie z kropkami rozwiązuje się od najbardziej wewnętrznego zakresu na zewnątrz: wewnątrz `shop { … }` nazwa `web` oznacza `shop.web`, a `shop.web` działa wszędzie tam, gdzie tej ścieżki nie zajmuje bliższy element.

Port jest dzieckiem, więc `api.http` wskazuje port `http` elementu `api` tak jak każde inne dziecko.

### Od najwyższego poziomu

Odwołanie, które zaczyna się od `.`, to cały identyfikator elementu czytany od najwyższego poziomu, gdziekolwiek stoi. Wewnątrz `shop { … }`, gdzie `db` oznacza `shop.db`, `.db` to `db` z najwyższego poziomu, a `.shop.db` to `shop.db` z każdego miejsca.

- `.` przylega do nazwy, a tuż przed nią nie stoi żadna inna: `g.db` to jedna nazwa, a `g .db` dwie, jak w `in g .db`.
- Instrukcja zaczyna się od takiego odwołania tylko na początku wiersza albo zaraz po `{` bloku: `web -> g .db` to błąd, który pokazuje `g.db`.

Działa wszędzie tam, gdzie podaje się nazwę elementu: w końcach linii, `on`, `in`, elemencie faktu, krokach scenariusza oraz w selektorach, wskazówkach, trasach i dekoracjach widoku.

### Co zapisują narzędzia

`print`, importy i zmiany na płótnie zapisują odwołanie od najwyższego poziomu tylko wtedy, gdy żadna krótsza nazwa nie sięga do elementu.

Zmiana na płótnie, po której odwołanie wskazywałoby inny element, zapisuje je w ten sposób w miejscu, zamiast wypisywać plik od nowa. Dotyczy to przełączenia linii, zmiany nazwy, przeniesienia do kontenera i nowego elementu, który zajmuje tę nazwę.

### W widoku

Selektory i wskazówki widoku rozwiązują się tak samo względem zakresu widoku, więc oba te zapisy są poprawne:

```
model {
  shop = system "Shop" {
    web = container "Web"
    db = database "DB"
    web -> db
  }
}
view checkout of shop {
  pin db below web
}
view routed of shop {
  layout fixed
  route web -> db via 10, 10
}
```
