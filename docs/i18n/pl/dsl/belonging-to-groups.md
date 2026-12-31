# Należenie do grup

Niektóre grupy przecinają drzewo elementów: partycje czynności (swimlane) albo region przerywalny. Zbiór generalizacji grupuje tylko linie. Element lub linia wymienia przez `in` grupy, do których należy, i zostaje tam, gdzie go zadeklarowano:

```
kind partition = group { shape swimlane }
kind region = group { dashed true }

model {
  finance = partition "Finance"
  logistics = partition "Logistics"
  europe = partition "Europe"
  cancellable = region "Cancellable"

  bill = process "Bill" in finance europe cancellable
  pack = process "Pack" in logistics europe
  bill -> pack in cancellable          // a line is in a group too
}
```

`in` to nie `group "Build" { … }`, który grupuje deklaracje zapisane w jego środku.

## Zapisywanie klauzuli

- `in` wymienia jedną lub więcej grup, w tym samym wierszu co `in`.
- Każda grupa jest wskazywana od najbliższego zakresu na zewnątrz, zadeklarowana wcześniej lub później.
- Klauzulę mogą mieć i element, i linia. To jedna klauzula, zapisywana raz: drugie `in` daje ostrzeżenie, a wygrywa ostatnie.
- Przy linii stoi w nagłówku, przed wierszami `source` i `target`. Zapisana w wierszu końca, zamyka fakty o tym końcu.

### Gdzie kończy się lista

Po pierwszej grupie następne słowo może zakończyć listę:

| Następne słowo                                                     | Czy kończy listę?                                                  |
| ------------------------------------------------------------------ | ------------------------------------------------------------------ |
| Słowo innej klauzuli lub fakt o końcu: `tag`, `source`, `shared` … | Tak                                                                |
| Wiersz przegródki lub fakt tekstowy                                | Tak                                                                |
| Fakt ze słowem lub nazwą                                           | Nie, więc fakty stoją przed `in` ([Fakty rodzajów](kind-facts.md)) |

Grupę, której nazwa zakończyłaby listę, zapisuje się tam ścieżką z `.` (`p.source`). Gdy leży na najwyższym poziomie albo jakiś element zajmuje tam każdą taką ścieżkę, zapisuje się ją od najwyższego poziomu: `.source` (zobacz [Odwołania](references-and-diagnostics.md#od-najwyższego-poziomu)).

## Co może być grupą

| Dla      | Grupą jest                                                                    |
| -------- | ----------------------------------------------------------------------------- |
| Elementu | Każdy element, który [może zawierać inne](what-can-contain-other-elements.md) |
| Linii    | Każdy element oprócz portu. Linia nigdy nie jest grupą                        |

Grupą nie może być sam element, to, co go zawiera, ani to, co on zawiera. Wymienienie grupy dwa razy daje ostrzeżenie.

Port też nie należy do żadnej grupy: leży na krawędzi właściciela, więc `in` pisze się przy właścicielu.

Usunięcie grupy odłącza od niej członków, a zmiana jej nazwy poprawia ich `in`.

## Jak widok rysuje grupę

To, jak widok rysuje grupę, wynika z jej kształtu.

| W widoku                                       | Grupa jest rysowana jako                                                                        |
| ---------------------------------------------- | ----------------------------------------------------------------------------------------------- |
| `layered`, gdy kształtem grupy jest `swimlane` | Tor: jego członkowie są rozmieszczeni w jego pasie, a tory leżą obok siebie w poprzek przepływu |
| `layered`, gdy ma inny kształt                 | Prostokąt wokół członków, jak region przerywalny                                                |
| `tree`, `grid`, `radial` lub `force`           | Prostokąt wokół członków, także dla grupy `swimlane`                                            |
| `fixed`                                        | Prostokąt wokół członków, gdy grupa nie jest przypięta                                          |

Wyjątkiem są zbiór kategorii i łuk wykluczający: zawierają linie i są z nich rysowane (zobacz [Zbiory kategorii i łuki wykluczające](category-sets-and-exclusive-arcs.md)).

Linia do grupy kończy się na jej prostokącie. Grupa w kontenerze zostaje w jego środku.

### Tory, które się krzyżują

Gdy dwa tory mają wspólnego członka, krzyżują się i tworzą siatkę. Jeden zestaw biegnie w poprzek przepływu, a drugi wzdłuż niego, jak partycje czynności w dwóch wymiarach.

Trzy tory, z których każdy ma wspólnego członka z dwoma pozostałymi, nie mogą utworzyć siatki. Z dwóch krzyżujących się torów, które biegłyby w tę samą stronę, zadeklarowany później jest rysowany jako prostokąt wokół członków.

## Tory i grupy BPMN

Tory i grupy BPMN to właśnie takie grupy. Węzeł przepływu należy do swojej puli i mówi, który tor go wymienia, więc przeniesienie go do innego toru zmienia jedną klauzulę, a nie jego identyfikator:

```
import "bpmn"

model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales"
    billing = bpmn:lane "Billing"
    review = bpmn:usertask "Review order" loop parallel in sales
    charge = bpmn:servicetask "Charge card" in billing audited
    review -> charge
  }
  audited = bpmn:group "Audited"    // a group (a category value) gathers across lanes and pools
}
```

`bpmn:lane` jest właścicielem tylko swoich torów podrzędnych: tor zagnieżdżony deklaruje się w jego torze. Wszystko inne zadeklarowane w torze to błąd, który pokazuje, jakie `in` napisać.

Układ automatyczny nie rozmieszcza jeszcze torów zagnieżdżonych: tor zewnętrzny nie jest rysowany jako pas torów podrzędnych. Widok fixed i każdy zaimportowany plik rysują je tam, gdzie są przypięte.

### Przynależności, których BPMN nie wyraża

Każda z nich daje ostrzeżenie:

- Tor innego procesu niż ten, w którym element jest bezpośrednio zadeklarowany: innej puli, puli wokół jego podprocesu albo tor na najwyższym poziomie modelu.
- Dwa tory z jednego zestawu torów: `in sales billing`.
- Tor i tor, który go zawiera.

### Import i eksport

Import i eksport BPMN odczytują i zapisują członków toru jako jego `flowNodeRef`, a członków grupy jako `categoryValueRef` każdego elementu przepływu w niej.

Import DMN zapisuje decyzje usługi decyzyjnej jako jej członków przez `in`, bo decyzje w DMN należą do modelu, a usługa tylko je wymienia. Przy każdej decyzji, która nie jest wynikiem usługi, zapisuje `encapsulated true`.
