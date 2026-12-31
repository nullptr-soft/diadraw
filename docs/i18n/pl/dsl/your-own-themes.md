# Własne motywy

Dokument deklaruje motyw z treścią i wybiera go tak jak wbudowany:

```
theme brand extends dark {
  background "#101418"
  fontFamily "IBM Plex Sans, sans-serif"
  style * { fill "#1e293b" }
  style person { fill "#08427b" stroke "#052e56" fontColor "#ffffff" }
  style tag "external" { fill "#444444" }
  style relationship { stroke "#9aa5b1" fontColor "#cbd5e1" }
}

theme brand
```

## Co rozszerza

`extends` podaje motyw wbudowany, inny zadeklarowany motyw albo motyw z biblioteki. Bez niego motyw zaczyna od `default`. Każdy motyw zmienia tylko to, co ustawia.

Motywy dostarczają też biblioteki (zobacz [Manifest](../libraries/manifest.md)). Przy `import "acme-brand@^1" as acme` `theme acme:corporate` wybiera taki motyw, a `theme mine extends acme:corporate { … }` buduje na nim własny.

## Klucze motywu

| Klucz                      | Co ustawia                                                                                                   |
| -------------------------- | ------------------------------------------------------------------------------------------------------------ |
| `background`               | Tło                                                                                                          |
| `fontFamily`               | Czcionkę                                                                                                     |
| `fontSize`                 | Rozmiar tekstu tam, gdzie nie ustawia go żadna reguła. `fontSize` z reguły wygrywa dla tego, co ona obejmuje |
| `smallFontSize`            | Rozmiar małego tekstu, na przykład etykiety linii                                                            |
| `boundary`, `boundaryText` | Ramki kontenerów i grup oraz ich tekst                                                                       |
| `surface`                  | Aktywacje i puste groty                                                                                      |
| `dividerFill`              | Wypełnienie za etykietą przekładki w diagramie sekwencji                                                     |
| `labelText`                | Etykiety poza kształtem                                                                                      |

`background`, `boundary`, `boundaryText`, `surface`, `dividerFill` i `labelText` przyjmują [kolor](styles-and-themes.md#kolory), tak jak klucze kolorów w bloku stylu.

## Reguły

Wszystko inne w motywie to reguły `style`, pisane tak jak w dokumencie:

| Reguła                                                       | Co stylizuje                        |
| ------------------------------------------------------------ | ----------------------------------- |
| `style *`                                                    | Każdy element                       |
| `style person`, `style uml:class`                            | Rodzaj, także z biblioteki          |
| `style tag "external"`                                       | Znacznik                            |
| `style relationship`                                         | Każdą linię                         |
| `style relationship uml:inherits`                            | Rodzaj relacji                      |
| Znacznik po `*`, rodzaju, `relationship` lub rodzaju relacji | Te z nich, które mają ten znacznik  |
| `style note`                                                 | Także notatki, które są dekoracjami |

Motyw służy każdemu dokumentowi, więc jego reguły podają rodzaje i znaczniki i kolorują to, co rysuje dokument:

| W regule                                                                          | Co się dzieje                                    |
| --------------------------------------------------------------------------------- | ------------------------------------------------ |
| Identyfikator elementu lub nazwa linii                                            | Błąd                                             |
| `shape`                                                                           | Błąd                                             |
| `labelAt` albo `align` i `verticalAlign` linii                                    | Ostrzeżenie: o miejscu etykiet decyduje dokument |
| Rodzaj, którego nie ma żaden element, deklaracja, biblioteka ani zestaw wbudowany | Ostrzeżenie, tak jak w dokumencie                |

Reguły motywu mają wcięcie. `style` na początku wiersza kończy motyw, w którym brakuje `}`, tak samo jak w dokumencie.

## Które miejsce zajmują jego reguły

Motyw to najniższa warstwa wyglądu rysunku i tylko jego reguły znaczników, oprócz reguły `external`, stoją wyżej. Kolejność oraz to, co ona oznacza dla etykiety poza kształtem, opisuje strona [Który styl wygrywa](which-style-wins.md#gdzie-działają-reguły-motywu).

## Usunięte zapisy

Przed regułami pisano `node kind { … }`, `edge` i `edgeText`. Każde z nich to błąd, który mówi, jaką regułę napisać:

| Było                  | Napisz                               |
| --------------------- | ------------------------------------ |
| `node default { … }`  | `style * { … }`                      |
| `node external { … }` | `style tag "external" { … }`         |
| `node person { … }`   | `style person { … }`                 |
| `edge`                | `style relationship { stroke … }`    |
| `edgeText`            | `style relationship { fontColor … }` |

## Co jest zgłaszane

| Zapis                        | Co się dzieje |
| ---------------------------- | ------------- |
| Nieznany klucz               | Ostrzeżenie   |
| Nieznany motyw po `extends`  | Ostrzeżenie   |
| Nazwa zadeklarowana dwa razy | Błąd          |
| Nazwa wbudowanego motywu     | Błąd          |
| Cykl `extends`               | Błąd          |

Motyw, którego nie da się rozwiązać, rysuje się jako `default`.
