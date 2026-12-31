# Trasy

W widoku `layout fixed` `route` ustawia punkty zgięcia linii oraz miejsca, w których linia wychodzi ze źródła i wchodzi do celu:

```
model {
  a = process "Billing"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 240, 30 size 100, 80
  route check via 200, 70 200, 70 from 1, 0.5 to 0, 0.5
}
```

`route a -> b via X, Y … from EX, EY to NX, NY` ma trzy części:

| Część  | Co ustawia                                               |
| ------ | -------------------------------------------------------- |
| `via`  | Punkty zgięcia linii                                     |
| `from` | Gdzie linia wychodzi ze źródła, względem prostokąta, 0–1 |
| `to`   | Gdzie linia wchodzi do celu, względem prostokąta, 0–1    |

`from` to koniec, który relacja podaje jako pierwszy, także w `route b -> a` dla `a <-> b`.

Tam, gdzie linia dzieli tor z innymi liniami, jest rysowana kilka pikseli obok (zobacz [Linie na jednym torze](#linie-na-jednym-torze)).

## Nazywanie linii

Linię podaje się tak, jak inne wskazówki podają elementy:

| Linię podaje się przez                  | Zapis          | Kiedy                                      |
| --------------------------------------- | -------------- | ------------------------------------------ |
| Jej końce, rozwiązane w zakresie widoku | `route a -> b` | Gdy żadna inna linia nie łączy tych końców |
| Nazwę relacji                           | `route pay`    | Gdy relacja ma nazwę                       |

Przy końcach liczy się każda linia od `a` do `b`, z nazwą lub bez, a linia `<->` w obie strony.

- Końce, które łączy więcej niż jedna linia, to błąd, który prosi o nazwę linii.
- Błędem jest też liczba po końcach (`route a -> b #2`): to, którą linię wybiera, zmieniłoby się po usunięciu wcześniejszej linii.
- Dawniej pisano identyfikator w cudzysłowie (`route "a->b#2"`); teraz to błąd, który pokazuje trasę do zapisania.

`print`, importy i zmiany na płótnie zapisują nazwę, gdy linia ją ma, a w przeciwnym razie jej końce. Gdy końce nie wskazują tylko tej jednej linii, najpierw nadają jej nazwę (zobacz [Odwołania](references-and-diagnostics.md#linia-nazwana-za-ciebie)).

Na liście, jak w `include api route db`, `route` jest nazwą elementu, tak jak każde słowo listy w jej wierszu (zobacz [Wiersze i instrukcje](syntax.md#wiersze-i-instrukcje)). `route` jako trasa zaczyna własny wiersz.

## Gdzie linia wychodzi i wchodzi

Bez `from` i `to` linia wychodzi w stronę swojego pierwszego punktu zgięcia.

Linia łamana pod kątem prostym, której `from` lub `to` jest na boku nieobróconego prostokąta, dochodzi do tego boku prostopadle. Gdyby ostatnie zgięcie prowadziło ją wzdłuż boku, linia najpierw skręca 20 pikseli przed nim.

Bez `via` linia omija stamtąd pozostałe prostokąty. Z rogu lub z miejsca wewnątrz prostokąta (na skosie rombu) najpierw wychodzi prosto na zewnątrz, chyba że prostokąt zawiera jej drugi koniec.

### W motywie drawio

W motywie `drawio` linia, która bierze `edgeStyle` z bloku znacznika, tak jak linie zaimportowane, nie omija prostokątów, gdy ma `from` lub `to`.

Bez `via` taka linia zgina się w połowie drogi między dwoma prostokątami, tak jak w draw.io. Robi tak, gdy jej `to` jest na boku zwróconym do źródła, a jej `from`, jeśli jest, na boku zwróconym do celu.

## Linie na jednym torze

Linie, których proste odcinki leżałyby na pewnej długości jeden na drugim, są rysowane obok siebie, co 4 piksele, symetrycznie względem toru, po którym je poprowadzono. Dotyczy to każdego układu oprócz `sequence` i `tree`, a także toru wyznaczonego przez `route`.

| Koniec                                                                                               | Co się z nim dzieje                                                                              |
| ---------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------ |
| Na porcie                                                                                            | Przesuwa się wzdłuż zewnętrznego boku prostokąta otaczającego port, bez względu na kształt portu |
| Na porcie w kształcie rombu lub okrągłym, poza środkiem                                              | Kończy się trochę przed narysowanym obrysem                                                      |
| Na wierszu tabeli albo na elemencie okrągłym, obróconym lub w kształcie rombu, który nie jest portem | Zostaje na miejscu                                                                               |
| Na każdym innym prostokącie                                                                          | Przesuwa się wzdłuż boku swojego prostokąta                                                      |

Na płótnie edytujesz `route` tak, jak jest zapisana, a nie tak, jak jest narysowana (zobacz [Linie na jednym torze są rysowane obok siebie](../decisions/lines-on-one-track-are-drawn-side-by-side.md)).

### Wiązka za szeroka dla boku

Wiązka za szeroka dla boku jest rysowana ciaśniej, nawet co 2 piksele. Port o wielkości 14 px mieści więc cztery linie co 4 piksele, a ciaśniej do siedmiu.

Port, który ma więcej linii, rośnie wzdłuż swojego boku, aby je pomieścić, chyba że jego rozmiar jest zapisany w `size` lub w jego `pin … at … size`.

### Linie, które skręcają w tę samą stronę

Linie, które wychodzą z jednego portu albo z jednego punktu, a jest wśród nich linia `perpendicular`, i skręcają w tę samą stronę, skręcają w kolejności tego, jak daleko sięgają: najpierw ta, która idzie najdalej. Dzięki temu się nie krzyżują: linia łamana pod kątem prostym skręca przed końcem krótkiego odcinka linii `perpendicular` albo za nim.
