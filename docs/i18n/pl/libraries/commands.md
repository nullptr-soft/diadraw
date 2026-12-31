# Polecenia diadraw lib

`diadraw lib` tworzy bibliotekę i instaluje biblioteki dla dokumentów projektu.

| Polecenie                               | Do czego służy                                                                  |
| --------------------------------------- | ------------------------------------------------------------------------------- |
| `diadraw lib init [dir] [--name NAME]`  | Zaczyna bibliotekę: manifest, przykładowy kształt i fragment oraz README        |
| `diadraw lib build [dir] [-o file]`     | Sprawdza bibliotekę i buduje z niej jedną paczkę, `dist/library.json`           |
| `diadraw lib pack [dir] [-o dir]`       | Buduje ją, zapisuje `dist/<name>-<version>.ddlib` i wypisuje jej sumę kontrolną |
| `diadraw lib add <library> [--range R]` | Instaluje bibliotekę w pamięci podręcznej i przypina ją w `diadraw-lock.json`   |
| `diadraw lib install`                   | Sprawia, że pamięć podręczna ma wszystko, co przypina plik blokady              |
| `diadraw lib list`                      | Wypisuje biblioteki wbudowane i zainstalowane                                   |

`dir` to folder biblioteki. Bez niego polecenie działa w bieżącym folderze.

Żadne polecenie nie korzysta z sieci. Aby użyć biblioteki z internetu, pobierz jej `.ddlib` i dodaj ten plik.

## Od nowej biblioteki do dokumentu

```bash
diadraw lib init shapes --name team-shapes
diadraw lib build shapes
diadraw lib pack shapes
diadraw lib add shapes/dist/team-shapes-0.1.0.ddlib
```

`lib add` wypisuje `import`, który trzeba wkleić do dokumentu:

```
added team-shapes@0.1.0 as team-shapes@^0.1.0 (/work/diadraw-lock.json)
import it with: import "team-shapes@^0.1.0" as team_shapes
```

[Manifest](manifest.md) mówi, co zawiera folder biblioteki, a [Paczki i oczyszczanie](bundles.md), co zapisuje `lib build`.

## Gdzie zapisują lib build i lib pack

| Polecenie             | Jaki plik zapisuje                                  |
| --------------------- | --------------------------------------------------- |
| `lib build`           | `dist/library.json` w folderze biblioteki           |
| `lib build -o <file>` | `<file>`                                            |
| `lib pack`            | `dist/<name>-<version>.ddlib` w folderze biblioteki |
| `lib pack -o <dir>`   | `<name>-<version>.ddlib` w folderze `<dir>`         |

Bez `-o` plik zastępuje to, co jest na jego miejscu. Jeśli stoi tam dowiązanie, plik zastępuje samo dowiązanie, a plik, do którego ono prowadziło, zostaje bez zmian. Polecenie nie zapisuje do `dist`, które jest dowiązaniem prowadzącym poza folder biblioteki albo donikąd:

```text
lib build: /work/shapes/dist is a link that does not lead to a folder inside the library; name the output with -o
```

`lib init` także nie zapisuje przez takie dowiązanie. Zostawia plik, który już tam jest, także gdy jest dowiązaniem, i zatrzymuje się, gdy folder `shapes` lub `fragments` jest dowiązaniem poza folder biblioteki.

Polecenie, które nie może zapisać swojego pliku, mówi, którego, i kończy się błędem:

```text
lib pack: cannot write /work/afile/team-shapes-0.1.0.ddlib
```

## Co przyjmuje lib add

| Co podajesz                      | Co instaluje                                                           |
| -------------------------------- | ---------------------------------------------------------------------- |
| Folder biblioteki                | Bibliotekę, najpierw ją budując                                        |
| Plik `.ddlib` lub `.json` paczki | Tę paczkę                                                              |
| `name` lub `name@range`          | Bibliotekę wbudowaną lub z pamięci podręcznej: `diadraw lib add c4@^1` |

Plik blokady przypina zakres, który podasz. Bez zakresu przypina `^` z wersją biblioteki, a `--range` przypina inny: `diadraw lib add shapes --range "~0.1"`.

## Plik blokady

`lib add` aktualizuje najbliższy `diadraw-lock.json`, w bieżącym folderze lub powyżej. Gdy żadnego nie ma, zapisuje nowy w bieżącym folderze. Dodaj plik blokady do repozytorium razem z projektem: [Wyszukiwanie biblioteki](resolution.md) mówi, jak czyta go `import` dokumentu.

```json
{
  "lockfileVersion": 1,
  "libraries": {
    "c4@^1": { "version": "1.0.0", "resolved": "builtin", "integrity": "sha256-…" },
    "team-shapes@^0.1.0": {
      "version": "0.1.0",
      "resolved": "libs/team-shapes-0.1.0.ddlib",
      "integrity": "sha256-…"
    }
  }
}
```

| Klucz       | Zawartość                              |
| ----------- | -------------------------------------- |
| Nazwa       | `name@range`, które importuje dokument |
| `version`   | Wersja, którą dostaje ten import       |
| `resolved`  | Skąd `lib install` bierze bibliotekę   |
| `integrity` | `sha256-…` kanonicznego JSON paczki    |

`resolved` ma jedną z tych postaci:

| `resolved`               | Skąd pochodzi biblioteka                                                            |
| ------------------------ | ----------------------------------------------------------------------------------- |
| Ścieżka                  | Folder, plik `.ddlib` lub paczka, względem pliku blokady                            |
| `builtin`                | Biblioteki wbudowane                                                                |
| `cache:<name>@<version>` | Tylko lokalna pamięć podręczna, więc `lib install` nie odtworzy jej w innym miejscu |
| URL                      | Znikąd: `lib install` jej nie pobiera i zgłasza, że z tą biblioteką się nie udało   |

## Co sprawdza lib install

`lib install` czyta najbliższy plik blokady. Biblioteka, którą pamięć podręczna już ma z sumą kontrolną z pliku blokady, zostaje bez zmian. Każda inna jest czytana z `resolved` i sprawdzana dwa razy, zanim trafi do pamięci podręcznej:

- Jej wersja to `version`, które przypina plik blokady.
- Jej suma kontrolna to `integrity` z pliku blokady.

Polecenie wypisuje `installed`, `cached` lub `failed` przy każdej bibliotece i kończy się błędem, gdy z którąś się nie udało.

## Zestawy szablonów draw.io

`lib build --drawio` przekształca zestawy szablonów draw.io, po jednej bibliotece na zestaw:

```bash
diadraw lib build --drawio stencils.min.js --set aws4,flowchart -o libs
```

`--set` wymienia zestawy do przekształcenia, a bez niego przekształcane są wszystkie. `-o` podaje folder, do którego trafiają biblioteki, i jest obowiązkowe. [Szablony draw.io](drawio-stencils.md) mówi, czym są te zestawy i dlaczego DiaDraw ich nie dostarcza.
