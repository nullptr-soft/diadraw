# Ściągawka

Ta część języka DiaDraw, której potrzebuje większość diagramów, na jednej stronie. Resztę opisuje [dokumentacja języka](../dsl/README.md), a wszystkie słowa wymienia strona [Słowa kluczowe](../dsl/keywords.md).

## Cały dokument

```diadraw example
style tag "external" { fill "#e5e7eb" stroke "#6b7280" fontColor "#374151" }

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db = database "Orders DB"
    web -> db "saves orders"
  }
  bank = system "Bank" tag "external"
  customer -> shop.web "buys"
  shop.web ->> bank "charges"
}

view parts of shop {
  include **
  layout direction right
  pin bank below shop.web
}
```

`model` mówi raz, co istnieje. Każdy `view` wybiera część modelu, rozmieszcza ją i rysuje, a blok `style` nadaje wygląd.

`model`, `view`, `style`, `theme` i `import` stoją obok siebie, nie jeden w drugim, w dowolnej kolejności. Tylko `theme` może też stać w widoku.

## Elementy

| Aby                                             | Napisz                                                         |
| ----------------------------------------------- | -------------------------------------------------------------- |
| Zadeklarować element                            | `shop = system "Shop"`: jego nazwa, rodzaj i etykieta          |
| Powiedzieć, z czego jest zbudowany              | `web = container "Web app" classifier "React"`                 |
| Umieścić elementy w środku                      | `shop = system "Shop" { … }`, w środku każdy w osobnym wierszu |
| Nazwać element wewnątrz innego                  | `shop.web`                                                     |
| Oznaczyć elementy, aby je stylować lub wybierać | `bank = system "Bank" tag "external"`                          |
| Otoczyć elementy ramką bez zagnieżdżania        | `group "Build" { … }`                                          |
| Użyć rodzaju z biblioteki                       | `import "uml"`, a potem `order = uml:class "Order"`            |
| Podzielić etykietę na wiersze                   | `"Web\napp"`                                                   |
| Zostawić komentarz                              | `// to the end of the line` lub `/* … */`                      |

Te rodzaje nie wymagają importu: `person`, `system`, `container`, `component`, `database`, `queue`, `process`, `decision`, `start` i `end`.

## Linie

| Aby                                   | Napisz                             |
| ------------------------------------- | ---------------------------------- |
| Połączyć dwa elementy                 | `web -> db`                        |
| Podpisać linię                        | `web -> db "saves orders"`         |
| Dać strzałki w obie strony            | `web <-> db`                       |
| Pokazać wywołanie asynchroniczne      | `web ->> bank`, rysowane kreskami  |
| Użyć linii z biblioteki               | `book -[uml:inherits]-> item`      |
| Nazwać linię, aby później ją stylować | `saves = web -> db "saves orders"` |

## Widoki

| Aby                                 | Napisz                                                                   |
| ----------------------------------- | ------------------------------------------------------------------------ |
| Narysować wszystko                  | `view all { include * }` albo w ogóle bez widoku                         |
| Narysować wybrane elementy          | `include customer shop`                                                  |
| Pominąć jeden                       | `exclude bank`                                                           |
| Narysować wnętrze elementu          | `view parts of shop { include * }`: `parts` to nazwa widoku              |
| Narysować też jego obrys i sąsiadów | `include **` w tym widoku                                                |
| Ułożyć od lewej do prawej           | `layout direction right`                                                 |
| Wybrać inny układ                   | `layout tree`, `grid`, `radial`, `force`, `fixed` lub domyślny `layered` |

Każda instrukcja widoku zajmuje osobny wiersz. Więcej na stronach [Co pokazuje widok](what-a-view-shows.md) i [Układy](layouts.md).

## Rozmieszczanie i adnotacje

Te wiersze stoją w widoku:

| Aby                                         | Napisz                                           |
| ------------------------------------------- | ------------------------------------------------ |
| Umieścić prostokąt obok innego              | `pin db below web` lub `right of`                |
| Umieścić prostokąt w punkcie                | `pin db at 200, 80`                              |
| Wyrównać prostokąty                         | `align web db`                                   |
| Zmienić kolejność obok siebie               | `order a b c`, dla prostokątów w jednej warstwie |
| Zostawić więcej miejsca między prostokątami | `layout spacing 60`                              |
| Dodać notatkę                               | `note "Check the cache" right of web`            |
| Narysować ramkę wokół kilku prostokątów     | `box "In the cloud" around web db`               |
| Dodać legendę do obrazu                     | `legend below db`                                |

## Wygląd

| Aby                                         | Napisz                                 |
| ------------------------------------------- | -------------------------------------- |
| Stylować wszystkie elementy jednego rodzaju | `style container { fill "#438dd5" }`   |
| Stylować według znacznika                   | `style tag "external" { dashed true }` |
| Stylować jeden element                      | `style shop.web { shape hexagon }`     |
| Stylować nazwaną linię                      | `style saves { stroke "#b91c1c" }`     |
| Zmienić wszystkie kolory naraz              | `theme dark`                           |

Najczęściej używane klucze: `fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`, `fontSize` i `shape`. Wszystkie wymienia strona [Klucze stylu elementów](../dsl/element-style-keys.md).

## Diagramy sekwencji

Kroki to `scenario` w modelu, a rysuje je widok `of` tego scenariusza:

```diadraw example
model {
  user = person "User"
  app = system "App"

  login = scenario "Log in" {
    user -> app "name and password"
    alt "correct" {
      app --> user "home page"
    } else "wrong" {
      app --> user "try again"
    }
  }
}

view login of login {
  autonumber
}
```

`->` to wywołanie, `-->` odpowiedź, a `->>` komunikat asynchroniczny. Ramki, notatki i aktywacje pokazuje strona [Diagramy sekwencji](sequence-diagrams.md).

## Gdy coś jest nie tak

| Widzisz                                        | Zwykle znaczy to                                                      |
| ---------------------------------------------- | --------------------------------------------------------------------- |
| Ostrzeżenie o nieznanym rodzaju lub bibliotece | Literówkę w rodzaju albo brak `import`                                |
| Błąd przy drugiej rzeczy w wierszu             | Dwie instrukcje w jednym wierszu: daj każdej własny                   |
| Błąd w `queue = queue "Jobs"`                  | Nazwę rodzaju użytą jako nazwa elementu: napisz `jobs = queue "Jobs"` |
| Błąd przy `shape` lub `fill` w `model`         | Wygląd zapisany przy elemencie: przenieś go do bloku `style`          |
