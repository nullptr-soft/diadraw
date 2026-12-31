# Rodzaje w manifeście

W DSL wbudowano dwanaście rodzajów elementów: `person`, `system`, `container`, `component`, `database`, `queue`, `process`, `decision`, `start`, `end`, `group` i `port`. Biblioteka dodaje kolejne pod `kinds`, a dokumenty używają ich przez alias biblioteki:

```
import "team-shapes@^0.1" as team

model {
  lb = team:edge "Load balancer"
  orders = team:topic "Orders"
  lb -> orders
}
```

Rodzaj nadaje swoim elementom wygląd. Wszystko inne działa jak u każdego elementu: etykiety, klasyfikatory, dzieci, porty, relacje i widoki.

Rodzaje UML, BPMN, diagramów ER i schematów blokowych to także rodzaje z bibliotek, wbudowanych `uml`, `bpmn`, `er` i `flowchart`.

Jest też podstawa `note`. Żaden element nie jest `note`, ale na niej zbudowany jest rodzaj rysowany jako notatka, na przykład komentarz.

## Klucze rodzaju

Każdy wpis w `kinds` to identyfikator rodzaju i jego klucze.

| Klucze                                                                                   | Co mówią i gdzie są opisane                                                                                                                                     |
| ---------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `label`, `description`, `category`, `keywords`                                           | Jak **Add shape** nazywa, opisuje, grupuje i znajduje rodzaj z biblioteki wbudowanej: [Rodzaje w dokumencie i w edytorach](#rodzaje-w-dokumencie-i-w-edytorach) |
| `kind`, `abstract`                                                                       | Rodzaj, na którym jest zbudowany, i to, czy służy tylko do budowania na nim: [Rodzaj zbudowany na innym](#rodzaj-zbudowany-na-innym)                            |
| `shape`, `base`, `fill`, `stroke`, `fontColor`, `style`, `width`, `height`, `factStyles` | Wygląd jego elementów: [Jak rysowany jest rodzaj](kind-looks.md)                                                                                                |
| `drawing`                                                                                | Notacja złożona z części według faktów elementu: [Rysunek z części](kind-looks.md#rysunek-z-części)                                                             |
| `hideName`, `kindLabel`, `stereotype`, `compartments`                                    | Tekst, który pokazują jego elementy: [Nazwa, etykieta i przegródki rodzaju](kind-text.md)                                                                       |
| `canContain`, `owns`, `closed`, `on`                                                     | Co zawierają jego elementy i na czym leżą: [Co mogą zawierać elementy rodzaju](kind-contents.md)                                                                |
| `marks`                                                                                  | Co wiersz tabeli pokazuje dla faktu: [Tabele, wiersze, zbiory kategorii i łuki](kind-tables.md)                                                                 |
| `facts`                                                                                  | Co jego elementy mogą podać o sobie: [Fakty w manifeście](facts.md)                                                                                             |

## Fakty

`facts` deklaruje, co może podać element tego rodzaju, na przykład `"key": { "type": "bool", "default": false }`. Dokument zapisuje fakt jako klauzulę: `key true`, `alternate "AK1"` albo `trigger timer`. Zobacz [Fakty w manifeście](facts.md), a klauzule opisuje strona [Fakty rodzajów](../dsl/kind-facts.md).

## Rodzaj zbudowany na innym

`kind` podaje rodzaj, na którym ten jest zbudowany: rodzaj wbudowany albo inny rodzaj tej biblioteki. Jedno i drugie pokazują dwa wpisy biblioteki `flowchart`: `"merge": { "kind": "process", "base": "merge" }` i `"tape": { "kind": "data", … }`.

| Co dociera do rodzaju                       | Jak                                                                                              |
| ------------------------------------------- | ------------------------------------------------------------------------------------------------ |
| Bloki stylu, selektory i `include`          | Ten, który podaje rodzaj podstawowy, sięga też do elementów rodzaju, który jest na nim zbudowany |
| Fakty                                       | Rodzaj ma także fakty swojej podstawy                                                            |
| Kształt i obrys                             | Bez własnego `shape` lub `base` rysuje się jak rodzaj, na którym jest zbudowany                  |
| Kolory                                      | `fill`, `stroke` i `fontColor` podstawy, gdy sam nie ustawia żadnego z trzech                    |
| Stereotyp                                   | Stereotyp podstawy, gdy nie ma własnego                                                          |
| Przegródki                                  | Przegródki rodzajów z biblioteki, na których jest zbudowany, stoją przed jego własnymi           |
| `width` i `height`, `hideName`, `kindLabel` | Najbliższa wartość wśród rodzajów, na których jest zbudowany, gdy sam jej nie podaje             |

Dlatego `style bpmn:event { … }` sięga do każdego zdarzenia BPMN. Kształt to najbliższy `shape` wśród rodzajów, na których rodzaj jest zbudowany, a obrys, dla układu i eksportu, to najbliższy obrys.

Rodzaj zadeklarowany w dokumencie bierze ze swojej podstawy to samo: zobacz [Własne rodzaje](../dsl/your-own-kinds.md).

Rodzaj `abstract` służy tylko do budowania na nim innych. Element takiego rodzaju to błąd, który wymienia rodzaje do użycia.

## Kształty, które są rodzajami, i rodzaje o zmienionej nazwie

Kształt, którego wpis w manifeście ma `kind`, jest także rodzajem, rysowanym tym kształtem: `db = team:store "Orders"` to baza danych.

Rodzaj z `kinds` ma pierwszeństwo przed kształtem o tej samej nazwie: gdy biblioteka ma rodzaj `store`, `team:store` to ten rodzaj, a `kind` i `facts` kształtu nie są czytane.

Rodzaj lub rodzaj relacji, który biblioteka wymienia pod `renamed`, to błąd, który pokazuje, co teraz pisać: `"bpmn:user_task" was renamed: write bpmn:usertask`. Sekcja [Rodzaje o zmienionej nazwie](manifest.md#rodzaje-o-zmienionej-nazwie) wymienia trzy miejsca, w których biblioteka dodana przez ciebie nie dostaje tego błędu.

## Rodzaje w dokumencie i w edytorach

W modelu rodzaje zachowują alias (`team:topic`), więc dokument ma je także po ponownym zapisie.

| Gdzie                                  | Co robi z rodzajami biblioteki                                                        |
| -------------------------------------- | ------------------------------------------------------------------------------------- |
| Serwer języka                          | Podpowiada rodzaje `alias:` po `=` i ostrzega przy rodzaju, którego biblioteka nie ma |
| `diadraw check` i `diadraw render`     | Ostrzegają tak samo                                                                   |
| **Add shape** w aplikacji internetowej | Wymienia rodzaje bibliotek wbudowanych, a rodzaj bez `category` pod **Kinds**         |

**Add shape** pokazuje `label` i `description` rodzaju, grupuje rodzaje według `category` i znajduje rodzaj także po jego `keywords`. Dodanie rodzaju stamtąd deklaruje element tego rodzaju. Wymienia tylko biblioteki dostarczane z DiaDraw, więc Twojej własnej biblioteki tam nie ma.
