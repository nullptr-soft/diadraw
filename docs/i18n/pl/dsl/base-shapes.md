# Kształty podstawowe

`shape` w bloku stylu przyjmuje kształt podstawowy:

```
style db { shape cylinder }
style gate { shape rhombus }

model {
  db = container "Orders"
  gate = process "Paid?"
}
```

| Kształty                           | Nazwy                                                                                                                                                                                                                                                                                                                                                        |
| ---------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Obrysy i symbole                   | `rect`, `rounded`, `ellipse`, `circle`, `rhombus`, `triangle`, `hexagon`, `octagon`, `cylinder`, `parallelogram`, `trapezoid`, `document`, `cloud`, `actor`, `person`, `note`, `card`, `step`, `arrow`, `process`, `stadium`, `cube`, `swimlane`, `folder`, `queue`, `interface`, `text`, `image`, `invisible`, `bar`, `frame`, `module`, `lifeline`, `port` |
| Obrysy schematów blokowych         | `delay`, `display`, `stored`, `internal`, `tape`, `drum`, `documents`, `papertape`, `manualinput`, `manual`, `merge`, `extract`, `collate`, `sort`, `offline`, `parallel`, `bracket`, `cardfile`                                                                                                                                                             |
| Granica pętli schematu blokowego   | `looplimit`                                                                                                                                                                                                                                                                                                                                                  |
| Tabela i jej wiersze               | `table`, `row`                                                                                                                                                                                                                                                                                                                                               |
| Rysowane na podstawie swoich linii | `category`, `arc`                                                                                                                                                                                                                                                                                                                                            |
| Pinezka                            | `pushpin`                                                                                                                                                                                                                                                                                                                                                    |

## Co rysują niektóre z nich

| Kształt           | Co rysuje                                                                                                       |
| ----------------- | --------------------------------------------------------------------------------------------------------------- |
| `bar`             | Wypełnioną belkę: rozwidlenie lub złączenie na diagramach czynności                                             |
| `pushpin`         | Pinezkę do wbicia w kartę lub mapę: główkę w kolorze `fill` na igle w kolorze `stroke`, z nazwą poniżej         |
| `table`           | Swoją nazwę w nagłówku, a pod nim swoje dzieci jako wiersze                                                     |
| `row`             | Wiersz `table`                                                                                                  |
| `category`, `arc` | Okrąg zbioru kategorii i łuk wykluczający Barkera, rysowane na podstawie linii, które należą do nich przez `in` |

Encja ER i jej atrybuty są rysowane jako `table` i jej `row` (zobacz [Tabele, wiersze, zbiory kategorii i łuki](../libraries/kind-tables.md)). `category` i `arc` opisuje strona [Zbiory kategorii i łuki wykluczające](category-sets-and-exclusive-arcs.md).

## Obrysy schematów blokowych

Od `delay` do `cardfile` to obrysy, które rysują rodzaje z biblioteki schematów blokowych. Każdy nazywa się tak jak rodzaj, który go rysuje: `tape` to szpula `fc:tape`, a `papertape` to wstęga `fc:papertape`.

| Kształt   | Czym jest                                                                    |
| --------- | ---------------------------------------------------------------------------- |
| `bracket` | Wyjątek od tej zasady: nawias, który `fc:comment` rysuje obok swojego tekstu |
| `merge`   | Trójkąt `fc:merge`. Węzeł scalenia w UML (`uml:merge`) to romb, `rhombus`    |

## Granica pętli

`looplimit` to granica pętli schematu blokowego, prostokąt ze ściętymi górnymi rogami. Gdy ma dzieci, jest rysowany wokół nich jako pętla:

- Granica początkowa jest nad nimi, a końcowa, ze ściętymi dolnymi rogami, pod nimi.
- Linia przepływu prowadzi od granicy początkowej do każdego dziecka, do którego nie wchodzi żadna linia z wnętrza pętli.
- Linia przepływu prowadzi do granicy końcowej od każdego dziecka, z którego nie wychodzi żadna linia wewnątrz pętli.

Linie do pętli kończą się na jej granicy początkowej, a linie z pętli zaczynają się na końcowej, chyba że `route` linii robi jedną z tych rzeczy:

- Ustala ten koniec w innym miejscu pętli. Linia jest wtedy rysowana jak każda inna.
- Ma punkty zgięcia.
- Ustala drugi koniec tam, skąd linia nie omija prostokątów, na przykład na obróconym prostokącie (zobacz [Trasy](routes.md#gdzie-linia-wychodzi-i-wchodzi)).

Linia między `fc:loop` a krokiem w jej wnętrzu wywołuje ostrzeżenie, bo ten przepływ jest już narysowany.
