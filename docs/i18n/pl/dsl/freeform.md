# Diagramy swobodne

Diagramy narysowane ręcznie (lub zaimportowane z draw.io) trzymają swoją geometrię w tekście, a wygląd każdego elementu i każdej linii to blok `style`, który podaje jego nazwę:

```
style a { fill "#dae8fc" stroke "#6c8ebf" rounded true }
style b { shape rhombus }
style check { endArrow open dashed true edgeStyle orthogonalEdgeStyle }

model {
  a = process "Billing" prop "owner" "Ann"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  include *
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 240, 30 size 100, 80
  route check via 200, 70 200, 70 from 1, 0.5 to 0, 0.5
}
```

| Temat                                                   | Zobacz                                                 |
| ------------------------------------------------------- | ------------------------------------------------------ |
| Klucze wyglądu elementu                                 | [Klucze stylu elementów](element-style-keys.md)        |
| Klucze wyglądu linii, jej końców i etykiety             | [Klucze stylu linii](line-style-keys.md)               |
| Co przyjmuje `shape`                                    | [Kształty podstawowe](base-shapes.md)                  |
| Punkty zgięcia i końce linii oraz linie na jednym torze | [Trasy](routes.md)                                     |
| Motyw `drawio` i to, co zapisuje import                 | [Diagramy zaimportowane z draw.io](drawio-diagrams.md) |

## Wygląd zapisuje się w bloku stylu

Wygląd zapisuje się w bloku stylu, nigdy w deklaracji:

| W deklaracji                         | Co dostaje                                                                          |
| ------------------------------------ | ----------------------------------------------------------------------------------- |
| `shape …` przy elemencie             | Błąd, który pokazuje blok do zapisania                                              |
| `style "…"` przy elemencie lub linii | Błąd, który pokazuje blok do zapisania, z części `key=value` lub `key: value` ciągu |
| `shape …` przy linii                 | Ostrzeżenie, a zapis jest pomijany                                                  |

Blok podaje `fillColor` z draw.io jako `fill` i pomija klucze, których DiaDraw nie rysuje.

- Element wskazuje w bloku jego identyfikator: `style shop.db { shape cylinder }`.
- Linię wskazuje w bloku jej nazwa, więc linia potrzebuje nazwy (`check = a -> b`), zanim może mieć własny wygląd.
- Płótno i panel Properties same piszą te bloki.
- Zmiana nazwy lub usunięcie elementu albo linii obejmuje też ich blok.

## Właściwości

`prop "key" "value"` przechowuje dowolną właściwość i może się powtarzać. Wiersze przegródek i końce linii mają własne klauzule (zobacz [Przegródki](compartments-and-ends.md) i [Końce relacji](relationship-ends.md)).

## Widok o stałym układzie

`layout fixed` zachowuje dokładnie każde `pin … at X, Y size W, H`.

- W kontenerze punkt liczy się od jego rogu (zobacz [Przypięcia wewnątrz kontenera](pins-inside-a-container.md)).
- Nieprzypięte elementy ustawiają się w rzędzie poniżej, każdy we własnym kontenerze.
- Nazwa kontenera odsuwa się od dziecka przypiętego na niej: wzdłuż nagłówka albo pod dzieci.

`route` ustawia punkty zgięcia linii oraz miejsca, w których wychodzi ona ze swoich prostokątów i do nich wchodzi: zobacz [Trasy](routes.md).

Na płótnie widoku o stałym układzie przesunięcie prostokąta lub zmiana jego rozmiaru przepisuje jego `pin … at … size`. Przeciąganie punktów zgięcia linii lub jej końców wzdłuż krawędzi prostokątów przepisuje jej `route` (zobacz [Rysowanie ręczne w widokach o stałym układzie](../guide/fixed-views.md)).
