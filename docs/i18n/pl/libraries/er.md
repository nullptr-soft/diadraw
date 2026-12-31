# Biblioteka er

`import "er"` daje rodzaje dla diagramów encja-związek: `customer = er:entity "Customer"`. Encja jest rysowana jako tabela swoich atrybutów, a linia między dwiema encjami w notacji kurzych stopek. Widok może wybrać zamiast niej notację Chena, IDEF1X lub Barkera.

```diadraw example
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute classifier "uuid" key true
    email = er:attribute classifier "text" alternate "AK1"
  }
  purchase = er:entity "Order" {
    number = er:attribute key true
    customerId = er:attribute "customer_id" foreign true
  }
  line = er:entity "Order line" {
    position = er:attribute partial true
    quantity = er:attribute
  }

  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
  purchase -[er:relates]-> line "contains" identifying true
    source multiplicity "1"
    target multiplicity "1..*"
}

view orders {
  include *
  layout direction right
}
```

Jak narysować taki diagram w aplikacji, pokazuje strona [Rysowanie diagramów ER na płótnie](../guide/er-diagrams.md).

## Wszystkie rodzaje

[Wszystkie rodzaje biblioteki er](../../assets/builtin/er/diadraw-library.json)

### Wszystkie rodzaje linii

Znaki na końcach linii pochodzą z jej [wierszy liczności](#liczność-każdego-końca), tak jak tutaj przy `er:relates`. Przyjmuje je też `er:participates`.

[Wszystkie rodzaje linii biblioteki er](../../assets/builtin/er/diadraw-library.json#relationships)

## Rodzaje

| Rodzaj            | Czym jest                                                           | Jak jest rysowany     |
| ----------------- | ------------------------------------------------------------------- | --------------------- |
| `er:entity`       | Encja                                                               | Tabela                |
| `er:attribute`    | Atrybut elementu, w którym go zapisano                              | Wiersz tej tabeli     |
| `er:relationship` | Związek z własnymi atrybutami albo między trzema lub więcej encjami | Tabela                |
| `er:associative`  | Związek, który jest też encją i ma własne związki                   | Tabela                |
| `er:category`     | Zbiór podtypów                                                      | Okrąg na jego liniach |
| `er:arc`          | Wybór: dla każdej instancji obowiązuje jedna z jego linii           | Łuk na jego liniach   |

- Typ atrybutu to jego klasyfikator: `classifier "uuid"`.
- Atrybut złożony ma w środku swoje części, jako atrybuty.
- Atrybuty to elementy, więc wiersz `attribute "…"` w encji to błąd: te rodzaje nie deklarują przegródek.

`er:category` i `er:arc` zawierają linie, a nie elementy. Zbiór kategorii może podać `complete true` i `overlap overlapping`. Jedno i drugie pokazuje strona [Zbiory kategorii i łuki wykluczające](../dsl/category-sets-and-exclusive-arcs.md).

## Fakty atrybutu

| Fakt               | Atrybut                                  | Jego wiersz                  |
| ------------------ | ---------------------------------------- | ---------------------------- |
| `key true`         | Jest częścią klucza głównego             | `PK` przed podkreśloną nazwą |
| `partial true`     | Jest częścią klucza słabej encji         | `PK` przed podkreśloną nazwą |
| `foreign true`     | Pochodzi z klucza innej encji            | `FK` przed nazwą             |
| `alternate "AK1"`  | Jest częścią klucza alternatywnego `AK1` | Tekst faktu przed nazwą      |
| `multivalued true` | Ma kilka wartości                        | Bez znaku                    |
| `derived true`     | Jest wyliczany z innych                  | Bez znaku                    |
| `optional true`    | Może nie mieć wartości                   | Bez znaku                    |

Atrybut może należeć do kilku kluczy alternatywnych: `alternate "AK1, AK2"`. Fakty bez znaku widać w [innych notacjach](#inne-notacje).

## Linie

| Rodzaj            | Źródło                     | Cel                                        |
| ----------------- | -------------------------- | ------------------------------------------ |
| `er:relates`      | Encja                      | Inna encja                                 |
| `er:participates` | Encja, która bierze udział | Związek lub encja asocjacyjna              |
| `er:subtype`      | Podtyp                     | Jego nadtyp, zwykle z `er:category` w `in` |

`er:relates` łączy też dwa atrybuty, dla klucza obcego rysowanego od wiersza do wiersza. Linia, która kończy się na atrybucie, wychodzi z tabeli prosto z jego wiersza.

### Liczność każdego końca

Liczność końca mówi, ile elementów z tego końca przypada na jeden element z drugiego. W przykładzie klient ma `"0..*"` zamówień, a zamówienie ma `"1"` klienta.

| Liczność     | Znaczenie                   | Jak jest rysowana     |
| ------------ | --------------------------- | --------------------- |
| `"1"`        | Dokładnie jeden             | Dwie kreski           |
| `"0..1"`     | Zero lub jeden              | Kółko i kreska        |
| `"1..*"`     | Jeden lub więcej            | Kreska i kurza stopka |
| `"0..*"`     | Zero lub więcej             | Kółko i kurza stopka  |
| `"*"`        | Wiele, bez podanego minimum | Kurza stopka          |
| `"N"`, `"M"` | To samo w zapisie Chena     | Kurza stopka          |
| Każda inna   | To, co mówi                 | Tekst na końcu linii  |

### Związki identyfikujące

Linia `er:relates` jest kreskowana. Z `identifying true` jest ciągła, a encja, na której się kończy, jest **słaba**: rozpoznaje się ją tylko przez tę drugą, tak jak pozycję zamówienia przez jej zamówienie.

`er:relationship` też ma fakt `identifying`.

## Inne notacje

Widok rysuje ten sam model w innej notacji przez `notation er:chen`, `notation er:idef1x` lub `notation er:barker`. Narysowany przykład każdej z nich ma strona [Co rysuje tylko notacja](notation-drawings.md).

### Notacja Chena

| Model ma                  | Jak jest rysowane                                           |
| ------------------------- | ----------------------------------------------------------- |
| Encja                     | Prostokąt, podwójny, gdy encja jest słaba                   |
| Atrybut                   | Owal połączony ze swoim właścicielem                        |
| `key` lub `partial`       | Podkreślona nazwa                                           |
| `multivalued`             | Podwójny owal                                               |
| `derived`                 | Kreskowany owal                                             |
| `er:relationship`         | Romb, podwójny przy `identifying`                           |
| Linia `er:relates`        | Taki sam romb między dwiema encjami                         |
| Koniec linii `er:relates` | `1` lub `N`; `"M"`, `"2..5"` lub `"7"` tak, jak je zapisano |
| Zbiór kategorii           | Okrąg, tak jak w notacji kurzych stopek                     |

Linia `er:participates` ma taki sam tekst na końcu przy encji: `1`, `N` lub tak, jak go zapisano. Jej drugi koniec mówi, jak często encja bierze udział:

| Liczność przy związku            | Jak jest rysowana                         |
| -------------------------------- | ----------------------------------------- |
| `"1..*"`                         | Podwójna linia: udział bierze każda encja |
| `"0..*"`, `"*"` albo żadna       | Zwykła linia                              |
| Każda inna, na przykład `"0..1"` | Para `(min,max)`, na przykład `(0,1)`     |

### Notacja IDEF1X

| Model ma                | Jak jest rysowane                                         |
| ----------------------- | --------------------------------------------------------- |
| Encja                   | Tabela, z zaokrąglonymi narożnikami, gdy encja jest słaba |
| `key`                   | Wiersz atrybutu nad linią, bez `PK`                       |
| `partial`               | Bez znaku, a wiersz zostaje pod linią                     |
| `foreign` i `alternate` | `FK` i tekst klucza alternatywnego                        |
| `er:relates`            | Linia kreskowana, ciągła przy `identifying`               |

Tylko `er:entity` ma linię pod swoim kluczem i tylko `er:relates` ma kropki: `er:participates` zachowuje kurze stopki.

Kropka na końcu linii mówi, że może być kilka elementów, albo oznacza cel:

| Liczność                      | Przy celu    | Przy źródle  |
| ----------------------------- | ------------ | ------------ |
| `"1"`                         | Kropka z `1` | Bez znaku    |
| `"0..1"`                      | Kropka z `Z` | Pusty romb   |
| `"1..*"`                      | Kropka z `P` | Kropka z `P` |
| `"0..*"`, `"*"`, `"N"`, `"M"` | Kropka       | Kropka       |

### Notacja Barkera

| Model ma                                | Jak jest rysowane                                     |
| --------------------------------------- | ----------------------------------------------------- |
| Encja                                   | Tabela z zaokrąglonymi narożnikami                    |
| `key` lub `partial`                     | `#` przed nazwą                                       |
| `optional`                              | `o` przed nazwą                                       |
| `foreign` i `alternate`                 | Bez znaku                                             |
| `er:relates`                            | Linia ciągła                                          |
| Koniec, przy którym może być wiele      | Kurza stopka bez kreski i kółka                       |
| Koniec, przy którym jest najwyżej jeden | Bez znaku                                             |
| `er:subtype`                            | Podtyp wewnątrz swojego nadtypu, bez zbioru kategorii |

Nadtyp z własnymi atrybutami zachowuje swoją tabelę, linie podtypów i zbiór. Pozostałe przypadki opisuje sekcja [Podtypy w notacji Barkera, które pozostają liniami](../dsl/notations.md#podtypy-w-notacji-barkera-które-pozostają-liniami).

## Co zapisują importy

### Mermaid

`erDiagram` zamienia się w rodzaje z tej biblioteki:

| W Mermaid                          | Zapisane jako                                                         |
| ---------------------------------- | --------------------------------------------------------------------- |
| `CUSTOMER`                         | `er:entity`                                                           |
| `string email UK "for sign-in"`    | `er:attribute`, z typem jako klasyfikatorem i komentarzem jako opisem |
| `PK` i `FK`                        | `key true` i `foreign true`                                           |
| `UK`                               | `alternate "AK1"`, a dla następnego w tej encji `"AK2"`               |
| `CUSTOMER \|\|--o{ ORDER : places` | Linia `er:relates` z obiema licznościami                              |
| Linia ciągła, `--`                 | `identifying true`                                                    |

### draw.io

Importer draw.io odczytuje strony w notacji kurzych stopek, Chena i EER oraz zagnieżdżone podtypy Barkera jako te rodzaje. Jak odczytuje każdy kształt i co zapisuje eksport, mówi strona [Diagramy ER i draw.io](er-drawio.md).
