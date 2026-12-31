# Przyłączone elementy i linie na liniach

`on` przyłącza element do innego elementu lub do linii: zdarzenie brzegowe do jego zadania, klasę asocjacyjną lub notatkę do linii. Linia także może kończyć się na linii.

## `on`

```
import "bpmn"

model {
  review = bpmn:task "Review"
  late = bpmn:boundary "Late" on review trigger timer
}
```

`on` wskazuje element tak jak koniec linii: od najbliższego zakresu na zewnątrz, zadeklarowany wcześniej lub później. Nazwa stoi w tym samym wierszu co `on`.

Mówi, do czego element należy, a nie gdzie jest rysowany: miejsce nadal wyznacza widok. Usunięcie elementu usuwa to, co jest do niego przyłączone, a zmiana jego nazwy poprawia `on`.

`on` nie może wskazywać:

- samego elementu;
- tego, co element zawiera;
- elementu, który sam jest do niego przyłączony.

`on` i wiersze przegródek należą do elementów, a `source` i `target` do linii. Zapisane przy tym drugim, są błędem.

## Linie na liniach

Linię, która ma nazwę, można wskazać tam, gdzie element: w `on` elementu i jako koniec innej linii. Klasa asocjacyjna UML i notatka o linii są `on` tej linii, a zależność może się na niej kończyć:

```
import "uml"

model {
  student = uml:class "Student"
  course = uml:class "Course"
  enrol = student -[uml:associates]-> course "enrols in"
  enrolment = uml:class "Enrolment" on enrol
    attribute "grade: Grade"
  rule = uml:comment "Closes at week 3" on enrol
  audit = uml:class "Audit"
  audit -[uml:depends]-> enrol
}
```

### Nazywanie linii

Wskazać można tylko linię zadeklarowaną z nazwą (`enrol = …`) i tylko tą nazwą: linia zadeklarowana w bloku elementu to nadal `enrol`, bez ścieżki tego bloku. Linia może być zadeklarowana przed tym, co ją wskazuje, lub po nim, w tym samym pliku.

Linia bez nazwy nie ma czego podać, więc najpierw nadaj jej nazwę. Płótno robi to samo, gdy [upuszczasz na nią linię](../guide/relationships.md#kończenie-linii-na-linii).

Nazwa elementu wygrywa z taką samą nazwą linii. Linia nie może nosić nazwy elementu z najwyższego poziomu modelu: to błąd.

Linia nie może kończyć się na sobie ani na linii, która sama się na niej kończy.

### Jak to jest rysowane

| Zapis                            | Rysunek                                               |
| -------------------------------- | ----------------------------------------------------- |
| Element `on` linii               | Kreskowane łącze od krawędzi elementu do środka linii |
| Linia, która kończy się na linii | Osobna linia do środka tamtej linii, ze swoim grotem  |

Kreskowanym łączem UML rysuje klasę asocjacyjną i zakotwiczenie notatki, więc notatkę o linii zapisuje się jako `on` tej linii. Widok rysuje łącze albo linię na linii, gdy pokazuje i tę linię, i drugi koniec.

### Usuwanie i zmiana nazwy

- Usunięcie linii usuwa linie, które się na niej kończą, tak jak usunięcie elementu usuwa linie, które go dotykają.
- Element na tej linii zostaje, do niczego nieprzyłączony.
- Zmiana nazwy linii poprawia to, co ją wskazuje, a linia, którą coś wskazuje, zachowuje nazwę.

Element `on` elementu (zdarzenie brzegowe) należy do niego i znika razem z nim. Klasa lub notatka na linii ma własne składowe i tekst, których usunięcie linii nie powinno zabierać.

## Co zapisują importy i eksporty

| Format  | Co jest odczytywane i zapisywane                                                                                                      |
| ------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| BPMN    | Import zapisuje `attachedToRef` zdarzenia brzegowego jako `on`, a eksport zapisuje `on` z powrotem jako `attachedToRef`               |
| CMMN    | Import zapisuje kryterium wejścia lub wyjścia jako `on` jego elementu planu                                                           |
| draw.io | Import odczytuje pierwszą kreskowaną krawędź bez grotów i etykiety, od kształtu do krawędzi, jako `on`                                |
| draw.io | Każdą inną krawędź, której końcem jest krawędź, odczytuje jako linię na tamtej linii. Eksport zapisuje obie z powrotem jako krawędzie |
