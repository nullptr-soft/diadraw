# Notacje w manifeście

Niektóre diagramy rysuje się na kilka sposobów z tego samego modelu: model ER z kurzymi stopkami, w notacji Chena albo w IDEF1X. Biblioteka rysuje swoje rodzaje po swojemu, według `kinds` i `relationships`. Może zadeklarować inne sposoby pod `notations`, a widok wybiera jeden z nich przez `notation alias:id` ([Notacje](../dsl/notations.md)).

```json
"kinds": {
  "attribute": { "label": "Attribute", "base": "rect" }
},
"relationships": {
  "relates": {
    "style": { "endArrow": "none" },
    "endArrows": { "1": { "arrow": "ERmandOne" }, "0..*": { "arrow": "ERzeroToMany" } }
  }
},
"notations": {
  "chen": {
    "label": "Chen",
    "description": "Attributes as ovals, multiplicities as text",
    "kinds": { "attribute": { "base": "ellipse", "width": 90, "height": 40 } },
    "relationships": { "relates": { "endArrows": {} } }
  }
}
```

W widoku z tą notacją atrybut jest owalem, a liczności linii są zapisywane jako tekst. Widok bez niej rysuje prostokąt i kurze stopki.

Biblioteka `er` deklaruje trzy notacje. Oto jeden model na własnym rysunku biblioteki, a pod nim w `er:chen`:

```diadraw example
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id" key true
    name = er:attribute "name"
  }
  purchase = er:entity "Order" {
    number = er:attribute "number" key true
  }
  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
}

view crow {
  include *
}

view chen {
  include *
  notation er:chen
}
```

```diadraw render view=chen
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id" key true
    name = er:attribute "name"
  }
  purchase = er:entity "Order" {
    number = er:attribute "number" key true
  }
  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
}

view crow {
  include *
}

view chen {
  include *
  notation er:chen
}
```

## Klucze notacji

| Klucz                  | Zawartość                                                                |
| ---------------------- | ------------------------------------------------------------------------ |
| `label`, `description` | Nazwa notacji i jedno zdanie o niej, tam, gdzie edytor proponuje notacje |
| `kinds`                | Wpis dla każdego rodzaju biblioteki, który notacja rysuje inaczej        |
| `relationships`        | Wpis dla każdego rodzaju relacji, który rysuje inaczej                   |

Wpis przyjmuje dwie grupy kluczy:

| We wpisie dla                     | Klucze                                                                                                                                |
| --------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| Rodzaju, dla jego wyglądu         | `shape`, `base`, `fill`, `stroke`, `fontColor`, `style`, `width`, `height`, `drawing`, `hideName`, `kindLabel`, `marks`, `factStyles` |
| Rodzaju, tylko w notacji          | `keyArea`, `attached`, `hidden`, `listed`                                                                                             |
| Rodzaju relacji, dla jego wyglądu | `style`, `endArrows`, `sourceArrows`, `factStyles`                                                                                    |
| Rodzaju relacji, tylko w notacji  | `participation`, `node`, `nest`                                                                                                       |

Klucz wyglądu znaczy to samo co w rodzaju ([Rodzaje w manifeście](kinds.md)) lub w rodzaju relacji ([Rodzaje relacji w manifeście](relationships.md)). Pozostałych siedem ma tylko notacja: [Co rysuje tylko notacja](notation-drawings.md).

## Notacja zapisuje tylko różnice

Wpis nakłada się na własny rysunek rodzaju:

| W notacji                                     | Jest rysowane z                                               |
| --------------------------------------------- | ------------------------------------------------------------- |
| Klucz, który podaje wpis                      | Wartością z wpisu, w miejsce całej wartości rodzaju           |
| Klucz `style`, który podaje wpis              | Wartością z wpisu, a pozostałe klucze `style` rodzaju zostają |
| Klucz, który wpis pomija                      | Własną wartością rodzaju                                      |
| Rodzaj bez wpisu                              | Jego własnym rysunkiem                                        |
| Rodzaj zbudowany na rodzaju z wpisem (`kind`) | Tym, co bierze z tamtego rodzaju, tak jak rysuje go wpis      |

Pusta wartość też zastępuje wartość rodzaju. `chen` z biblioteki `er` daje atrybutowi `"marks": {}`, więc atrybut nie pokazuje znaków. Przy `"endArrows": {}` żadna liczność nie rysuje grotu, więc liczność każdego końca jest zapisywana jako tekst.

Klucz nie może mieć wartości `null`: pomiń go, żeby zachować własną wartość rodzaju.

## Czego notacja nie może zmienić

Notacja rysuje tylko własne rodzaje i rodzaje relacji biblioteki i nie zmienia nic w tym, czym jest rodzaj. Reguły stylu i `include` wybierają elementy rodzaju tak jak wcześniej.

Te klucze należą do rodzaju, a każdy z nich we wpisie notacji to błąd:

| We wpisie dla   | Klucze, które zostają przy rodzaju                                                                                                              |
| --------------- | ----------------------------------------------------------------------------------------------------------------------------------------------- |
| Rodzaju         | `label`, `description`, `category`, `keywords`, `stereotype`, `kind`, `facts`, `compartments`, `closed`, `canContain`, `abstract`, `on`, `owns` |
| Rodzaju relacji | `label`, `description`, `ends`, `facts`, `targetFacts`, `participationEnd`, `twoWay`, `row`                                                     |

```text
team-model: error: notations.chen.kinds.attribute.label: `label` belongs to the kind, not a notation
```

## Model zostaje taki, jak go zapisano

Notacja zmienia rysunek, a nie model:

- Dokument, konspekt i panel Properties zachowują elementy i linie modelu.
- To, co rysuje tylko notacja, na przykład romb Chena, ma identyfikator zaczynający się od `~`, którego żaden dokument nie może zapisać. Płótno tego nie przesuwa.
- Układ widoku to układ jego rysunku, więc po wybraniu innej notacji widok jest układany od nowa.

## Co zgłasza lib build

`lib build` i silnik sprawdzają wpis razem z rodzajem, na który się nakłada, według reguł dla rodzaju: te same klucze i typy.

| W notacji                                                          | Zgłaszane jako                          |
| ------------------------------------------------------------------ | --------------------------------------- |
| Nazwa, która nie jest identyfikatorem, na przykład `my-way`        | Błąd                                    |
| Wpis dla rodzaju lub rodzaju relacji, którego nie ma w bibliotece  | Błąd                                    |
| Klucz, który zostaje przy rodzaju, albo klucz ustawiony na `null`  | Błąd                                    |
| Każdy inny klucz we wpisie rodzaju relacji, na przykład `connects` | Błąd, który wymienia przyjmowane klucze |
| Każdy inny klucz we wpisie rodzaju                                 | Nie jest zgłaszane                      |
| Klucz samej notacji, który nie jest żadnym z jej czterech          | Ostrzeżenie                             |
| Znak lub wygląd dla faktu, którego nie ma w `facts` rodzaju        | Ostrzeżenie                             |
| `marks` we wpisie rodzaju, który nie jest rysowany jako wiersz     | Ostrzeżenie                             |

Rodzaj bez `facts` nie dostaje ostrzeżenia o fakcie. Nie dostaje go też fakt, który linia nadaje swojemu celowi ([Co rysuje tylko notacja](notation-drawings.md#fakt-który-linia-nadaje-celowi)).

Jak sprawdzane jest siedem kluczy, które przyjmuje tylko notacja, mówi strona [Co rysuje tylko notacja](notation-drawings.md).
