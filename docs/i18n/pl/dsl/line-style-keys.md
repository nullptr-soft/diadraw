# Klucze stylu linii

Wygląd linii to blok stylu, który podaje jej nazwę, więc linia potrzebuje nazwy, zanim może mieć własny wygląd:

```
style check {
  endArrow open
  dashed true
  dashPattern "1 3"
  edgeStyle orthogonalEdgeStyle
  labelAt end
}

model {
  a = process "Billing"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  include *
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 300, 160 size 100, 80
}
```

| Klucz                    | Co ustawia                                                                                            |
| ------------------------ | ----------------------------------------------------------------------------------------------------- |
| `stroke`, `strokeWidth`  | Kolor i grubość linii                                                                                 |
| `dashed`, `dashPattern`  | Przy `dashed true` kreski: `"1 3"` to kropki, `"8 3 1 3"` to kreska i kropka, …                       |
| `double`                 | Dwie linie                                                                                            |
| `curved`                 | Linię krzywą                                                                                          |
| `rounded`                | Zaokrąglone rogi. Gdy włączone są oba, wygrywa `curved`                                               |
| `edgeStyle`              | [Jak biegnie linia](#jak-biegnie-linia)                                                               |
| `startArrow`, `endArrow` | [Końce](#końce)                                                                                       |
| `startFill`, `endFill`   | Przy `false` kształt na końcu jest pusty                                                              |
| `labelAt`, `labelOffset` | [Miejsce etykiety](#miejsce-etykiety)                                                                 |
| `align`, `verticalAlign` | Po której stronie swojego miejsca stoi etykieta: zobacz [Obok swojego miejsca](#obok-swojego-miejsca) |

Jak zapisuje się wartość i co dzieje się z nieznanym kluczem, mówi strona [Klucze stylu elementów](element-style-keys.md#jak-zapisuje-się-wartość). Tam też opisano `fontFamily`.

## Jak biegnie linia

| `edgeStyle`           | Linia                                                                               |
| --------------------- | ----------------------------------------------------------------------------------- |
| `none`                | Jest prosta                                                                         |
| `perpendicular`       | Jest prosta między odcinkami po 16 pikseli, prostopadłymi do boków przy obu końcach |
| `orthogonalEdgeStyle` | Biegnie pod kątem prostym                                                           |

Zaimportowane linie zachowują pozostałe style draw.io:

| Styl z draw.io                                                                                                                                             | Jak jest tu rysowany          |
| ---------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------- |
| `elbowEdgeStyle`, `isometricEdgeStyle`, `entityRelationEdgeStyle`, `segmentEdgeStyle`, `sideToSideEdgeStyle`, `topToBottomEdgeStyle`, `manhattanEdgeStyle` | Pod kątem prostym             |
| `sequenceEdgeStyle`, `loopEdgeStyle`                                                                                                                       | Tak, jak linię prowadzi układ |

Każda inna wartość wywołuje ostrzeżenie. Linia do siebie samej lub do wiersza tabeli zachowuje własną trasę.

Gdy krótki odcinek linii `perpendicular` przy porcie przecinałby właściciela portu, część między odcinkami omija tego właściciela. Dochodzi do tego boku drugiego prostokąta, do którego prowadzi najkrótsza droga dookoła, chyba że `route` ustala ten koniec albo prostokąt jest obrócony.

## Końce

Końce przyjmują nazwy z draw.io:

| Zakończenia                     | Nazwy                                                                                                                                                      |
| ------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Groty i znaki                   | `classic`, `block`, `open`, `async`, `openAsync`, `doubleBlock`, `diamond`, `oval`, `box`, `circlePlus`, `halfCircle`, `baseDash`, `dash`, `cross`, `none` |
| Końce w kształcie kurzej stopki | `ERone`, `ERmandOne`, `ERzeroToOne`, `ERmany`, `ERoneToMany`, `ERzeroToMany`                                                                               |

`startFill false` lub `endFill false` sprawia, że kształt jest pusty.

## Miejsce etykiety

### Słowem

`labelAt` to `start`, `middle` lub `end`: miejsce wzdłuż linii, w którym każdy układ oprócz sekwencji stawia etykietę. `start` i `end` są za grotem i tekstami tego końca. Bez `labelAt` układ sam znajduje etykiecie wolne miejsce.

Jest odczytywane z bloków stylu linii. W wyglądzie rodzaju lub w motywie wywołuje ostrzeżenie.

### Liczbami, w widoku o stałym układzie

Widok `layout fixed` stawia etykietę linii tak jak draw.io:

| Klucz                 | Co ustawia                                                                                                                           |
| --------------------- | ------------------------------------------------------------------------------------------------------------------------------------ |
| `labelAt ALONG, AWAY` | `-1` to początek, `0` połowa drogi wzdłuż linii, a `1` jej koniec. `AWAY` to odległość od linii w pikselach. Samo `ALONG` też działa |
| `labelOffset DX, DY`  | Przesunięcie od tego punktu albo od miejsca podanego słowem                                                                          |
| `align`               | `left` stawia etykietę na prawo od tego punktu                                                                                       |
| `verticalAlign`       | `bottom` stawia etykietę nad nim                                                                                                     |

Liczby w `labelAt`, tak jak w `labelOffset`, `anchor` i `anchorOffset`, dotyczą jednego elementu lub jednej linii. Dlatego w każdym motywie są odczytywane tylko z bloku, który podaje ten element lub tę linię z nazwy. W każdym innym bloku wywołują ostrzeżenie i nic nie robią, a `labelAt` przyjmuje tam tylko słowa.

### Obok swojego miejsca

`align` i `verticalAlign` może ustawić każdy blok linii. Wygląd rodzaju linii i motyw nie mogą, i wywołują ostrzeżenie.

Ustawiają etykietę obok jej miejsca, więc na linii, która go nie ma, nic nie robią. W motywie `drawio` dla linii z własnym wyglądem tym miejscem jest jej środek, tak jak w draw.io.
