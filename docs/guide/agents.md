# Drawing with AI agents

DiaDraw diagrams are plain text, so an AI agent can write them as easily as code. The agent
writes a `.draw` file, checks it, renders it, looks at the picture and fixes what reads badly,
the same loop a person follows in the app. Two pieces make that loop smooth, and they work well
together:

- **The MCP server**, `diadraw mcp`: gives any agent that speaks the
  [Model Context Protocol](https://modelcontextprotocol.io) (GitHub Copilot, Claude Code, Claude
  Desktop, Codex, Cursor and others) tools to check, render and import diagrams. Rendering
  returns an image, so the agent sees the diagram it drew.
- **The DiaDraw skill**: teaches the agent the language and the check, render, look and fix
  loop. It is an [Agent Skill](https://agentskills.io), so it works in any agent that reads
  skills, with any model, and falls back to the command-line tool when the MCP server is not
  set up. An agent without it can read the same text on the website:
  its [instructions](../../plugins/diadraw/skills/diadraw/SKILL.md), the
  [DSL cheat sheet](../../plugins/diadraw/skills/diadraw/references/dsl.md) and the
  [diagram patterns](../../plugins/diadraw/skills/diadraw/references/patterns.md).

The DiaDraw plugin bundles both, and installs in GitHub Copilot and Claude Code from this
repository's plugin marketplace (see [plugins/diadraw/README.md](../../plugins/diadraw/README.md)):

| Agent                | Install                                                                                              |
| -------------------- | ---------------------------------------------------------------------------------------------------- |
| GitHub Copilot CLI   | `copilot plugin marketplace add nullptr-soft/diadraw`, then `copilot plugin install diadraw@diadraw` |
| VS Code with Copilot | open `vscode://chat-plugin/install?source=nullptr-soft%2Fdiadraw&plugin=diadraw`                     |
| Claude Code          | `/plugin marketplace add nullptr-soft/diadraw`, then `/plugin install diadraw@diadraw`               |
| Other agents         | copy `plugins/diadraw/skills/diadraw/` to `~/.agents/skills/diadraw/` and add the MCP server         |

The plugin starts the MCP server as `diadraw mcp`, so put the `diadraw` binary on your `PATH`
first (below).

## What the agent can do

| Tool        | What it does                                                                                                                                               |
| ----------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `check`     | Reports errors and warnings as `line:column: severity: message`, and lists the document's views; `lint: true` adds the [notation check](notation-check.md) |
| `render`    | Draws one view and returns it as a PNG image (or SVG); can also write an `.svg`, `.png` or `.pdf` file                                                     |
| `format`    | Returns the document in canonical form, or rewrites the file                                                                                               |
| `import`    | Converts Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN and CMMN into a DiaDraw document                                                               |
| `reference` | Lists element kinds, shapes, themes, layouts and libraries, or one library's kinds and shapes (`library: "c4"`)                                            |
| `examples`  | Lists the [example diagrams](examples.md) and returns any of them, so the agent can start from one close to its task                                       |

Each tool takes the document either as `source` (its text) or as `path` (a file). Prefer files
in your project: the diagram then lives in version control like everything else. Libraries
resolve offline, as they do for the command line: the built-in ones and whatever
`diadraw lib install` put in the cache.

## Setting it up

The server is part of the `diadraw` command-line tool, which every release has for macOS, Linux
and Windows ([downloads](https://github.com/nullptr-soft/diadraw/releases)). You can also build
it from the repository (see [src/README.md](../../src/README.md)):

```sh
cmake --preset release && cmake --build --preset release
# the binary is ../diadraw-build/release/diadraw
```

Put it on your `PATH`. The plugin needs nothing more; without the plugin, tell your agent where
the server is as below, with the binary's full path if it is not on your `PATH`.

### GitHub Copilot CLI

```sh
copilot mcp add diadraw -- diadraw mcp
```

Run `/mcp` in the Copilot CLI to check that it connected.

### VS Code

Add DiaDraw to `.vscode/mcp.json` in your project, or to your user `mcp.json` (**MCP: Open User
Configuration** in the Command Palette) to have it everywhere:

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

That adds it to the current project for you alone. Add `--scope user` to have it in every
project, or `--scope project` to write it to the project's `.mcp.json` and share it with everyone
who works there. Run `/mcp` in Claude Code to check that it connected.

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

Restart Claude Desktop. Claude Desktop starts the server outside any project, so ask it to use
full paths for the files it reads and writes.

### Other agents

Any MCP client can run `diadraw mcp` as a local (stdio) server: it reads one JSON-RPC message
per line on standard input and answers on standard output. For the skill, copy
`plugins/diadraw/skills/diadraw/` into the agent's skills folder: `~/.agents/skills/` is read by
several agents, GitHub Copilot among them, and `~/.copilot/skills/` and `~/.claude/skills/` by
Copilot and Claude Code.

## Making DiaDraw the default

An agent asked for "a diagram" may still reach for Mermaid. To have it use DiaDraw unless you
say otherwise, add a line to your personal instructions, for example:

> When I ask for a diagram, draw it with DiaDraw (the diadraw skill): write a `.draw` file,
> check it, render it and look at the result. Do not use Mermaid, PlantUML or draw.io unless I
> ask for them.

The file depends on the agent: `~/.copilot/copilot-instructions.md` for the Copilot CLI, a
personal instructions file in VS Code (**Chat: Open Customizations**, **Instructions**, then `+`
next to **User**), `~/.claude/CLAUDE.md` for Claude Code, and `AGENTS.md` in a project for most
agents.

## Asking for a diagram

Ask in plain words and say where the file goes, for example:

> Draw the containers of our checkout service as a C4 diagram in `docs/checkout.draw`, render it
> to `docs/checkout.svg`, and check that the picture reads well.

The agent writes the file, runs `check` until it is clean, then `render`s and looks at the image.
If boxes overlap or the flow runs the wrong way, it changes the view, for instance
`layout direction right` or `pin db below api`, and renders again. You can open the same
file in any DiaDraw app afterwards and keep editing it by hand or on the canvas.
