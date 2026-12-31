# Wiersz poleceń

`diadraw` sprawdza, formatuje, rysuje i konwertuje diagramy w terminalu, skrypcie lub CI. Jak go zdobyć, opisuje strona [Instalacja DiaDraw](install.md#wiersz-poleceń).

```bash
diadraw check shop.draw                  # is the text right?
diadraw render shop.draw -o shop.svg     # draw it
```

## Polecenia

| Polecenie                         | Do czego służy                                                         |
| --------------------------------- | ---------------------------------------------------------------------- |
| [`check`](#sprawdzanie)           | Zgłasza błędy w pliku                                                  |
| [`render`](#rysowanie)            | Rysuje widok jako SVG, PNG lub PDF albo zapisuje plik draw.io lub BPMN |
| [`format`](#formatowanie)         | Zapisuje tekst w postaci standardowej                                  |
| [`import`](#importowanie)         | Zamienia plik innego narzędzia na plik `.draw`                         |
| [`strip`](import-properties.md)   | Usuwa to, co import zachował dla innego narzędzia                      |
| [`lib`](../libraries/commands.md) | Tworzy i instaluje biblioteki kształtów                                |
| [`mcp`](agents.md)                | Uruchamia serwer, z którego korzystają agenci AI                       |
| `lsp`                             | Uruchamia serwer języka, z którego korzystają edytory                  |

`diadraw --help` wymienia wszystkie opcje. Żadne polecenie nie korzysta z sieci.

## Sprawdzanie

```bash
diadraw check shop.draw
```

Dla pliku bez błędów pojawia się `shop.draw: ok`. Błąd podaje wiersz i kolumnę, a często też sposób naprawy:

```text
shop.draw:2:3: error: Unknown element "a"; declare it in the model first, as a = container "a"
```

`--lint` ostrzega też o kształtach spoza notacji widoku, na przykład o klasie UML w widoku C4. Z powodu ostrzeżeń polecenie nie kończy się niepowodzeniem. Zobacz [Sprawdzanie notacji widoku](notation-check.md).

`check` czyta jeden plik naraz. Aby sprawdzić kilka, użyj [pętli](#w-skrypcie-lub-ci).

## Rysowanie

O formacie decyduje końcówka nazwy pliku wyjściowego:

```bash
diadraw render shop.draw --view context -o context.png --scale 2
```

| Plik wyjściowy         | Zawartość        |
| ---------------------- | ---------------- |
| `.svg`, `.png`, `.pdf` | Jeden widok      |
| `.drawio`, `.bpmn`     | Wszystkie widoki |

| Opcja         | Do czego służy                                                                |
| ------------- | ----------------------------------------------------------------------------- |
| `--view NAME` | Rysuje ten widok. Bez tej opcji pierwszy                                      |
| `--scale N`   | Zagęszcza PNG: `2` daje dwa razy więcej pikseli w każdym kierunku. Najwyżej 8 |

Bez `-o` polecenie `render` wypisuje SVG. Plik z błędami nie jest rysowany: `render` zgłasza je tak samo jak `check`.

## Formatowanie

`format` wypisuje tekst w postaci standardowej. `--write` zamiast tego zmienia plik:

```bash
diadraw format shop.draw --write
```

Co się wtedy zmienia, opisuje [Formatowanie tekstu](formatting.md).

## Importowanie

```bash
diadraw import diagram.mmd -o diagram.draw
```

O tym, co to za plik, mówi jego nazwa lub treść. Jeśli żadna z nich tego nie mówi, dodaj `--from`:

| Opcja                      | Do czego służy                                                                           |
| -------------------------- | ---------------------------------------------------------------------------------------- |
| `--from FORMAT`            | Czyta plik jako `mermaid`, `plantuml`, `structurizr`, `drawio`, `bpmn`, `dmn` lub `cmmn` |
| `--geometry drop`          | Pomija położenia, aby układ diagramu zrobił DiaDraw                                      |
| `--drawio-properties drop` | Pomija to, [czego potrzebuje tylko draw.io](import-properties.md)                        |

To, czego nie udało się przenieść, jest zgłaszane z numerem wiersza, a reszta zostaje zaimportowana. Co przenosi każdy format, mówi [Import i eksport](import-export.md).

## W skrypcie lub CI

| Kod wyjścia | Znaczenie                                                              |
| ----------- | ---------------------------------------------------------------------- |
| 0           | Udało się. Import, który coś pominął, też kończy się kodem 0           |
| 1           | Diagram ma błędy albo pliku nie można odczytać lub zapisać             |
| 2           | Polecenie jest niezrozumiałe albo `import` nie rozpoznał formatu pliku |

To sprawdza każdy diagram w folderze i kończy się niepowodzeniem, gdy któryś ma błąd:

```bash
status=0
for file in docs/diagrams/*.draw; do
  diadraw check "$file" || status=1
done
exit $status
```

Diagram, który używa tylko bibliotek wbudowanych, niczego więcej nie potrzebuje. Przy innych bibliotekach dodaj do repozytorium [`diadraw-lock.json`](../libraries/resolution.md) i wymienione w nim pliki bibliotek, a najpierw uruchom `diadraw lib install`. Kiedy to polecenie kończy się niepowodzeniem, mówi [Co sprawdza lib install](../libraries/commands.md#co-sprawdza-lib-install).
