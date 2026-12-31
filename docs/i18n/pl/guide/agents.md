# Rysowanie z agentami AI

Diagramy DiaDraw to zwykły tekst, więc agent AI pisze je równie łatwo jak kod. Agent zapisuje plik `.draw`, sprawdza go, rysuje, ogląda obraz i poprawia to, co źle się czyta, czyli robi to samo, co człowiek w aplikacji.

Ułatwiają to dwie części, które dobrze ze sobą współpracują:

| Część                     | Co daje agentowi                                                                                                    | Gdzie działa                                                                                                          |
| ------------------------- | ------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------- |
| Serwer MCP, `diadraw mcp` | Narzędzia do sprawdzania, rysowania i importowania diagramów. Rysowanie zwraca obraz, więc agent widzi swoją pracę. | Każdy agent, który zna [Model Context Protocol](https://modelcontextprotocol.io), na przykład Copilot, Claude i Codex |
| Umiejętność DiaDraw       | Język oraz pętla: sprawdź, narysuj, obejrzyj i popraw. Bez serwera używa wiersza poleceń.                           | Każdy agent, który czyta [Agent Skills](https://agentskills.io), z dowolnym modelem                                   |

Agent bez tej umiejętności może przeczytać ten sam tekst w witrynie: [instrukcje](../../plugins/diadraw/skills/diadraw/SKILL.md), [ściągawkę z DSL](../../plugins/diadraw/skills/diadraw/references/dsl.md) i [wzorce diagramów](../../plugins/diadraw/skills/diadraw/references/patterns.md).

## Instalacja wtyczki

Wtyczka DiaDraw łączy obie części. Instaluje się ją z katalogu wtyczek tego repozytorium (zobacz [plugins/diadraw/README.md](../../plugins/diadraw/README.md)). Uruchamia serwer MCP jako `diadraw mcp`, więc najpierw umieść [program `diadraw`](#skąd-wziąć-program-diadraw) w swojej ścieżce `PATH`.

**GitHub Copilot CLI**, w terminalu:

```sh
copilot plugin marketplace add nullptr-soft/diadraw
copilot plugin install diadraw@diadraw
```

**VS Code z Copilotem**: włącz wtyczki agentów ustawieniem `chat.plugins.enabled`, a potem otwórz ten adres i potwierdź:

```text
vscode://chat-plugin/install?source=nullptr-soft%2Fdiadraw&plugin=diadraw
```

**Claude Code**, w sesji:

```text
/plugin marketplace add nullptr-soft/diadraw
/plugin install diadraw@diadraw
```

**Inni agenci** nie mają wtyczki: [dodaj serwer](#dodawanie-serwera-bez-wtyczki) i [skopiuj umiejętność](#umiejętność).

## Co może agent

| Narzędzie   | Do czego służy                                                                                                               |
| ----------- | ---------------------------------------------------------------------------------------------------------------------------- |
| `check`     | Zgłasza błędy i ostrzeżenia w postaci `line:column: severity: message`, a potem wymienia widoki dokumentu                    |
| `render`    | Rysuje jeden widok i zwraca go jako obraz PNG albo jako tekst SVG                                                            |
| `format`    | Zwraca dokument w postaci kanonicznej                                                                                        |
| `strip`     | Zwraca dokument bez [właściwości z importu](import-properties.md)                                                            |
| `import`    | Zamienia Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN i CMMN na dokument DiaDraw                                       |
| `reference` | Wymienia rodzaje elementów, kształty, motywy, układy i biblioteki                                                            |
| `examples`  | Wymienia [przykładowe diagramy](examples.md) i zwraca dowolny z nich, więc agent może zacząć od podobnego do swojego zadania |

Każde narzędzie, które czyta dokument, przyjmuje go jako `source`, czyli tekst, albo jako `path`, czyli plik. Lepiej używać plików w projekcie: diagram jest wtedy w systemie kontroli wersji, jak wszystko inne.

Niektóre narzędzia robią więcej na życzenie:

| Narzędzie   | Argument                      | Co dodaje                                          |
| ----------- | ----------------------------- | -------------------------------------------------- |
| `check`     | `lint: true`                  | [Sprawdzanie notacji](notation-check.md)           |
| `render`    | `view`                        | Rysuje ten widok zamiast pierwszego                |
| `render`    | `output`                      | Zapisuje też plik `.svg`, `.png` lub `.pdf`        |
| `format`    | `write: true`, razem z `path` | Zapisuje plik na nowo                              |
| `strip`     | `write: true`, razem z `path` | Zapisuje plik na nowo                              |
| `import`    | `output`                      | Zapisuje też plik `.draw`                          |
| `reference` | `library: "c4"`               | Wymienia rodzaje, kształty i motywy tej biblioteki |
| `examples`  | `name`                        | Zwraca ten przykład                                |

Biblioteki są znajdowane bez sieci, tak jak w wierszu poleceń: wbudowane oraz te, które `diadraw lib install` umieściło w pamięci podręcznej.

## Skąd wziąć program `diadraw`

Serwer jest częścią narzędzia wiersza poleceń `diadraw`, a umiejętność uruchamia to samo narzędzie. Jak je pobrać, mówi [Instalacja DiaDraw](install.md#wiersz-poleceń). Możesz je też zbudować z repozytorium (zobacz [src/README.md](../../src/README.md)):

```sh
cmake --preset release && cmake --build --preset release
# the binary is ../diadraw-build/release/diadraw
```

Umieść go w swojej ścieżce `PATH`. Wtyczka nie potrzebuje niczego więcej.

## Dodawanie serwera bez wtyczki

Powiedz agentowi, gdzie jest serwer. Jeśli programu nie ma w `PATH`, podaj jego pełną ścieżkę.

### GitHub Copilot CLI

```sh
copilot mcp add diadraw -- diadraw mcp
```

Uruchom `/mcp show` w Copilot CLI, aby sprawdzić, czy się połączył.

### VS Code

Dodaj DiaDraw do `.vscode/mcp.json` w swoim projekcie. Aby mieć go wszędzie, dodaj go do `mcp.json` użytkownika: **MCP: Open User Configuration** w palecie poleceń.

```json
{
  "servers": {
    "diadraw": {
      "type": "stdio",
      "command": "diadraw",
      "args": ["mcp"]
    }
  }
}
```

### Claude Code

```sh
claude mcp add diadraw -- /path/to/diadraw mcp
```

Uruchom `/mcp` w Claude Code, aby sprawdzić, czy się połączył. Flaga mówi, kto dostaje serwer:

| Flaga             | Kto dostaje serwer                                                           |
| ----------------- | ---------------------------------------------------------------------------- |
| Brak              | Ty, w bieżącym projekcie                                                     |
| `--scope user`    | Ty, w każdym projekcie                                                       |
| `--scope project` | Wszyscy, którzy pracują w projekcie: serwer jest zapisany w jego `.mcp.json` |

### Claude Desktop

Otwórz **Settings › Developer › Edit Config** i dodaj DiaDraw do `claude_desktop_config.json`:

```json
{
  "mcpServers": {
    "diadraw": {
      "command": "/path/to/diadraw",
      "args": ["mcp"]
    }
  }
}
```

Uruchom ponownie Claude Desktop. Serwer startuje tam poza projektem, więc poproś, aby Claude podawał pełne ścieżki plików, które czyta i zapisuje.

### Inni agenci

Każdy klient MCP może uruchomić `diadraw mcp` jako serwer lokalny (stdio). Czyta on po jednym komunikacie JSON-RPC w wierszu ze standardowego wejścia i odpowiada na standardowe wyjście.

### Umiejętność

Bez wtyczki skopiuj `plugins/diadraw/skills/diadraw/` do folderu umiejętności agenta:

| Agent              | Folder umiejętności                            |
| ------------------ | ---------------------------------------------- |
| GitHub Copilot CLI | `~/.copilot/skills/` lub `~/.agents/skills/`   |
| Claude Code        | `~/.claude/skills/`                            |
| Inni agenci        | `~/.agents/skills/`, który czyta kilku agentów |

## DiaDraw jako domyślne narzędzie

Agent poproszony o „diagram” może nadal sięgnąć po Mermaid. Aby używał DiaDraw, chyba że powiesz inaczej, dodaj wiersz do swoich osobistych instrukcji, na przykład:

> Gdy proszę o diagram, narysuj go w DiaDraw (umiejętność diadraw): zapisz plik `.draw`, sprawdź go, narysuj i obejrzyj wynik. Nie używaj Mermaid, PlantUML ani draw.io, chyba że o nie poproszę.

Plik zależy od agenta:

| Agent                                        | Gdzie trafia ten wiersz                                                                                    |
| -------------------------------------------- | ---------------------------------------------------------------------------------------------------------- |
| GitHub Copilot CLI                           | `~/.copilot/copilot-instructions.md`                                                                       |
| VS Code                                      | Plik z osobistymi instrukcjami: **Chat: Open Customizations**, **Instructions**, a potem `+` obok **User** |
| Claude Code                                  | `~/.claude/CLAUDE.md`                                                                                      |
| Większość agentów, w każdym projekcie osobno | `AGENTS.md` w projekcie                                                                                    |

## Jak poprosić o diagram

Poproś zwykłymi słowami i powiedz, gdzie ma trafić plik, na przykład:

> Narysuj kontenery naszej usługi zamówień jako diagram C4 w `docs/checkout.draw`, zapisz obraz w `docs/checkout.svg` i sprawdź, czy dobrze się go czyta.

Agent pracuje wtedy w rundach:

1. Zapisuje plik i uruchamia `check`, aż nie ma błędów.
2. Uruchamia `render` i ogląda obraz.
3. Jeśli prostokąty na siebie zachodzą albo przepływ idzie w złą stronę, zmienia widok, na przykład przez `layout direction right` lub `pin db below api`, i rysuje jeszcze raz.

Potem możesz otworzyć ten sam plik w dowolnej aplikacji DiaDraw i edytować go dalej w tekście lub na płótnie.
