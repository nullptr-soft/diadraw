# DiaDraw w VS Code

Rozszerzenie rysuje plik `.draw` na płótnie obok jego tekstu. Edytować możesz jedno i drugie, tak jak w aplikacji internetowej. Nie ma jeszcze wersji do pobrania: [zbuduj je ze źródeł](install.md#ze-źródeł).

## Pierwsze kroki

Te polecenia są w palecie poleceń (Command Palette), pod **DiaDraw:**.

| Aby                            | Uruchom                               |
| ------------------------------ | ------------------------------------- |
| Zacząć nowy diagram            | **DiaDraw: New Diagram**              |
| Zacząć od przykładu            | **DiaDraw: Open Example…**            |
| Narysować otwarty plik `.draw` | **DiaDraw: Open Preview to the Side** |
| Używać samego płótna           | **DiaDraw: Open Canvas**              |
| Wczytać plik innego narzędzia  | **DiaDraw: Import Diagram…**          |

Ikona **DiaDraw** na pasku aktywności (Activity Bar) otwiera panel boczny z widokami diagramu i kształtami, które możesz dodać.

**DiaDraw: Get Started** to wprowadzenie w trzech krokach.

## W tekście

| Co dostajesz                                         | Jak                                                                        |
| ---------------------------------------------------- | -------------------------------------------------------------------------- |
| Kolorowanie składni                                  | W plikach `.draw` i w blokach ` ```diadraw ` w Markdownie                  |
| Błędy podczas pisania                                | W tekście i na panelu Problems                                             |
| Podpowiedzi                                          | Podczas pisania albo po naciśnięciu klawisza, który ma do tego Twój edytor |
| Czym jest dana nazwa                                 | Najedź na nią kursorem                                                     |
| Skok do miejsca, w którym element jest zadeklarowany | **Go to Definition**                                                       |
| Części pliku                                         | Outline                                                                    |
| Poprawka błędnie wpisanej nazwy                      | Żarówka albo **Quick Fix…**                                                |
| Uporządkowany tekst                                  | **Format Document**                                                        |

## Na płótnie

Płótno działa tak jak w aplikacji internetowej, więc obowiązuje tu też [podręcznik](README.md): [przesuwanie](moving.md), [łączenie](relationships.md), [dodawanie notatek](annotating-a-view.md) i cała reszta. Każda zmiana na płótnie to jeden krok dla Undo w VS Code.

Te rzeczy mają w VS Code inne miejsce:

| Aby                                     | W VS Code                                           |
| --------------------------------------- | --------------------------------------------------- |
| Dodać kształt                           | Panel boczny, **Add Shape** na płótnie albo Shift+A |
| Zmienić kształt lub linię               | **Properties** na pasku płótna                      |
| Wybrać, dodać lub przemianować widok    | Kliknij nazwę widoku nad płótnem                    |
| Zaprezentować diagram                   | **DiaDraw: Present Diagram**                        |
| Wyeksportować go                        | **DiaDraw: Export Diagram…**                        |
| Udostępnić go jako link                 | **DiaDraw: Share Link…**                            |
| Przejść z tekstu na płótno i z powrotem | **Reveal on Canvas**, **Reveal in Source**          |

Dopóki w tekście jest błąd, płótno pokazuje ten błąd i nie można go edytować.

## Czym różni się od aplikacji

- Strony PDF są obrazami. Jeśli rysunek ma pozostać ostry, eksportuj do SVG.
- Nie można się tu zalogować do Google Drive ani OneDrive. Otwórz folder, który synchronizują one z Twoim komputerem.
- [Samouczki w aplikacji](tutorials.md) działają tylko w aplikacji internetowej i w aplikacji na komputer.

## Ustawienia

Szukaj w ustawieniach słowa `diadraw`. Wszystkie trzy są na początku wyłączone.

| Ustawienie                   | Do czego służy                                                       |
| ---------------------------- | -------------------------------------------------------------------- |
| **Check Notation**           | Ostrzega o kształtach spoza [notacji widoku](notation-check.md)      |
| **Format: Wrap Properties**  | Zapisuje właściwości długich instrukcji w osobnych wierszach         |
| **Format: Group Statements** | Przy formatowaniu dzieli model na elementy, połączenia i scenariusze |

Wcięcia mają taki rozmiar tabulatora, jaki ustawiono w edytorze.
