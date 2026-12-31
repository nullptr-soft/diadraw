# Licencje

Każda biblioteka podaje licencję swoich rysunków w `license`, jako wyrażenie SPDX. Czytają je `lib build`, `lib add` i generator bibliotek wbudowanych, a potem nadają bibliotece status:

| Status       | Przypadek                                           | Co się dzieje                                            |
| ------------ | --------------------------------------------------- | -------------------------------------------------------- |
| `allowed`    | Licencja z listy dozwolonych, bez `licenseNotes`    | Biblioteka może być dostarczana z DiaDraw                |
| `restricted` | Licencja z listy dozwolonych, z `licenseNotes`      | Ostrzeżenie: wolno używać lokalnie, nie jest dostarczana |
| `disallowed` | Jedna z niedozwolonych licencji, wymienionych niżej | `lib build` kończy się błędem                            |
| `unknown`    | Cokolwiek innego                                    | Ostrzeżenie: wolno używać lokalnie, nie jest dostarczana |

`licenseNotes` zawiera warunki wykraczające poza licencję. Manifest bez `license` to błąd.

`lib add` z folderem biblioteki buduje ją, więc przy licencji `disallowed` także kończy się błędem. Gotowa już paczka jest dodawana z ostrzeżeniem.

## Lista dozwolonych licencji

Dozwolone są te licencje: `MIT`, `MIT-0`, `Apache-2.0`, `BSD-2-Clause`, `BSD-3-Clause`, `ISC`, `0BSD`, `CC0-1.0`, `CC-BY-4.0` i `Unlicense`.

Dozwolona jest też biblioteka, której manifest mówi `"license": "UNLICENSED"` i `"source": { "kind": "original" }`. Sprawdzanie uznaje ją za oryginalną pracę tego projektu.

## Licencje niedozwolone

Licencja jest `disallowed`, gdy jej nazwa zaczyna się od jednej z tych:

| Co robi licencja                                               | Początek nazwy                        |
| -------------------------------------------------------------- | ------------------------------------- |
| Zabrania użytku komercyjnego                                   | `CC-BY-NC`                            |
| Zabrania zmienionych kopii                                     | `CC-BY-ND`                            |
| Jest typu copyleft albo ogranicza, kto może uruchamiać program | `GPL`, `AGPL`, `LGPL`, `SSPL`, `BUSL` |
| Nie daje żadnej licencji                                       | `proprietary`                         |

## Wyrażenia z AND i OR

`OR` rozdziela możliwości, a `AND` łączy człony jednej możliwości. Wielkość liter nie ma znaczenia, a `+` na końcu nazwy jest pomijany.

| Status       | Wyrażenie                                                  | Przykład              |
| ------------ | ---------------------------------------------------------- | --------------------- |
| `allowed`    | Każdy człon jednej z możliwości jest na liście dozwolonych | `GPL-3.0-only OR MIT` |
| `disallowed` | Każda możliwość ma człon, który jest niedozwolony          | `MIT AND GPL-2.0`     |
| `unknown`    | Żaden z tych dwóch przypadków                              | `MPL-2.0`             |

„Niedozwolony” oznacza tu jedną z nazw z tabeli powyżej, a nie każdą nazwę spoza listy dozwolonych.

## Dwa wyjątki dla dostawców

AWS i Google publikują swoje ikony do diagramów bez własnej licencji, a biblioteki wbudowane dostarczają je w opublikowanej postaci. Dlatego dwie nazwy licencji są `allowed`, każda tylko dla jednej biblioteki wbudowanej:

| Nazwa licencji                      | Dozwolona dla                   |
| ----------------------------------- | ------------------------------- |
| `LicenseRef-AWS-Architecture-Icons` | `aws`: [Biblioteka aws](aws.md) |
| `LicenseRef-Google-Cloud-Icons`     | `gcp`: [Biblioteka gcp](gcp.md) |

Manifest musi mieć nazwę tej biblioteki i stronę dostawcy jako źródło, a nie może mieć dodatkowych warunków. W każdej innej bibliotece te dwie nazwy są `unknown`.

## Co jest dostarczane z DiaDraw

Do bibliotek wbudowanych trafiają z `assets/builtin/` tylko biblioteki `allowed`.

Zestawy szablonów draw.io są `restricted` i nie są dostarczane wcale. [Szablony draw.io](drawio-stencils.md) mówi, jak zbudować je samodzielnie. Dlaczego tak jest, wyjaśnia zapis decyzji [draw.io stencils are not shipped](../decisions/drawio-stencils-are-not-shipped.md) (po angielsku).
