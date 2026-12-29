# The website has a Markdown copy of every page

- **Every page has a Markdown copy at its address with `index.md` added**, an `llms.txt` lists
  the English pages with one line on each, and `llms-full.txt` holds them in one file. An AI
  agent that opens the site gets the text without the page around it: a copy is at least 3 times
  smaller than its HTML, and 9 times at the median. The names, and the
  `<link rel="alternate" type="text/markdown">` and `<link rel="describedby">` elements in each
  page's head, follow [llms.txt version 2.1](https://llmstxt.org/).
- **`llms.txt` sits beside the site, not at the host's root.** GitHub Pages serves the site under
  `/diadraw/`, and since version 2 a file covers the pages under its own path, so
  `/diadraw/llms.txt` is where an agent looks. Its links are relative, after a `Base URL:` line,
  so they also resolve when the file is read from somewhere else.
- **The copies are made from the built HTML** (`site/scripts/markdown-copies.mjs`), not from the
  Markdown sources. The same code then covers the pages copied from `docs/`, the pages written
  in MDX with components, and all five languages, and a copy cannot say something the page does
  not. A source-based copy would need its own rendering of every component, and would miss what
  the build adds. The cost is four build-time dependencies of the site (unified's HTML parser
  and Markdown writer).
- **`llms.txt` follows the sidebar.** Its sections are the sidebar's groups, in the sidebar's
  order, and each page's line is its description, so moving a page in the sidebar moves it in
  `llms.txt` with nothing else to edit. Only the introduction (`site/src/llms.md`) is written by
  hand; the build stops when a link in it names a page that is gone.
- **A diagram drawn from a ` ```diadraw render ` block is only named in the copy** ("Diagram:
  checkout"), because the drawn block no longer holds its text. A block marked `example` shows
  its text with its diagram, and its copy keeps the text
  ([An example on the website shows its text and its diagram](an-example-on-the-website-shows-its-text-and-its-diagram.md)).
- **`llms-full.txt` leaves out the credits, and `llms-small.txt` holds what an agent draws with.**
  The full file was about 570 KB, too much for most agents' context in one fetch, and the credits
  page, a list of components, added 27 KB that no agent needs. `llms-small.txt` holds only the
  instructions for agents, the DSL cheat sheet and the diagram patterns, so an agent that has only
  the website can learn the language in one fetch. Both lists are options in
  `site/astro.config.mjs`, and the build stops when one names a page that is gone.
