# The website has eight sections

- **A section answers one question a reader comes with**: Start, Learn, Diagram types, Editor guide,
  Language, Libraries, Integrations and About. Before, 47 of the site's 54 pages were under one
  heading, Reference, with the app's guide filed beside the grammar.
- **An address follows its section**: `guide/moving/`, `language/semantics/`, `libraries/aws/`. The
  word "reference" is gone from the addresses, since it told a reader nothing about where a page is.
- **Every old address leads to the new one.** `site/src/moved.txt` lists them, and the build writes a
  page at each, in every language, that opens the new address with the same `#heading`. GitHub Pages
  cannot send a redirect itself. The list names each page and is not a rule for a whole folder, so
  that a page that moves again, or is split, cannot leave an old address that leads nowhere: the
  build stops until its line is changed. Links to old addresses are in the desktop app and the VS
  Code extension that people have installed, so a line stays for good.
- **`docs/` keeps its folders.** `docs/dsl/` is the section Language on the site, and nine chapters of
  `docs/guide/` are in other sections there. Moving the files would have broken the links to them in
  the repository, its translations and the open pull requests, for no reader's gain.
  `site/scripts/sections.mjs` says where each goes.
- **The pages for AI agents keep the address `agents/`**, though they are listed under Integrations.
  Agents fetch these addresses, which are in the plugin's README and in `llms.txt`, and a plain
  fetch gets the page at an old address and is not sent on.
- **The long sections are closed in the sidebar** until the reader is on one of their pages. Open, they
  put over a hundred links between Diagram types and Integrations.
- **Their chapters are in groups**, closed as well: the headings over the chapter list on each book's
  first page. The list and the sidebar cannot differ, since the site reads one from the other.
