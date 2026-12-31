# Diagramy C4

Model C4 opisuje oprogramowanie na czterech poziomach, od osób wokół systemu po jego komponenty. W DiaDraw wszystkie poziomy to jeden model. Prostokąt mieści w sobie to, co jest w środku, a każdy poziom to widok.

```diadraw example
model {
  client = person "Customer"
  bank = system "Internet banking" {
    web = container "Web app" classifier "React"
    api = container "API" classifier "Java"
    db = database "Accounts" classifier "PostgreSQL"
  }
  mail = system "E-mail" tag "external"

  client -> bank.web "uses"
  bank.web -> bank.api "calls" classifier "JSON/HTTPS"
  bank.api -> bank.db "reads and writes"
  bank.api -> mail "sends e-mail"
}

view context {
  include client bank mail
}

view containers of bank {
  include **
  layout direction right
}
```

Żadnej linii nie rysujesz dwa razy. Widok kontekstu pokazuje klienta połączonego z bankiem, bo klient jest połączony z czymś w jego wnętrzu.

## Prostokąty

| Co narysować              | Napisz                                                              |
| ------------------------- | ------------------------------------------------------------------- |
| Osoba                     | `client = person "Customer"`                                        |
| System informatyczny      | `bank = system "Internet banking"`                                  |
| Kontener                  | `api = container "API" classifier "Java"`, wewnątrz swojego systemu |
| Komponent                 | `login = component "Sign-in"`, wewnątrz swojego kontenera           |
| Baza danych lub kolejka   | `db = database "Accounts"`, `jobs = queue "Jobs"`                   |
| Coś spoza Twojego systemu | `tag "external"` po nazwie. Jest wtedy szare                        |
| Do czego służy            | `description "Shows the balance"` po nazwie                         |

`classifier` to technologia. Żaden z tych elementów nie wymaga biblioteki.

## Widoki

| Diagram C4       | Widok                                                                               |
| ---------------- | ----------------------------------------------------------------------------------- |
| Kontekst systemu | `view context { include client bank mail }`                                         |
| Kontenery        | `view containers of bank { include ** }`                                            |
| Komponenty       | `view components of bank.api { include ** }`                                        |
| Dynamiczny       | [Scenariusz na prostokątach](../dsl/scenarios.md#scenariusz-na-prostokątach)        |
| Wdrożenie        | Rodzaje z [biblioteki c4](../libraries/c4.md): środowiska, węzły i działające kopie |

`of bank` rysuje wnętrze banku. `include **` dodaje osoby i systemy, z którymi bank się komunikuje, a `include *` je pomija. Inne sposoby wyboru tego, co pokazuje widok, są w rozdziale [Widoki](../dsl/views-and-scenarios.md).

## Na płótnie

| Aby                              | Zrób to                                                             |
| -------------------------------- | ------------------------------------------------------------------- |
| Dodać osobę, system lub kontener | **Add shape**. Są wśród kształtów podstawowych                      |
| Umieścić kontener w systemie     | Wybierz **Diagram ▸ Open inside** na systemie i dodaj go tam        |
| Podać technologię                | Zaznacz element i wypełnij **Classifiers** w panelu Properties      |
| Przenieść prostokąt do innego    | Przeciągnij go do środka. Zobacz [Przesuwanie elementów](moving.md) |
| Przejść do innego widoku         | Lista widoków nad płótnem                                           |

## Co dalej

- W **File ▸ Examples… ▸ C4** są [cztery diagramy](examples.md#c4) na początek.
- Aplikacja w przeglądarce, aplikacja w telefonie i wdrożenie mają własne rysunki w [bibliotece c4](../libraries/c4.md).
- [Import i eksport](import-export.md) odczytuje pliki Structurizr i C4-PlantUML.
