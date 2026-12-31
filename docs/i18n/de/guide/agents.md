# Zeichnen mit KI-Agenten

DiaDraw-Diagramme sind reiner Text, ein KI-Agent schreibt sie also so leicht wie Code. Der Agent schreibt eine `.draw`-Datei, prüft sie, zeichnet sie, sieht sich das Bild an und bessert aus, was sich schlecht liest. Das ist derselbe Kreislauf wie bei einem Menschen in der App.

Zwei Teile machen das einfach, und sie arbeiten gut zusammen:

| Teil                          | Was er dem Agenten gibt                                                                                                                  | Funktioniert in                                                                                                          |
| ----------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| Der MCP-Server, `diadraw mcp` | Werkzeuge, um Diagramme zu prüfen, zu zeichnen und zu importieren. Das Zeichnen gibt ein Bild zurück, der Agent sieht also seine Arbeit. | Jedem Agenten, der das [Model Context Protocol](https://modelcontextprotocol.io) spricht, etwa Copilot, Claude und Codex |
| Der DiaDraw-Skill             | Die Sprache und den Kreislauf aus Prüfen, Zeichnen, Ansehen und Ausbessern. Ohne den Server verwendet er die Befehlszeile.               | Jedem Agenten, der [Agent Skills](https://agentskills.io) liest, mit jedem Modell                                        |

Ein Agent ohne den Skill kann denselben Text auf der Website lesen: die [Anleitung](../../plugins/diadraw/skills/diadraw/SKILL.md), den [DSL-Spickzettel](../../plugins/diadraw/skills/diadraw/references/dsl.md) und die [Diagramm-Muster](../../plugins/diadraw/skills/diadraw/references/patterns.md).

## Das Plugin installieren

Das DiaDraw-Plugin enthält beide Teile. Es wird aus dem Plugin-Marktplatz dieses Repositorys installiert (siehe [plugins/diadraw/README.md](../../plugins/diadraw/README.md)). Es startet den MCP-Server als `diadraw mcp`, lege deshalb zuerst das [Programm `diadraw`](#das-programm-diadraw-bekommen) in deinen `PATH`.

**GitHub Copilot CLI**, in einem Terminal:

```sh
copilot plugin marketplace add nullptr-soft/diadraw
copilot plugin install diadraw@diadraw
```

**VS Code mit Copilot**: Schalte Agent-Plugins mit der Einstellung `chat.plugins.enabled` ein, öffne dann diese Adresse und bestätige:

```text
vscode://chat-plugin/install?source=nullptr-soft%2Fdiadraw&plugin=diadraw
```

**Claude Code**, in einer Sitzung:

```text
/plugin marketplace add nullptr-soft/diadraw
/plugin install diadraw@diadraw
```

**Andere Agenten** haben kein Plugin: [Füge den Server hinzu](#den-server-ohne-das-plugin-hinzufügen) und [kopiere den Skill](#der-skill).

## Was der Agent kann

| Werkzeug    | Wirkung                                                                                                                                      |
| ----------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| `check`     | Meldet Fehler und Warnungen als `line:column: severity: message` und nennt dann die Ansichten des Dokuments                                  |
| `render`    | Zeichnet eine Ansicht und gibt sie als PNG-Bild oder als SVG-Text zurück                                                                     |
| `format`    | Gibt das Dokument in kanonischer Form zurück                                                                                                 |
| `strip`     | Gibt das Dokument ohne seine [Importeigenschaften](import-properties.md) zurück                                                              |
| `import`    | Wandelt Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN und CMMN in ein DiaDraw-Dokument um                                               |
| `reference` | Nennt Elementarten, Formen, Designs, Layouts und Bibliotheken                                                                                |
| `examples`  | Nennt die [Beispieldiagramme](examples.md) und gibt jedes davon zurück, der Agent kann also mit einem beginnen, das seiner Aufgabe nahekommt |

Jedes Werkzeug, das ein Dokument liest, nimmt es als `source`, seinen Text, oder als `path`, eine Datei. Nimm lieber Dateien in deinem Projekt: Das Diagramm liegt dann wie alles andere in der Versionsverwaltung.

Manche Werkzeuge tun auf Wunsch mehr:

| Werkzeug    | Argument                  | Was es ergänzt                                        |
| ----------- | ------------------------- | ----------------------------------------------------- |
| `check`     | `lint: true`              | Die [Prüfung der Notation](notation-check.md)         |
| `render`    | `view`                    | Zeichnet diese Ansicht statt der ersten               |
| `render`    | `output`                  | Schreibt auch eine `.svg`-, `.png`- oder `.pdf`-Datei |
| `format`    | `write: true`, mit `path` | Schreibt die Datei neu                                |
| `strip`     | `write: true`, mit `path` | Schreibt die Datei neu                                |
| `import`    | `output`                  | Schreibt auch die `.draw`-Datei                       |
| `reference` | `library: "c4"`           | Nennt die Arten, Formen und Designs dieser Bibliothek |
| `examples`  | `name`                    | Gibt dieses Beispiel zurück                           |

Bibliotheken werden wie bei der Befehlszeile ohne Netz gefunden: die eingebauten und alles, was `diadraw lib install` in den Cache gelegt hat.

## Das Programm `diadraw` bekommen

Der Server ist Teil des Befehlszeilenwerkzeugs `diadraw`, und der Skill verwendet dasselbe Werkzeug. Wie du es herunterlädst, sagt [DiaDraw installieren](install.md#die-befehlszeile). Du kannst es auch aus dem Repository bauen (siehe [src/README.md](../../src/README.md)):

```sh
cmake --preset release && cmake --build --preset release
# the binary is ../diadraw-build/release/diadraw
```

Lege es in deinen `PATH`. Mehr braucht das Plugin nicht.

## Den Server ohne das Plugin hinzufügen

Sag deinem Agenten, wo der Server ist, mit dem vollen Pfad des Programms, wenn es nicht im `PATH` liegt.

### GitHub Copilot CLI

```sh
copilot mcp add diadraw -- diadraw mcp
```

Führe `/mcp show` in der Copilot CLI aus, um zu prüfen, ob die Verbindung steht.

### VS Code

Trage DiaDraw in `.vscode/mcp.json` in deinem Projekt ein. Um es überall zu haben, trage es in die `mcp.json` deines Benutzers ein: **MCP: Open User Configuration** in der Befehlspalette.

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

Führe `/mcp` in Claude Code aus, um zu prüfen, ob die Verbindung steht. Eine Option sagt, wer den Server bekommt:

| Option            | Wer den Server bekommt                                                   |
| ----------------- | ------------------------------------------------------------------------ |
| Keine             | Du, im aktuellen Projekt                                                 |
| `--scope user`    | Du, in jedem Projekt                                                     |
| `--scope project` | Alle, die im Projekt arbeiten: Er wird in dessen `.mcp.json` geschrieben |

### Claude Desktop

Öffne **Settings › Developer › Edit Config** und trage DiaDraw in `claude_desktop_config.json` ein:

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

Starte Claude Desktop neu. Es startet den Server außerhalb jedes Projekts, bitte es deshalb um volle Pfade für die Dateien, die es liest und schreibt.

### Andere Agenten

Jeder MCP-Client kann `diadraw mcp` als lokalen Server (stdio) ausführen. Er liest pro Zeile eine JSON-RPC-Nachricht von der Standardeingabe und antwortet auf der Standardausgabe.

### Der Skill

Kopiere ohne das Plugin `plugins/diadraw/skills/diadraw/` in den Skill-Ordner des Agenten:

| Agent              | Skill-Ordner                                   |
| ------------------ | ---------------------------------------------- |
| GitHub Copilot CLI | `~/.copilot/skills/` oder `~/.agents/skills/`  |
| Claude Code        | `~/.claude/skills/`                            |
| Andere Agenten     | `~/.agents/skills/`, den mehrere Agenten lesen |

## DiaDraw zum Standard machen

Ein Agent, den du um „ein Diagramm“ bittest, greift vielleicht trotzdem zu Mermaid. Damit er DiaDraw verwendet, wenn du nichts anderes sagst, füge deinen persönlichen Anweisungen eine Zeile hinzu, zum Beispiel:

> Wenn ich um ein Diagramm bitte, zeichne es mit DiaDraw (Skill diadraw): Schreibe eine `.draw`-Datei, prüfe sie, zeichne sie und sieh dir das Ergebnis an. Verwende Mermaid, PlantUML oder draw.io nur, wenn ich danach frage.

Die Datei hängt vom Agenten ab:

| Agent                           | Wohin die Zeile kommt                                                                                             |
| ------------------------------- | ----------------------------------------------------------------------------------------------------------------- |
| GitHub Copilot CLI              | `~/.copilot/copilot-instructions.md`                                                                              |
| VS Code                         | Eine Datei mit persönlichen Anweisungen: **Chat: Open Customizations**, **Instructions**, dann `+` neben **User** |
| Claude Code                     | `~/.claude/CLAUDE.md`                                                                                             |
| Die meisten Agenten, je Projekt | `AGENTS.md` im Projekt                                                                                            |

## Um ein Diagramm bitten

Bitte in einfachen Worten darum und sag, wohin die Datei soll, zum Beispiel:

> Zeichne die Container unseres Bestelldienstes als C4-Diagramm in `docs/checkout.draw`, speichere das Bild in `docs/checkout.svg` und prüfe, ob es sich gut liest.

Der Agent arbeitet dann in Runden:

1. Er schreibt die Datei und führt `check` aus, bis sie fehlerfrei ist.
2. Er führt `render` aus und sieht sich das Bild an.
3. Wenn Kästen sich überlappen oder der Ablauf in die falsche Richtung geht, ändert er die Ansicht, etwa mit `layout direction right` oder `pin db below api`, und zeichnet noch einmal.

Danach kannst du dieselbe Datei in jeder DiaDraw-App öffnen und von Hand oder auf der Zeichenfläche weiter bearbeiten.
