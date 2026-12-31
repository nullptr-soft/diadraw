# Biblioteka uml

`import "uml"` daje rodzaje elementów i relacji UML wraz z ich notacją. Wersja 1.1.0 ma 55 rodzajów elementów, 25 rodzajów relacji i jedną notację.

```diadraw example
import "uml"

model {
  item = uml:class "Item"
  book = uml:class "Book"
  library = uml:class "Library"
  loans = uml:interface "Loans"
  desk = uml:component "Desk"
  book -[uml:inherits]-> item
  library -[uml:composes]-> item "catalogue"
  library -[uml:provides]-> loans
  desk -[uml:requires]-> loans
  desk -[uml:imports]-> library
}

view classes {
  include *
}
```

## Wszystkie rodzaje

[Wszystkie rodzaje biblioteki uml](../../assets/builtin/uml/diadraw-library.json)

### Wszystkie rodzaje linii

[Wszystkie rodzaje linii biblioteki uml](../../assets/builtin/uml/diadraw-library.json#relationships)

## Rodzaje elementów

Rodzaje są w ośmiu grupach, pod którymi wymieniają je aplikacje:

| Grupa            | Rodzaje | Na przykład                                      |
| ---------------- | ------- | ------------------------------------------------ |
| Klasyfikatory    | 11      | `class`, `interface`, `enumeration`, `component` |
| Przypadki użycia | 2       | `usecase`, `actor`                               |
| Stany            | 8       | `state`, `region`, `deephistory`, `junction`     |
| Węzły sterujące  | 7       | `initial`, `final`, `fork`, `decision`           |
| Pakiety          | 4       | `package`, `model`, `profile`, `stereotype`      |
| Adnotacje        | 3       | `comment`, `constraint`, `generalizationset`     |
| Wdrożenie        | 5       | `node`, `device`, `artifact`                     |
| Czynności        | 15      | `action`, `acceptevent`, `inputpin`, `partition` |

Każdą nazwę wymienia dokumentacja języka, z węzłami sterującymi przy maszynach stanów i czynnościach ([Rodzaje z wbudowanych bibliotek](../dsl/built-in-library-kinds.md#uml)). Mówi ona też, jak każdy rodzaj jest rysowany ([Co rysują wbudowane biblioteki](../dsl/library-drawings.md#uml)).

## Co podają rodzaje

Żaden rodzaj z tej biblioteki nie ma faktu. Oprócz wyglądu wpis rodzaju podaje:

| Klucz          | Rodzaje | Co podaje                                                                  |
| -------------- | ------- | -------------------------------------------------------------------------- |
| `compartments` | 10      | Wiersze klasy, obiektu, wyliczenia, komponentu i sześciu innych            |
| `stereotype`   | 10      | Słowo kluczowe nad nazwą: «enumeration», «device», «artifact»              |
| `hideName`     | 12      | Brak nazwy przy małym symbolu, na przykład `initial`, `fork` i `junction`  |
| `kind`         | 4       | `entrypoint`, `exitpoint`, `inputpin` i `outputpin` są zbudowane na `port` |
| `canContain`   | 27      | `false`: akcja, komentarz ani przypadek użycia nie zawiera innego elementu |

Klucze te opisują trzy rozdziały:

- [Rodzaje w manifeście](kinds.md): `kind`.
- [Nazwa, etykieta i przegródki rodzaju](kind-text.md): `compartments`, `stereotype` i `hideName`.
- [Co mogą zawierać elementy rodzaju](kind-contents.md): `canContain`.

## Rodzaje relacji

Linia podaje swój rodzaj w nawiasach kwadratowych: `book -[uml:inherits]-> item`. Linie strukturalne:

| Rodzaj       | Jak jest rysowana                                                          |
| ------------ | -------------------------------------------------------------------------- |
| `inherits`   | Pusty trójkąt przy celu                                                    |
| `realizes`   | Linia kreskowana, z pustym trójkątem                                       |
| `associates` | Zwykła linia. Każdy koniec może podać swoją rolę, liczność i nawigowalność |
| `composes`   | Asocjacja z wypełnionym rombem przy źródle, czyli przy całości             |
| `aggregates` | Asocjacja z pustym rombem przy źródle                                      |
| `connects`   | Zwykła linia między dwiema częściami lub portami                           |
| `provides`   | Zwykła linia do kuli interfejsu                                            |
| `requires`   | Zwykła linia do gniazda interfejsu                                         |
| `extension`  | Wypełniony trójkąt przy celu, od stereotypu do jego metaklasy              |

Do interfejsu rysowanego jako prostokąt `provides` jest linią kreskowaną z pustym trójkątem, a `requires` linią kreskowaną z otwartym grotem.

Zależności są kreskowane, z otwartym grotem. Wszystkie oprócz `depends` rysują słowo kluczowe:

| Rodzaj        | Słowo kluczowe | Od czego do czego                                         |
| ------------- | -------------- | --------------------------------------------------------- |
| `depends`     | Brak           | Od elementu do elementu, którego on używa                 |
| `substitutes` | «substitute»   | Od klasyfikatora do klasyfikatora, który może on zastąpić |
| `binds`       | «bind»         | Od elementu do szablonu, który on wypełnia                |
| `imports`     | «import»       | Od przestrzeni nazw do tej, której nazwy przejmuje        |
| `merges`      | «merge»        | Od pakietu do pakietu, którego zawartość przejmuje        |
| `applies`     | «apply»        | Od pakietu do profilu                                     |
| `deploys`     | «deploy»       | Od artefaktu do jego węzła                                |
| `manifests`   | «manifest»     | Od artefaktu do tego, czego jest postacią                 |
| `flows`       | «flow»         | Od źródła informacji do jej celu                          |
| `extends`     | «extend»       | Od przypadku użycia do tego, który rozszerza              |
| `includes`    | «include»      | Od przypadku użycia do tego, który zawsze wykonuje        |

Pozostałe należą do zachowania i komentarzy:

| Rodzaj        | Jak jest rysowana                                           |
| ------------- | ----------------------------------------------------------- |
| `transition`  | Otwarty grot, między stanami                                |
| `controlflow` | Otwarty grot, między akcjami                                |
| `objectflow`  | Otwarty grot, dla obiektów przekazywanych między akcjami    |
| `interrupts`  | Otwarty grot i błyskawica w poprzek linii                   |
| `annotates`   | Linia kreskowana bez grotów, od komentarza lub ograniczenia |

### Co mówi o nich manifest

| Rodzaj                   | Klucz      | Co podaje                                               |
| ------------------------ | ---------- | ------------------------------------------------------- |
| `composes`, `aggregates` | `ends`     | Agregację przy źródle, `composite` lub `shared`         |
| `provides`, `requires`   | `row`      | Wiersz komponentu, któremu odpowiada linia              |
| `provides`               | `connects` | Linia narysowana na płótnie do interfejsu to `provides` |

`connects` w `provides` przyjmuje linię, która zaczyna się od klasy, komponentu, części, portu, węzła, urządzenia, środowiska wykonawczego lub artefaktu. Klucze te opisuje strona [Rodzaje relacji w manifeście](relationships.md).

## Notacja

`uml:interfacelists` rysuje interfejsy komponentu jako dwie listy nazw w jego prostokącie, zamiast kul i gniazd. Widok wybiera ją przez `notation uml:interfacelists`, jak opisuje strona [Interfejsy udostępniane i wymagane](../dsl/provided-and-required-interfaces.md#interfejsy-jako-listy).

W manifeście notacja podaje `listed: true` dla `interface` ([Co rysuje tylko notacja](notation-drawings.md#interfejsy-jako-listy)).

## Importery

Te rodzaje zapisują importery PlantUML, Mermaid i draw.io, razem z wierszem `import "uml"`.
