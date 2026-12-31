# DiaDraw

> DiaDraw is a diagramming tool with a text language. A `.draw` file declares a model once and draws any number of views of it (C4, UML, ER, BPMN, flowcharts, sequence diagrams), and the same file is edited as text or on a canvas.

This file lists the pages of DiaDraw's documentation. Each link opens a page as Markdown, and every page of the site has such a copy at its own address with `index.md` added.

### Where to start

- To draw a diagram, follow the [instructions for AI agents](agents/index.md): find the tools, write the text, check it, render it, look at the picture and fix it. The [DSL cheat sheet](agents/dsl/index.md) is the language on one page, and the [diagram patterns](agents/patterns/index.md) are whole documents to start from. [llms-small.txt](llms-small.txt) holds all three in one file.
- For more on one statement, read its chapter of the [language reference](language/index.md). [Semantics](language/semantics/index.md) says what each statement means, and [DiaDraw in nine ideas](learn/concepts/index.md) explains the model and its views.
- To check a file and draw it, use the `diadraw` command line tool (`check`, `render`, `format`, `strip`, `import`) or its MCP server (`diadraw mcp`). [Drawing with AI agents](integrations/agents/index.md) sets them up.
- To show a person a diagram, send them to the web app at [app/](app/). It runs in the browser with nothing to install, and the instructions say how to make a link that opens a diagram there.
