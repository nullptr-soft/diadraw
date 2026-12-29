# DiaDraw plugin for AI coding agents

A plugin with one skill, `diadraw`, and DiaDraw's MCP server, that lets an AI agent draw diagrams
with DiaDraw. It works in GitHub Copilot (the Copilot CLI and agent mode in VS Code), Claude Code
and any other agent that reads [Agent Skills](https://agentskills.io) or speaks MCP, with
whichever model the agent runs. When you ask for an architecture, C4, flowchart, sequence, UML,
BPMN or other diagram, or ask it to change a `.draw` file, the agent:

1. writes the diagram in DiaDraw's text DSL, starting from a pattern for that kind of diagram;
2. checks it and fixes every error;
3. renders it to PNG, looks at the picture and fixes what reads badly (direction, layout
   algorithm, hints, labels), usually in two or three rounds;
4. renders the format you want (SVG, PNG, PDF, draw.io or BPMN) and keeps the `.draw` source
   next to it.

It also converts Mermaid, PlantUML, Structurizr, draw.io and BPMN files into DiaDraw.

Both parts need the `diadraw` command-line tool on your `PATH` (see below).

## Install

The repository is a plugin marketplace that Copilot and Claude Code both read.

**GitHub Copilot CLI:**

```
copilot plugin marketplace add mykulyak/diadraw
copilot plugin install diadraw@diadraw
```

**VS Code (Copilot agent mode):** open
`vscode://chat-plugin/install?source=mykulyak%2Fdiadraw&plugin=diadraw` and confirm; VS Code
adds the marketplace and installs the plugin. Or add the marketplace to your user
`settings.json` and install DiaDraw from **Plugins** in the Agent Customizations editor:

```json
"chat.plugins.marketplaces": ["mykulyak/diadraw"]
```

Agent plugins must be on (`chat.plugins.enabled`).

**Claude Code:**

```
/plugin marketplace add mykulyak/diadraw
/plugin install diadraw@diadraw
```

**Any other agent** (Codex, Cursor, Gemini CLI and others): copy `skills/diadraw/` into the
agent's skills folder (`~/.agents/skills/diadraw/` is read by several of them, Copilot included)
and add `diadraw mcp` as a local (stdio) MCP server in the agent's settings. See
[docs/guide/agents.md](../../docs/guide/agents.md).

The public copy of the repository, `nullptr-soft/diadraw`, works in place of `mykulyak/diadraw`
in every command above.

The skill loads on its own whenever a task calls for a diagram; you can also ask for it by name
("use the diadraw skill to draw …"). To try it from a clone of this repository without
installing: `claude --plugin-dir plugins/diadraw`, or `copilot skill add plugins/diadraw/skills/diadraw`.

## The `diadraw` CLI

The skill runs the native `diadraw` command-line tool. It looks for it, in order, in the
`DIADRAW` environment variable, on `PATH`, and in `../diadraw-build/release/` or
`../diadraw-build/dev/` next to a DiaDraw checkout. Build it from a clone of this repository
(see [src/README.md](../../src/README.md)):

```bash
cmake --preset release && cmake --build --preset release --target diadraw
```

Or download it: every release has the CLI for macOS, Linux and Windows
([releases](https://github.com/nullptr-soft/diadraw/releases)). Put the binary on your `PATH`;
the plugin starts its MCP server as `diadraw mcp`, which needs it there. The skill alone also
finds the binary through the `DIADRAW` environment variable.

When the MCP server is running, the skill uses its `check` and `render` tools, whose `render`
returns the picture as an image; otherwise it runs the CLI in the shell (POSIX shells and
PowerShell).

## What is in it

| File                                    | Contents                                                    |
| --------------------------------------- | ----------------------------------------------------------- |
| `.mcp.json`                             | Starts the MCP server, `diadraw mcp`                        |
| `skills/diadraw/SKILL.md`               | The workflow: find the CLI, write, check, render, look, fix |
| `skills/diadraw/references/dsl.md`      | A one-page summary of the DSL                               |
| `skills/diadraw/references/patterns.md` | Working starting points for each kind of diagram            |

The full reference is [docs/dsl/](../../docs/dsl/README.md) and the
[user guide](../../docs/guide/README.md); the skill points the agent there when it needs more.
Every example in the skill checks clean and renders, and the website's build makes sure of it
(`site/scripts/check-examples.mjs`): a `diadraw` block there is a whole document, and a syntax
template goes in a `text` block. If you change the DSL, keep them in step. The website publishes
the three files of the skill as its pages for agents, at
<https://nullptr-soft.github.io/diadraw/agents/>.
