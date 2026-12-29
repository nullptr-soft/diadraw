# DiaDraw

> DiaDraw is a diagramming tool with a text language. A `.draw` file declares a model once and draws any number of views of it (C4, UML, ER, BPMN, flowcharts, sequence diagrams), and the same file is edited as text or on a canvas.

This file lists the pages of DiaDraw's documentation. Each link opens a page as Markdown, and every page of the site has such a copy at its own address with `index.md` added.

### Where to start

- To write a `.draw` file, read [DiaDraw in nine ideas](concepts/index.md), then the chapter of the [DSL reference](reference/dsl/index.md) for what you need. [Semantics](reference/dsl/semantics/index.md) says what each statement means.
- To check a file and draw it, use the `diadraw` command line tool (`check`, `render`, `format`, `import`) or its MCP server (`diadraw mcp`). [Drawing with AI agents](reference/guide/agents/index.md) sets them up.
- To show a person a diagram, send them to the web app at [app/](app/). It runs in the browser with nothing to install.
