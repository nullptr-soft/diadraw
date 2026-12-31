# Rodzaje relacji

Rodzaj relacji mówi, co znaczy linia, i decyduje o jej rysunku. Zapisuje się go w `-[kind]->`:

```
import "uml"

kind weak = relationship { dashed true dashPattern "2 3" }
kind ping = async { stroke "#7c3aed" }

model {
  book -[uml:inherits]-> item
  library -[uml:composes]-> item "catalogue"
  orders ->> billing "order placed"      // -[async]->
  cache -[weak]-> store
  a <-[ping]-> b                         // both ends
}

style relationship uml:inherits { stroke "#999999" }
```

## Zapisywanie rodzaju

| Zapis            | Czym jest                                                             |
| ---------------- | --------------------------------------------------------------------- |
| `a ->> b`        | Wbudowany rodzaj `async`, rysowany linią kreskowaną                   |
| `a -[kind]-> b`  | Dowolny rodzaj: `async`, zadeklarowany lub z biblioteki, `alias:kind` |
| `a <-[kind]-> b` | Ten rodzaj, z grotami na obu końcach                                  |

Rodzaj, którego kierunek jest faktem, nie przyjmuje `<-`. Asocjację w obie strony zapisuje się jako `-[bpmn:association]-> … towards both`, a `<-[bpmn:association]->` daje ostrzeżenie.

`print` zapisuje `->>` dla `async`, `-[kind]->` dla innych rodzajów i `->`, gdy rodzaju nie ma. Znaczniki pozostają dowolnymi oznaczeniami: nie zastępują już znaczenia linii.

## Rodzaje z bibliotek

| Biblioteka  | Rodzaje relacji                                                                                                                                                                                                                                                                                                  |
| ----------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `uml`       | `associates`, `connects`, `inherits`, `realizes`, `substitutes`, `binds`, `composes`, `aggregates`, `depends`, `requires`, `provides`, `imports`, `merges`, `applies`, `deploys`, `manifests`, `flows`, `extension`, `extends`, `includes`, `annotates`, `transition`, `controlflow`, `objectflow`, `interrupts` |
| `bpmn`      | `messageflow`, `association`, `dataassociation`, `conversationlink`                                                                                                                                                                                                                                              |
| `flowchart` | `transport`, `link`, `deferred`, `jump`, `annotates`                                                                                                                                                                                                                                                             |

Biblioteki deklarują własne rodzaje w `relationships` swojego manifestu (zobacz [Rodzaje relacji w manifeście](../libraries/relationships.md)).

### Słowa kluczowe na liniach UML

Zależności ze słowem kluczowym z biblioteki uml zapisują to słowo na linii:

| Zapis                                  | Co rysuje                                                  |
| -------------------------------------- | ---------------------------------------------------------- |
| `-[uml:imports]->`                     | «import»                                                   |
| `-[uml:includes]->`                    | «include»                                                  |
| `-[uml:deploys]->`                     | «deploy»                                                   |
| `-[uml:merges]-> classifier "deep"`    | «merge, deep»: `classifier` linii stoi po słowie kluczowym |
| `-[uml:depends]-> classifier "access"` | «access», czyli import prywatny                            |

Słowo kluczowe innego rodzaju zapisuje się jako `uml:depends` z takim klasyfikatorem, tak jak import prywatny. Krawędź przerywająca, `uml:interrupts`, ma w środku znak błyskawicy.

## Własne rodzaje

`kind name = relationship { … }` deklaruje samodzielny rodzaj relacji. `kind name = async`, `= uml:depends` lub `= weak` buduje go na innym.

- Klucze są takie jak w bloku stylu relacji i są rysowane na rysunku podstawy.
- Rodzaj relacji nie ma `shape`.

## Bloki stylu dla rodzaju

Blok stylu dla rodzaju relacji zaczyna się od `relationship`: `style relationship uml:inherits { … }`.

- Blok rodzaju obejmuje też rodzaje na nim zbudowane. `style relationship async` zmienia też wygląd `ping`, ale blok samego `ping` ma pierwszeństwo.
- Nazwa linii pozostaje selektorem bez dodatków: `style calls { … }`.

## Ostrzeżenia i błędy

| Zapis                                                                     | Co się dzieje                                                             |
| ------------------------------------------------------------------------- | ------------------------------------------------------------------------- |
| Samo `style async { … }`                                                  | Błąd, który pokazuje zapis z `relationship`                               |
| Blok stylu dla rodzaju relacji z biblioteki, którego ta biblioteka nie ma | Ostrzeżenie, które podaje najbliższy rodzaj                               |
| Nieznany rodzaj w strzałce                                                | Ostrzeżenie                                                               |
| Rodzaj elementu w strzałce                                                | Ostrzeżenie                                                               |
| Rodzaj relacji przy elemencie                                             | Ostrzeżenie                                                               |
| Rodzaj relacji z biblioteki, którego ta biblioteka nie ma, w strzałce     | Ostrzeżenie                                                               |
| Rodzaj elementu z biblioteki, którego ta biblioteka nie ma                | Ostrzeżenie w miejscu zapisu, z najbliższym rodzajem, który biblioteka ma |

Więcej o ostatnim wierszu mówi strona [Rodzaje elementów z bibliotek](library-element-kinds.md).
