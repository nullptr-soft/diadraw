# Drawing with AI agents

DiaDraw diagrams are plain text, so an AI agent can write them as easily as code. The agent
writes a `.draw` file, checks it, renders it, looks at the picture and fixes what reads badly:
the loop a person follows in the app.

Two pieces make that loop smooth, and they work well together:

| Piece                         | What it gives the agent                                                                              | Works in                                                                                                               |
| ----------------------------- | ---------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------- |
| The MCP server, `diadraw mcp` | Tools to check, render and import diagrams. Rendering returns an image, so the agent sees its work.  | Any agent that speaks the [Model Context Protocol](https://modelcontextprotocol.io), such as Copilot, Claude and Codex |
| The DiaDraw skill             | The language, and the check, render, look and fix loop. Without the server it runs the command line. | Any agent that reads [Agent Skills](https://agentskills.io), with any model                                            |

An agent without the skill can read the same text on the website: its
[instructions](../../plugins/diadraw/skills/diadraw/SKILL.md), the
[DSL cheat sheet](../../plugins/diadraw/skills/diadraw/references/dsl.md) and the
[diagram patterns](../../plugins/diadraw/skills/diadraw/references/patterns.md).

## Installing the plugin

The DiaDraw plugin bundles both pieces. It installs from this repository's plugin marketplace
(see [plugins/diadraw/README.md](../../plugins/diadraw/README.md)). It starts the MCP server as
`diadraw mcp`, so put the [`diadraw` binary](#getting-the-diadraw-binary) on your `PATH` first.

**GitHub Copilot CLI**, in a terminal:

```sh
copilot plugin marketplace add nullptr-soft/diadraw
copilot plugin install diadraw@diadraw
```

**VS Code with Copilot**: turn agent plugins on with the setting `chat.plugins.enabled`, then
open this address and confirm:

```text
vscode://chat-plugin/install?source=nullptr-soft%2Fdiadraw&plugin=diadraw
```

**Claude Code**, in a session:

```text
/plugin marketplace add nullptr-soft/diadraw
/plugin install diadraw@diadraw
```

**Other agents** have no plugin: [add the server](#adding-the-server-without-the-plugin) and
[copy the skill](#the-skill).

## What the agent can do

| Tool        | What it does                                                                                                         |
| ----------- | -------------------------------------------------------------------------------------------------------------------- |
| `check`     | Reports errors and warnings as `line:column: severity: message`, then lists the document's views                     |
| `render`    | Draws one view and returns it as a PNG image, or as SVG text                                                         |
| `format`    | Returns the document in canonical form                                                                               |
| `strip`     | Returns the document without its [import properties](import-properties.md)                                           |
| `import`    | Converts Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN and CMMN into a DiaDraw document                         |
| `reference` | Lists element kinds, shapes, themes, layouts and libraries                                                           |
| `examples`  | Lists the [example diagrams](examples.md) and returns any of them, so the agent can start from one close to its task |

Each tool that reads a document takes it as `source`, its text, or as `path`, a file. Prefer
files in your project: the diagram then lives in version control like everything else.

Some tools do more when asked:

| Tool        | Argument                   | What it adds                                  |
| ----------- | -------------------------- | --------------------------------------------- |
| `check`     | `lint: true`               | The [notation check](notation-check.md)       |
| `render`    | `view`                     | Draws that view in place of the first         |
| `render`    | `output`                   | Also writes an `.svg`, `.png` or `.pdf` file  |
| `format`    | `write: true`, with `path` | Rewrites the file                             |
| `strip`     | `write: true`, with `path` | Rewrites the file                             |
| `import`    | `output`                   | Also writes the `.draw` file                  |
| `reference` | `library: "c4"`            | Lists that library's kinds, shapes and themes |
| `examples`  | `name`                     | Returns that example                          |

Libraries resolve offline, as they do for the command line: the built-in ones and whatever
`diadraw lib install` put in the cache.

## Getting the `diadraw` binary

The server is part of the `diadraw` command-line tool, and the skill runs the same tool.
[Installing DiaDraw](install.md#the-command-line) says how to download it. You can also build it
from the repository (see [src/README.md](../../src/README.md)):

```sh
cmake --preset release && cmake --build --preset release
# the binary is ../diadraw-build/release/diadraw
```

Put it on your `PATH`. The plugin needs nothing more.

## Adding the server without the plugin

Tell your agent where the server is, with the binary's full path if it is not on your `PATH`.

### GitHub Copilot CLI

```sh
copilot mcp add diadraw -- diadraw mcp
```

Run `/mcp show` in the Copilot CLI to check that it connected.

### VS Code

Add DiaDraw to `.vscode/mcp.json` in your project. To have it everywhere, add it to your user
`mcp.json`: **MCP: Open User Configuration** in the Command Palette.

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

Run `/mcp` in Claude Code to check that it connected. A flag says who gets the server:

| Flag              | Who gets the server                                                 |
| ----------------- | ------------------------------------------------------------------- |
| None              | You, in the current project                                         |
| `--scope user`    | You, in every project                                               |
| `--scope project` | Everyone who works in the project: it is written to its `.mcp.json` |

### Claude Desktop

Open **Settings › Developer › Edit Config** and add DiaDraw to `claude_desktop_config.json`:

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

Restart Claude Desktop. It starts the server outside any project, so ask it to use full paths
for the files it reads and writes.

### Other agents

Any MCP client can run `diadraw mcp` as a local (stdio) server. It reads one JSON-RPC message
per line on standard input and answers on standard output.

### The skill

Without the plugin, copy `plugins/diadraw/skills/diadraw/` into the agent's skills folder:

| Agent              | Skills folder                               |
| ------------------ | ------------------------------------------- |
| GitHub Copilot CLI | `~/.copilot/skills/` or `~/.agents/skills/` |
| Claude Code        | `~/.claude/skills/`                         |
| Other agents       | `~/.agents/skills/`, which several read     |

## Making DiaDraw the default

An agent asked for "a diagram" may still reach for Mermaid. To have it use DiaDraw unless you
say otherwise, add a line to your personal instructions, for example:

> When I ask for a diagram, draw it with DiaDraw (the diadraw skill): write a `.draw` file,
> check it, render it and look at the result. Do not use Mermaid, PlantUML or draw.io unless I
> ask for them.

The file depends on the agent:

| Agent                    | Where the line goes                                                                                      |
| ------------------------ | -------------------------------------------------------------------------------------------------------- |
| GitHub Copilot CLI       | `~/.copilot/copilot-instructions.md`                                                                     |
| VS Code                  | A personal instructions file: **Chat: Open Customizations**, **Instructions**, then `+` next to **User** |
| Claude Code              | `~/.claude/CLAUDE.md`                                                                                    |
| Most agents, per project | `AGENTS.md` in the project                                                                               |

## Asking for a diagram

Ask in plain words and say where the file goes, for example:

> Draw the containers of our checkout service as a C4 diagram in `docs/checkout.draw`, render it
> to `docs/checkout.svg`, and check that the picture reads well.

The agent then works in rounds:

1. It writes the file and runs `check` until it is clean.
2. It runs `render` and looks at the image.
3. If boxes overlap or the flow runs the wrong way, it changes the view, for instance with
   `layout direction right` or `pin db below api`, and renders again.

You can open the same file in any DiaDraw app afterwards and keep editing it by hand or on the
canvas.
