# Co kończy się ze swoim wierszem

To szósta z [reguł wierszy](lines.md). Wewnątrz instrukcji te jej części kończą się ze swoim wierszem:

| Co kończy się ze swoim wierszem | Które                                                                                   |
| ------------------------------- | --------------------------------------------------------------------------------------- |
| Lista nazw                      | Ta po `include`, `exclude`, `align`, `order`, `around`, `over` i `in`                   |
| Fakty końca linii               | Te po `source` lub `target`                                                             |
| Krok zakończony nazwą           | `activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to` i `… before …` |
| Nazwa                           | Ta po `on`                                                                              |

Lista i fakty końca linii przyjmują dowolnie wiele słów, więc kończy je koniec wiersza: słowa z następnego wiersza nie są czytane jako ich dalszy ciąg. Nazwa w kroku i nazwa po `on` stoją w tym samym wierszu co słowo kluczowe. [`over`](#over-bez-nazwy-w-swoim-wierszu) działa inaczej, gdy w jego wierszu nie ma nazwy.

Dlatego `source`, `target`, `on`, `in` i fakty końca linii są klauzulami w wierszu, który ciągnie instrukcję dalej, a nazwami w osobnym wierszu. Element może więc nazywać się `source` albo `in`, a wiersz zaczynający się od tej nazwy zaczyna instrukcję o nim.

## Następny wiersz zaczyna następną klauzulę

Wiersz, który ciągnie instrukcję dalej, zaczyna jej następną klauzulę. Tutaj lista po `align` kończy się ze swoim wierszem, a wcięty wiersz podaje następną klauzulę `align`, czyli `horizontally`:

```
view v {
  include *
  align customer shop
    horizontally
}
```

Fakty końca linii działają tak samo: kończą się ze swoim wierszem albo na słowie następnej klauzuli, także na `source` lub `target` drugiego końca. Tutaj każdy koniec ma osobny wiersz, tak jak zapisuje je DiaDraw:

```
import "uml"

model {
  loan = uml:class "Loan"
  item = uml:class "Item"
  loan -[uml:associates]-> item "of"
    source multiplicity "0..*" qualifier "copy: Int"
    target navigable
}
```

## Lista nie może zająć kilku wierszy

Nazwy po `include`, `exclude`, `align`, `order` lub `around` napisane w następnym wierszu to błąd, który mówi, żeby zapisać je w wierszu listy:

```
view v {
  include api
    web                        // error: a list of names ends with its line
}
```

Długą listę zapisz jako kilka instrukcji. `include` i `exclude` można napisać tyle razy, ile trzeba:

```
view v {
  include customer shop
  include payments warehouse
}
```

## Każde słowo po `include` lub `exclude` jest nazwą

Każde słowo po `include` lub `exclude` w tym samym wierszu jest nazwą (albo selektorem `tag "…"`, który [łączy się z nazwą przed nim](views-and-scenarios.md#widoki-i-selektory)). Dlatego `include api layout web` wymienia trzy elementy, z których jeden nazywa się `layout`. Jeśli żaden element nie ma tej nazwy, błąd mówi, żeby zacząć `layout` w osobnym wierszu:

```
view v {
  include api layout direction right   // error: start layout on a line of its own
}
```

Pozostałe listy kończą się też na własnych słowach w tym samym wierszu:

| Lista po | Kończy się na                                                                                    |
| -------- | ------------------------------------------------------------------------------------------------ |
| `align`  | `horizontally` lub `vertically`                                                                  |
| `pin`    | `first` lub `last`                                                                               |
| `around` | `style`, [usuniętym zapisie](keywords.md#usunięte-zapisy) czytanym tylko ze względu na jego błąd |
| `in`     | Słowie następnej klauzuli                                                                        |

W `align` oraz w `pin` zakończonym na `first` lub `last` `tag "…"` także jest selektorem i łączy się z rodzajem przed nim.

## `over` bez nazwy w swoim wierszu

Krok z `over` czyta nazwy z następnego wiersza, gdy nie ma żadnej w wierszu samego `over`: `note "n" over`, a pod nim wcięte `web api`, czyta się jak `note "n" over web api`. Czytany jest tylko ten jeden wiersz: nazwa w wierszu po tym, który zawiera nazwy dla `over`, to błąd.

## Błędy w skrócie

| Co napisano                                                                                                 | Co mówi błąd, na przykład                                                         |
| ----------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| Nazwy po `include`, `exclude`, `align`, `order` lub `around` w następnym wierszu                            | a list of names ends with its line                                                |
| Grupę po `in` albo nazwę po `on` w następnym wierszu                                                        | "ops" is no clause of this declaration: a clause has a value on its line          |
| Fakt końca linii w następnym wierszu. `multiplicity` ma własny komunikat                                    | `` `navigable` says what a line says about one of its ends, on that end's line `` |
| Uczestnika kroku w następnym wierszu                                                                        | Expected a participant on the same line                                           |
| Komunikat, który podaje krok `time … at`, `duration … from … to` lub `… before …`, w następnym wierszu      | Expected a message's name on the same line                                        |
| Nazwę dla `over`, w notatce, kroku ref, kontynuacji lub niezmienniku, w wierszu po tym, który zawiera nazwy | a line indented under a statement goes on with it                                 |
| Niezadeklarowany element nazwany jak słowo kluczowe widoku na liście `include` lub `exclude`                | start layout on a line of its own (po „Unknown element”)                          |

Słowo w następnym wierszu, którego lista by nie przyjęła, na przykład nazwa, której nie ma żaden element, daje `a line indented under a statement goes on with it` zamiast pierwszego z tych błędów.

Błędy pozostałych reguł są na stronie [Wiersze i instrukcje](lines.md#błędy-w-skrócie).
