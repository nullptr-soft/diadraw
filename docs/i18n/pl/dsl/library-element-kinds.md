# Rodzaje elementów z bibliotek

Biblioteka może dodawać rodzaje elementów (`kinds` w jej manifeście, zobacz [Rodzaje w manifeście](../libraries/kinds.md)). Dokument podaje je przez alias biblioteki, tak jak jej kształty:

```
import "acme-platform@^1" as acme

model {
  orders = acme:service "Orders" classifier "Go"
  events = acme:topic "Order events"
  jobs = acme:queue "Jobs" {
    worker = component "Worker"
  }
  orders -> events "publishes"
}
```

Rodzaj jest przechowywany tak, jak go zapisano, `acme:topic`, więc zachowują go model i zapisany tekst. Rodzaje z bibliotek zawsze mają alias, więc nigdy nie mylą się z wbudowanymi ani ze sobą nawzajem.

## Jak rysowany jest element rodzaju z biblioteki

Element rodzaju z biblioteki rysuje się w kształcie tego rodzaju (rysunku z biblioteki lub kształcie podstawowym) i w jego kolorach, chyba że ustawia własny `shape` lub `style`.

Z dziećmi rysuje się jako granica, z rysunkiem rodzaju w rogu, jeśli rodzaj go ma. Etykieta granicy zawiera klasyfikatory elementu, a gdy ich nie ma, stereotyp rodzaju (`Jobs [queue]`), tak jak przy rodzajach C4.

Niektóre rodzaje traktują swoje dzieci inaczej:

| Rodzaj                    | Jego dzieci                                                  |
| ------------------------- | ------------------------------------------------------------ |
| Rysowany jako `looplimit` | Element jest rysowany jako pętla wokół nich                  |
| Zamknięty                 | Są definicją elementu, rysowaną tylko w widoku tego elementu |

O rodzajach zamkniętych mówi opis `*` na stronie [Widoki i selektory](views-and-scenarios.md#widoki-i-selektory).

Widok może rysować rodzaje z biblioteki inaczej dzięki `notation`, jeśli biblioteka to oferuje (zobacz [Notacje](notations.md)).

## Kształt, który jest też rodzajem

Kształt z biblioteki, który mówi, jaki rodzaj elementu rysuje (jego `kind` w manifeście), jest też rodzajem. Dlatego `db = team:store "Orders"` rysuje ten kształt, tak samo jak `db = database "Orders"` ze `style db { shape team:store }`.

Rodzaj z biblioteki ma pierwszeństwo przed kształtem o tej samej nazwie: gdy biblioteka ma też rodzaj `store`, `team:store` jest tym rodzajem.

Kształty biblioteki c4 żadnego nie podają: są wyglądami (`style db { shape c4:database }`), a elementy C4 to rodzaje wbudowane i rodzaje tej biblioteki.

## Co jest zgłaszane

| Zapis                                                             | Zgłaszane jako                                                          |
| ----------------------------------------------------------------- | ----------------------------------------------------------------------- |
| Rodzaj, którego aliasu nie deklaruje żaden `import`               | Ostrzeżenie parsera                                                     |
| Rodzaj, którego biblioteka nie ma                                 | Ostrzeżenie przy zapisanym rodzaju, z najbliższym rodzajem z biblioteki |
| Rodzaj relacji z biblioteki przy elemencie                        | Ostrzeżenie, które mówi, żeby zapisać go w strzałce                     |
| Kształt z biblioteki, który nie jest rodzajem                     | Ostrzeżenie, które pokazuje, jak narysować go jako kształt              |
| Rodzaj, któremu biblioteka zmieniła nazwę                         | Błąd, który pokazuje nowy zapis                                         |
| Rodzaj, na którym tylko buduje się inne, na przykład `bpmn:event` | Błąd, który wymienia rodzaje na nim zbudowane                           |

Przy `er:attribute2` ostrzeżenie pyta: did you mean `er:attribute`? Element rodzaju, którego biblioteka nie ma, rysuje się jako prostokąt w kolorach domyślnych.

Rodzaje z wbudowanych bibliotek są sprawdzane podczas czytania tekstu, w każdym edytorze. Biblioteka na dysku jest sprawdzana tam, gdzie biblioteki są rozwiązywane: przez `diadraw check`, `diadraw render` i serwer języka. W obu przypadkach dokument z takimi ostrzeżeniami nadal daje model.
