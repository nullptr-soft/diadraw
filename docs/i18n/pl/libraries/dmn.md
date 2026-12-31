# Biblioteka dmn

`import "dmn"` daje rodzaje diagramów wymagań decyzyjnych DMN: decyzje, to, czego one potrzebują, i wymagania między nimi. Wersja 1.0.0 ma 7 rodzajów, 4 rodzaje relacji i jeden fragment. Logika decyzji, na przykład tabela decyzyjna, nie jest rysowana.

```diadraw example
import "dmn"

model {
  quote = dmn:decisionservice "Quote"
  price = dmn:decision "Price" question "What does it cost?" in quote
  discount = dmn:decision "Discount" encapsulated true in quote
  customer = dmn:inputdata "Customer"
  rules = dmn:businessknowledgemodel "Discount rules"
  policy = dmn:knowledgesource "Pricing policy"
  remark = dmn:annotation "Reviewed each year"
  discount -[dmn:information]-> price
  customer -[dmn:information]-> discount
  rules -[dmn:knowledge]-> discount
  policy -[dmn:authority]-> discount
  remark -[dmn:association]-> policy
}

view requirements {
  include *
  layout direction up
}
```

## Wszystkie rodzaje

[Wszystkie rodzaje biblioteki dmn](../../assets/builtin/dmn/diadraw-library.json)

### Wszystkie rodzaje linii

[Wszystkie rodzaje linii biblioteki dmn](../../assets/builtin/dmn/diadraw-library.json#relationships)

## Rodzaje

| Rodzaj                   | Czym jest i jak jest rysowany                                                                |
| ------------------------ | -------------------------------------------------------------------------------------------- |
| `decision`               | Wynik ustalony na podstawie danych wejściowych: prostokąt                                    |
| `businessknowledgemodel` | Logika, którą wywołują decyzje: prostokąt z dwoma ściętymi narożnikami                       |
| `decisionservice`        | Decyzje wywoływane jako jedna: zaokrąglony prostokąt wokół tych, które mają tę usługę w `in` |
| `inputdata`              | Informacja z zewnątrz: prostokąt z zaokrąglonymi końcami                                     |
| `knowledgesource`        | Zasady lub ekspert: kartka z falistą dolną krawędzią                                         |
| `annotation`             | Komentarz: jego tekst obok otwartego nawiasu                                                 |
| `group`                  | Kreskowany prostokąt wokół elementów, które mają go w `in`                                   |

Decyzja podaje swoją usługę w `in` i zostaje w modelu, więc może należeć do kilku usług ([Należenie do grup](../dsl/belonging-to-groups.md)).

## Fakty decyzji

| Fakt                | Co mówi                                                                             |
| ------------------- | ----------------------------------------------------------------------------------- |
| `question "…"`      | Pytanie, na które odpowiada decyzja                                                 |
| `answers "…"`       | Dozwolone odpowiedzi, zapisane tak jak w DMN                                        |
| `encapsulated true` | Jej usługa używa jej tylko wewnętrznie. Bez tego faktu decyzja jest wynikiem usługi |

Fakt zapisuje się przed `in`.

## Wymagania

| Rodzaj        | Jak jest rysowana                        | Od czego do czego                                   |
| ------------- | ---------------------------------------- | --------------------------------------------------- |
| `information` | Ciągła, z wypełnionym grotem             | Od danych wejściowych lub decyzji do decyzji        |
| `knowledge`   | Kreskowana, z otwartym grotem            | Od modelu wiedzy biznesowej do tego, co go wywołuje |
| `authority`   | Kreskowana, zakończona wypełnioną kropką | Od źródła wiedzy do tego, czym ono rządzi           |
| `association` | Kropkowana, bez grotów                   | Od adnotacji do tego, czego ona dotyczy             |

## Fragment

„Decision and its requirements” dodaje decyzję wraz z danymi wejściowymi, modelem wiedzy biznesowej i źródłem wiedzy, których ona wymaga, oraz trzy linie do niej.

## Import

Import DMN zapisuje te rodzaje, z identyfikatorem każdego elementu jako `prop "dmn.id"`:

- Decyzje usługi decyzyjnej są zapisywane z `in` i tą usługą, a każda, która nie jest jednym z jej wyników, dostaje `encapsulated true`.
- Logika decyzji jest pomijana, a import mówi o tym w osobnym wierszu.

DiaDraw nie ma eksportu do DMN.

[Kod DiaDraw](../guide/code.md#biblioteki-które-zapisuje-skrypt) mówi, który skrypt zapisuje tę bibliotekę.
