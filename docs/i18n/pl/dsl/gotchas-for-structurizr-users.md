# Pułapki dla użytkowników Structurizr

Gdy przychodzisz ze Structurizr, kilka rzeczy wygląda tak samo, a znaczy co innego, a kilka ma inną nazwę. Import ze Structurizr (zobacz [Architektura](../architecture.md#integrations)) zapisuje to wszystko za Ciebie, z `include *` i sąsiadami wymienionymi po kolei.

```
model {
  user = person "User"
  shop = system "Shop" {
    api = container "API" classifier "Go"
    db = database "Orders"
    api -> db "reads" classifier "SQL"
  }
  user -> shop.api "orders"
}

view containers of shop {
  include **
}
```

## Widoki

| Zapisane lub narysowane         | W DiaDraw                                                                                                                                                                  |
| ------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `include *` w `view … of shop`  | Tylko dzieci sklepu                                                                                                                                                        |
| `include **` w `view … of shop` | Dodaje sklep jako obrys wokół jego dzieci oraz elementy spoza niego, które łączy linia z czymkolwiek w jego wnętrzu. Druga gwiazdka oznacza sąsiadów, a nie głębszy poziom |
| Sąsiedni system                 | Nie jeden prostokąt, jaki Structurizr rysuje obok widoku kontenerów. DiaDraw rysuje sąsiada, do którego dochodzi linia, na przykład kontener, wewnątrz obrysu jego systemu |
| `exclude shop`                  | Sięga do środka: pomija sklep i wszystko, co w nim jest, więc jego kontenerów nie trzeba wymieniać osobno                                                                  |

## Rodzaje i kształty

| W Structurizr             | W DiaDraw                                                                                                         |
| ------------------------- | ----------------------------------------------------------------------------------------------------------------- |
| `softwareSystem`          | `system`. Wbudowane rodzaje to `person`, `system`, `container` i `component`, a obok nich `database` i `queue`    |
| `technology`              | Klasyfikator: `container "API" classifier "Go"`. Mają go tak samo elementy i linie, a element może mieć ich kilka |
| Style `cylinder` i `pipe` | Rodzaje `database` i `queue`: `db = database "Orders"` zamiast stylu kontenera ze znacznikiem                     |

Więcej rodzajów dodaje [biblioteka c4](../libraries/c4.md).

## Instancje wdrożenia

Instancje dziedziczą swoje linie w widoku. `c4:instance` przejmuje linie tego, czego jest instancją (`of`), rysowane między instancjami w jednym `c4:environment`, więc niczego nie trzeba kopiować. Linia zapisana między dwiema instancjami jest rysowana zamiast tych odziedziczonych.
