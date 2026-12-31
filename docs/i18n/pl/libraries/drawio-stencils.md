# Szablony draw.io

draw.io trzyma większość swoich ikon w około 200 **zestawach szablonów**: AWS, Azure, Cisco, kształty schematów blokowych i inne. DiaDraw ich nie dostarcza, bo [ich licencja](#na-co-pozwala-licencja) ogranicza, gdzie wolno ich używać. Możesz użyć własnej kopii jak każdej biblioteki.

Zestaw to biblioteka o nazwie `drawio-<set>`, na przykład `drawio-aws4` lub `drawio-cisco19`:

```
import "drawio-aws4@^32" as aws4

style fn { shape aws4:lambda_function }

model {
  fn = component "Handler"
}
```

Do większości ikon AWS i do obecnych produktów Google Cloud nie potrzebujesz żadnego zestawu. Mają je wbudowane biblioteki [aws](aws.md) i [gcp](gcp.md) i to je zapisuje import z draw.io.

## Na co pozwala licencja

draw.io jest na licencji Apache 2.0, a jego szablony mają jeszcze jedno ograniczenie. Bez pisemnej zgody ani ich, ani bibliotek, na które je przekształcisz, nie wolno używać w tych produktach, wbudowywać w nie ani rozpowszechniać do użytku z nimi:

- produkty Atlassian,
- produkty ze sklepu lub ekosystemu wtyczek Atlassian.

Ograniczenie nie dotyczy diagramów, które tworzysz i eksportujesz. Ikony AWS, Azure, Cisco i innych dostawców podlegają też warunkom używania ich znaków towarowych. Pełny tekst jest w `assets/NOTICE` w repozytorium DiaDraw.

## Dwa sposoby użycia zestawów

|                                                | Wszystkie zestawy, w jednym folderze | Kilka zestawów, które przekształcasz sam |
| ---------------------------------------------- | ------------------------------------ | ---------------------------------------- |
| Potrzebujesz                                   | Kopii repozytorium DiaDraw           | Pliku szablonów draw.io                  |
| Wersja draw.io                                 | 32.6.9                               | Taka jak Twojej kopii                    |
| [Import z draw.io](#import-z-drawio) ich używa | Tak                                  | Nie                                      |

Oba działają w CLI, w VS Code oraz w pakietach dla Pythona i Node.js. Aplikacja internetowa i aplikacja na komputer mają tylko biblioteki wbudowane, więc nie mogą używać zestawów.

### Wszystkie zestawy, w jednym folderze

Folder `assets/drawio/` w repozytorium DiaDraw ma 204 zestawy z 9088 kształtami. Służy do budowania i testowania DiaDraw. Ustaw `DIADRAW_DRAWIO` na swoją kopię:

```bash
export DIADRAW_DRAWIO=~/diadraw/assets/drawio
diadraw lib list
```

`lib list` wypisuje wtedy każdy zestaw. Chodzi o folder, który zawiera `index.json.gz` i `sets/`.

Aby odtąd używać zestawu bez tej zmiennej, dodaj go raz na każdym komputerze, gdy zmienna jest ustawiona:

```bash
diadraw lib add "drawio-aws4@^32"
```

Program, który używa `@diadraw/wasm`, przekazuje folder do `setFileSystem(fs, { drawio: '…' })`. To wystarcza do rysowania dokumentów. Jego `importDiagram` wymaga `loadDrawioIndex` i `stencils: true`.

### Kilka zestawów, które przekształcasz sam

Plik szablonów draw.io to `src/main/webapp/js/stencils.min.js` w jego repozytorium, `github.com/jgraph/drawio`. Przekształć zestawy, których chcesz używać, i dodaj każdy z nich:

```bash
diadraw lib build --drawio stencils.min.js --set cisco19,azure -o libs
diadraw lib add libs/drawio-cisco19-1.0.0.json
```

- [`lib add`](commands.md) wypisuje wiersz `import` dla Twojego dokumentu.
- Sam plik daje wersję 1.0.0, do której `^32` nie pasuje. W kopii repozytorium draw.io `stencils.min.js` daje wersję draw.io.
- Bez `--set` przekształcany jest każdy zestaw.
- Zamiast `stencils.min.js` działa też plik `.xml` pojedynczego zestawu.

Tekst szablonu, jego obrazy i inne szablony w jego wnętrzu nie są rysowane. Kształty, które draw.io rysuje w kodzie, nie są szablonami, więc nie ma ich w żadnym zestawie.

## Import z draw.io

Import w CLI oraz w pakietach dla Pythona i Node.js używa folderu z zestawami do ikon draw.io:

| Ikona                                     | Z folderem                 | Bez folderu                                 |
| ----------------------------------------- | -------------------------- | ------------------------------------------- |
| Taka, którą ma biblioteka `aws` lub `gcp` | Rodzaj z tej biblioteki    | To samo                                     |
| Inna, którą ma jakiś zestaw               | Szablon w kolorach komórki | Zwykły prostokąt z ikoną w kolorach komórki |
| Taka, której nie ma żaden zestaw          | Zwykły prostokąt z ikoną   | To samo                                     |

Symbole schematów blokowych i podstawowe kształty, na przykład prostokąty, w obu przypadkach stają się kształtami samego DiaDraw.

Dokument importuje wtedy używane zestawy w zakresie `^32`. Kto go rysuje, też potrzebuje ich z folderu: zestaw, który przekształcisz samodzielnie, nie przyjmuje kolorów komórki.

Import w VS Code, w aplikacji internetowej i w aplikacji na komputer zawsze działa tak jak bez folderu.

[Kod DiaDraw](../guide/code.md#szablony-drawio) mówi, jak utworzyć folder `assets/drawio/` od nowa.
