# Obrócone elementy

`rotate` w widoku obraca element ze wszystkim, co jest w nim narysowane, jako całość wokół środka jego prostokąta:

```
model {
  shop = system "Shop" {
    web = container "Web app"
    orders = database "Orders"
    web -> orders
  }
}

view main {
  include *
  rotate shop 30
}
```

- Dzieci zachowują w nim swoje miejsca, a własny `rotate` każdego dziecka dodaje się do obrotu elementu.
- Linie między nimi też się obracają. Linia do czegoś na zewnątrz prowadzi tam, gdzie dziecko ostatecznie się znajdzie.
- Tekst na liniach oraz notatki, teksty i ramki widoku pozostają poziome.

## Najpierw ustawiony, potem obrócony

Element jest rozmieszczany tak, jakby stał prosto, a dopiero potem obracany.

| Zapis                                                                | Co podaje                      |
| -------------------------------------------------------------------- | ------------------------------ |
| `pin` czegoś w jego wnętrzu                                          | Gdzie to jest przed obrotem    |
| W widoku o stałym układzie `via` linii, której oba końce są wewnątrz | Gdzie linia jest przed obrotem |
| `via` linii na zewnątrz                                              | Gdzie linia jest narysowana    |

## Co jest zgłaszane jako pominięte

| Wskazówka                           | Kiedy                                                                                                              |
| ----------------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| `align`, `order`, `pin a.b below c` | Wiąże element z wnętrza z elementem na zewnątrz albo z samym obróconym elementem                                   |
| `rotate`                            | W widoku sekwencji                                                                                                 |
| `rotate`                            | Przy wierszu lub porcie: obracają się tylko razem z właścicielem                                                   |
| `rotate`                            | Przy grupie rysowanej wokół tego, co należy do niej przez `in` (torze), albo przy łuku narysowanym w poprzek linii |
| `rotate`                            | Przy elemencie, w którym są inne, leżącym już wewnątrz ośmiu obróconych                                            |
