# DiaDraw w Pythonie

Pakiet Pythona `diadraw` uruchamia ten sam silnik C++ co aplikacje i wiersz poleceń. Skrypt, notatnik lub krok budowania może sprawdzać, formatować, rysować i importować diagramy bez wywoływania programu `diadraw`. Działa na macOS, Linuksie i Windows, z Pythonem 3.10 lub nowszym.

```python
import diadraw

source = open("shop.draw", encoding="utf-8").read()

for problem in diadraw.check(source, file="shop.draw"):
    print(f"shop.draw:{problem}")  # shop.draw:3:24: error: Unexpected "42"; …

svg = diadraw.render(source, file="shop.draw")  # the first view, as SVG text
png = diadraw.render(source, "checkout", format="png", scale=2)  # bytes
open("shop.drawio", "w").write(diadraw.render(source, format="drawio"))  # every view

mermaid = diadraw.import_diagram(open("flow.mmd").read(), "mermaid")
open("flow.draw", "w").write(mermaid["source"])
```

## Co robi każde wywołanie

Każde wywołanie odpowiada poleceniu z wiersza poleceń:

| Wywołanie        | Polecenie        | Co zwraca                                                                                 |
| ---------------- | ---------------- | ----------------------------------------------------------------------------------------- |
| `check`          | `diadraw check`  | Wszystkie problemy: błędy składni i modelu oraz biblioteki, których nie udało się wczytać |
| `format`         | `diadraw format` | Tekst w postaci kanonicznej                                                               |
| `render`         | `diadraw render` | Diagram w jednym z formatów wymienionych niżej                                            |
| `import_diagram` | `diadraw import` | Tekst DiaDraw z diagramu innego narzędzia i to, czego nie udało się przenieść             |

Podaj ścieżkę pliku jako `file=`, aby biblioteki były szukane według pliku blokady obok niego, tak jak w wierszu poleceń.

### Rysowanie

`render` rysuje wskazany widok albo pierwszy. O tym, co wraca, decyduje `format=`:

| `format=`        | Zwraca  | Zawartość                                                             |
| ---------------- | ------- | --------------------------------------------------------------------- |
| `svg`, domyślnie | `str`   | Jeden widok                                                           |
| `png`            | `bytes` | Jeden widok; `scale=` ustawia gęstość pikseli, powyżej 0 i najwyżej 8 |
| `pdf`            | `bytes` | Jeden widok                                                           |
| `drawio`         | `str`   | Wszystkie widoki, każdy jako stronę draw.io                           |
| `bpmn`           | `str`   | BPMN 2.0                                                              |

### Importowanie

`import_diagram` odczytuje Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN i CMMN. Podaj format albo `file_name=`, a format zostanie rozpoznany po nazwie i danych. Wynikiem jest słownik:

| Klucz    | Zawartość                                                                                  |
| -------- | ------------------------------------------------------------------------------------------ |
| `source` | Diagram jako tekst DiaDraw                                                                 |
| `model`  | Ten sam diagram jako model                                                                 |
| `report` | `dropped`, czyli każda rzecz, której nie udało się przenieść, z jej wierszem, oraz `notes` |

## Błędy i ostrzeżenia

| Co się stało                                  | Co dostaje Python                                                        |
| --------------------------------------------- | ------------------------------------------------------------------------ |
| `check` znalazł problemy                      | Ich listę; żaden wyjątek nie jest zgłaszany                              |
| `render` lub `format` dostały tekst z błędami | `diadraw.DiaDrawError`, czyli `ValueError`, z problemami w `diagnostics` |
| DiaDraw coś pominął                           | `diadraw.DiaDrawWarning`, przez moduł `warnings` Pythona                 |

Każdy problem ma `line`, `column`, `severity` i `message`, a wypisany wygląda tak: `3:24: error: Unexpected "42"; …`.

DiaDraw pomija bibliotekę, której nie udało się wczytać, i wskazówkę układu, której układ nie mógł spełnić. Wiersz poleceń wypisuje te same ostrzeżenia. Aby się na nich zatrzymywać, wywołaj najpierw `warnings.simplefilter("error", diadraw.DiaDrawWarning)`.

## Edycja diagramu

Dwa kolejne wywołania są dla narzędzi, które edytują diagramy. `diadraw.Document` przechowuje model z cofaniem i ponawianiem. `diadraw.update_source` wprowadza jedną zmianę w tekście i zachowuje Twoje komentarze i układ tekstu, tak jak zapisuje swoje zmiany płótno:

```python
edit = {"type": "addElement", "element": {"id": "pay", "kind": "system", "name": "Payments"}}
result = diadraw.update_source(source, edit)
open("shop.draw", "w", encoding="utf-8").write(result["source"])
```

## Instalacja

Pakietu nie ma w PyPI. Zainstaluj go z repozytorium:

| Skąd                | Jak                                                                                                 |
| ------------------- | --------------------------------------------------------------------------------------------------- |
| Kopia repozytorium  | `pip install .` w jej katalogu głównym. Potrzebne są CMake, kompilator C++20 i dostęp do github.com |
| Gotowy pakiet wheel | Pobierz pakiet dla swojej platformy z uruchomienia procesu `Python` w repozytorium i zainstaluj go  |

Wszystkie funkcje i sposób pracy nad powiązaniami opisuje [bindings/python/README.md](../../bindings/python/README.md).
