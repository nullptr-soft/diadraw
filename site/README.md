# @diadraw/site

The DiaDraw website, built with [Astro](https://astro.build) and
[Starlight](https://starlight.astro.build): a home page and [eight sections](#sections-and-addresses).
GitHub Pages serves it with the web app under `app/`; see
[Website and GitHub Pages](../README.md#website-and-github-pages) for building and deploying both.

It has its own dependencies and lockfile, outside the npm workspaces, because Astro needs a newer
Node (22) than the rest of the repository supports (20).

```bash
npm ci --prefix site
npm run dev --prefix site     # http://localhost:4321
npm run build --prefix site   # site/dist
```

| Path                          | What it is                                                                                                                                                                                                                                                                                                                                                                                                |
| ----------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `src/content/docs/`           | The pages, in Markdown and MDX. The sidebar with its sections is in `astro.config.mjs`.                                                                                                                                                                                                                                                                                                                   |
| `scripts/sync-docs.mjs`       | Runs before every build: copies `docs/dsl/` with `docs/diadraw.grammar`, `docs/libraries.md` with `docs/libraries/`, `docs/guide/` and the plugin's skill (`plugins/diadraw/skills/diadraw/`) into `src/content/docs/`, each to its section's address, rewriting links (`scripts/doc-links.mjs`). Edit those, not the copies. A copy is an `.md` file, and a page written for the site is an `.mdx` file. |
| `scripts/moved.mjs`           | Runs after every build: at each address that a page had before it moved (`src/moved.txt`), in every language, writes a page that sends the reader to the new address.                                                                                                                                                                                                                                     |
| `src/tutorial/`               | The tutorial's documents, one per step. The page shows each with an Open in DiaDraw link that carries it in the app's share format (`src/share.ts`).                                                                                                                                                                                                                                                      |
| `scripts/render-tutorial.mjs` | Checks the tutorial's documents with the core (any diagnostic fails) and renders their views to `public/tutorial/`, where the tutorial shows them. Needs `src/wasm` built; the Pages build runs it.                                                                                                                                                                                                       |
| `scripts/check-examples.mjs`  | Checks the examples in the skill's files with the core: every `diadraw` block must parse with no diagnostic and draw. Needs `src/wasm` built; the Pages build runs it.                                                                                                                                                                                                                                    |
| `scripts/drawn-files.mjs`     | Puts a `.draw` file's diagram in a page that links to it in a paragraph of its own (see [Examples](#examples)); `sync-docs.mjs` runs it.                                                                                                                                                                                                                                                                  |
| `scripts/render-kinds.mjs`    | Draws every kind of the built-in libraries with the core to `public/kinds/` (`scripts/kind-samples.mjs` has the document for each). An error or a warning in reading one fails it. Needs `src/wasm` built; the Pages build runs it.                                                                                                                                                                       |
| `scripts/kind-catalogues.mjs` | Puts those pictures in a library's page, at the link to its manifest that is a paragraph of its own; `sync-docs.mjs` runs it. Without the pictures the link stays.                                                                                                                                                                                                                                        |
| `scripts/example-blocks.mjs`  | Draws a ` ```diadraw example ` block's diagram under its text, with a link that opens the text in the app (see [Examples](#examples)), and checks after a build that every such figure is whole.                                                                                                                                                                                                          |
| `src/styles/diagrams.css`     | How a diagram the build drew stands in a page: on white in both themes.                                                                                                                                                                                                                                                                                                                                   |
| `scripts/markdown-copies.mjs` | Runs after every build, for AI agents: writes a Markdown copy of each page (`<page>/index.md`), `llms.txt`, `llms-full.txt` and `llms-small.txt` from the built HTML. `src/localizedMetadata.ts` links each page to its copy.                                                                                                                                                                             |
| `scripts/screenshots.mjs`     | Takes the pictures of the app that the guide shows, by driving the built web app in Chromium, into `docs/guide/images/` (see [Pictures of the app](#pictures-of-the-app)). Its scenes are in `scripts/screenshot-scenes.mjs`.                                                                                                                                                                             |
| `scripts/readability.mjs`     | Measures the built English pages against the limits under [Readability](#readability): `npm run readability --prefix site`. It reports and never fails.                                                                                                                                                                                                                                                   |
| `scripts/*.test.mjs`          | The scripts' tests, on Node's test runner: `npm test --prefix site`. The Pages build runs them.                                                                                                                                                                                                                                                                                                           |
| `src/llms.md`                 | What `llms.txt` opens with: the site's name, a summary and where to start. The list of pages under it is generated from the sidebar and the pages' descriptions.                                                                                                                                                                                                                                          |
| `src/components/`             | `TryIt` (a tutorial step), `AppLink` (a button to the app, under the site's base), `SiteTitle` (the title with the version from `VERSION`), `SocialIcons` (the header's Give feedback button and GitHub link, replacing Starlight's own) and `PageTitle` (the page's title with Copy page and View as Markdown under it).                                                                                 |

DiaDraw code blocks (`diadraw` or `draw`) are highlighted with the VS Code extension's grammar,
`src/apps/vscode/syntaxes/diadraw.tmLanguage.json`.

## Sections and addresses

The sidebar has eight sections. Each answers one question a reader comes with:

| Section       | Question                               | Addresses                  |
| ------------- | -------------------------------------- | -------------------------- |
| Start         | What is it, and how do I get it?       | `start/`                   |
| Learn         | Can you teach me?                      | `learn/`                   |
| Diagram types | How do I draw a flowchart?             | `diagrams/`                |
| Editor guide  | How do I do this in the app?           | `guide/`                   |
| Language      | What exactly does this statement do?   | `language/`                |
| Libraries     | Which kinds can I use?                 | `libraries/`               |
| Integrations  | How do I use it from my tools?         | `integrations/`, `agents/` |
| About         | Who makes it, and how do I reach them? | `about/`                   |

- A new chapter of the guide, the language or the libraries goes to its book's section, to the
  group of the `###` heading that its item stands under in the book's chapter list. A new heading
  needs its translations in `src/chapter-groups.json`.
- A chapter of the guide that answers another section's question gets a line in `placed`
  (`scripts/sections.mjs`) and its place in the sidebar (`astro.config.mjs`).
- An address stays. When a page has to move, add its old address to `src/moved.txt`: links to it
  are on other sites, and in the desktop app and the VS Code extension people have installed. The
  build stops when a line there leads to no page.
- Help in the apps opens five pages by their addresses, and a tutorial's end opens a page of
  the guide: change `src/apps/web/src/help-pages.ts` in the pull request that moves one of them.
  The site's build stops when one of the five is no page, and the app's tests when a tutorial's is.
- Why it works this way is in
  [The website has eight sections](../docs/decisions/the-website-has-eight-sections.md).

## Examples

A block of DiaDraw text is written in one of four ways:

| The block opens with                                       | The page shows                                                                     | Use it for                                   |
| ---------------------------------------------------------- | ---------------------------------------------------------------------------------- | -------------------------------------------- |
| ` ```diadraw ` (in `docs/`, also a block with no language) | The text                                                                           | A fragment, or text that is wrong on purpose |
| ` ```diadraw example `                                     | The text, under it the diagram it draws, and a link that opens the text in the app | A whole document whose picture teaches       |
| ` ```diadraw example picture title="…" `                   | The diagram first, with the link, and the text folded under it                     | A page where the diagrams are the point      |
| ` ```diadraw render `                                      | The diagram alone                                                                  | A picture whose text does not matter         |

`view=name` after `example` or `render` picks the view to draw; without it the first view is
drawn. An example must be a whole document that the core reads with no diagnostic, error or
warning: the build stops with the page and the line otherwise.

- To show a `.draw` file of the repository in a page under `docs/`, write a link to it as a
  paragraph of its own: `[Order process](../../corpus/bpmn-01-order-process.draw)`. The site's copy
  of the page has an `example picture` block with the file there (`scripts/drawn-files.mjs`).
- The diagram is drawn when the site is built, so an example needs `src/markdown` built
  (`npx turbo run build --filter=@diadraw/markdown`). Without it the block shows as code.
- In a page under `docs/`, mark the English block; a translation shows the diagram once it is
  brought up to date. In an authored MDX page, mark the block in all five languages.
- A page's Markdown copy keeps the example's text and leaves the diagram and the link out.
- Why it works this way is in
  [An example on the website shows its text and its diagram](../docs/decisions/an-example-on-the-website-shows-its-text-and-its-diagram.md).

## Pictures of the app

A page of the guide shows the app with a picture that a script took, so that it can be taken
again when the app's look changes:

```md
![Add shape in the web app with the Flowchart library chosen](images/add-shape.png)
```

The pictures are in `docs/guide/images/`, committed, so a page shows them on GitHub too.
`scripts/sync-docs.mjs` copies them to `src/assets/docs/`, where Astro sizes and compresses
them, and an authored MDX page reaches them there (`../../assets/docs/guide/images/…`). A
picture that is missing, or kept in another folder, stops the build and names the file that
shows it. A translation that still shows a picture that is gone goes without it, with a warning,
until it is translated again.

```bash
npm run build -w @diadraw/web                    # the app, after the core (or the Pages build)
npm run screenshots --prefix site                # every picture
npm run screenshots --prefix site -- add-shape   # the pictures named
npm run screenshots --prefix site -- --check     # take none; say which differ from the committed ones
```

- A scene in `scripts/screenshot-scenes.mjs` is a picture: the document the app opens on, what
  a person does to reach the state, and the element to show. It finds a control by its
  automation id (`tools/automation/ids.json`), as the end-to-end tests do, and what has no id by
  an id inside it or an attribute the app's own tests use, not by its text.
- A scene can number the parts of the picture (`labels`), for a page that explains them in a
  table. The script draws the numbers over the app, so they follow the controls when those move.
- Show the part the text talks about. A whole window is 1000 pixels wide and the page's column
  about 600, so its text is too small to read; keep it for an overview.
- A picture is the same from run to run on one machine, so `--check` and `git status` say what
  changed. Fonts differ between systems: take the pictures where they were taken before, in a
  cloud session.
- It needs Playwright from the repository's own install (`npm ci` at the root, and
  `npx playwright install chromium` where no browser is installed).
- The alt text says what the picture shows; it is the picture in a page's Markdown copy.
- Why it works this way is in
  [The guide's pictures of the app are taken by a script](../docs/decisions/the-guides-pictures-of-the-app-are-taken-by-a-script.md).

## What AI agents read

The build follows [llms.txt](https://llmstxt.org/) (version 2.1). Every page has a Markdown copy at
its address with `index.md` added, in every language, and names it in its `<head>`. `llms.txt`
lists the English pages by the sidebar's groups, each with its description. `llms-full.txt`
holds them all in one file but the credits and the page about DiaDraw's code, and
`llms-small.txt` only the three pages under `agents/`, small enough for an agent to read in one
fetch; the `small` and `notInFull` options in
`astro.config.mjs` say which pages. They exist only in a build, not under `npm run dev`.

- Under its title each page has **Copy page**, which puts its Markdown copy on the clipboard for
  pasting into an AI assistant, and **View as Markdown**, which opens the copy
  (`src/components/PageTitle.astro`). Their labels are in `src/content/i18n/`.
- A new page needs a `description` in its frontmatter: it is the page's line in `llms.txt`. The
  pages copied from `docs/` take theirs from their book's chapter list (`docs/guide/README.md`,
  `docs/dsl/README.md`, `docs/libraries.md`): an item that starts a line as
  `- [Title](name.md): what it covers` (`libraries/name.md` in `docs/libraries.md`) sets the
  chapter's place in the sidebar and its description (`scripts/books.mjs`,
  `scripts/sections.mjs`).
- The three pages under `agents/` are where an agent starts, and `src/llms.md` names them first.
  They are the plugin's skill: its instructions, its DSL cheat sheet and its diagram patterns,
  in English in every language. In those files a `diadraw` block is a whole document that
  `scripts/check-examples.mjs` checks, and a syntax template goes in a `text` block.
- A new component needs a look at its Markdown: build the site and read the page's `index.md`.
  `simplify` in `scripts/markdown-copies.mjs` says how each component is written.
- Why it works this way is in
  [The website has a Markdown copy of every page](../docs/decisions/the-website-has-a-markdown-copy-of-every-page.md)
  and [The plugin's skill is the website's page for agents](../docs/decisions/the-plugins-skill-is-the-websites-page-for-agents.md).

## Written with AI

Under the footer every page says that the site's text was written with AI, and links the feedback
form for a mistake (`src/components/Footer.astro`; the two strings are in `src/content/i18n/`).
The note is the same on every page, so it stays out of the Markdown copies, of `llms-full.txt`
and of the search.

The two indexes under `docs/`, `docs/guide/README.md` and `docs/dsl/README.md`, end with the same
note for someone who reads them in the repository. On the site the footer already says it, so
`scripts/sync-docs.mjs` leaves out of its copy the lines between these two:

```md
<!-- repository-only -->

_This guide was written with AI. …_

<!-- /repository-only -->
```

- Each marker is a line of its own. A marker without its other half stops the build.
- A translation under `docs/i18n/` keeps both marker lines as they are and translates what is
  between them. Without the markers the page would carry the note twice.
- A page cannot show the markers as an example: a marker line in a code block is a marker like any
  other, and a marker inside a line or indented stops the build.

## Readability

A page is meant to be skimmed. These are the limits it should keep to:

| What                                       | Limit                    | When it is over                                  |
| ------------------------------------------ | ------------------------ | ------------------------------------------------ |
| A paragraph                                | 60 words and 3 sentences | Split it or cut it.                              |
| A list item                                | 30 words                 | Make it a table row, or a section of its own.    |
| A list                                     | 7 items                  | Group the items under headings, or make a table. |
| A list of terms, each with its explanation | 2 items                  | From 3 items it is a table.                      |
| Text with no heading                       | 300 words                | Add a heading that says what the part is about.  |
| A page                                     | 1,500 words              | Split it into pages.                             |

Most reference pages are over them today, and are being rewritten to come under. The report
measures the built English pages, so it reads what a visitor reads, whether a page comes from
`docs/` or from MDX:

```bash
npm run build --prefix site
npm run readability --prefix site                               # every page, the one with most to rework first
npm run readability --prefix site -- language/freeform/          # one page: what is over a limit, by section
npm run readability --prefix site -- --json                     # all of it as JSON
```

Code blocks, diagrams and tables are not text over a limit; a table's words count toward its
page's only. The report never fails a build. A pull request that rewrites a page gives the page's
numbers before and after.

## Maintaining translations

English lives at the site root. Polish (`pl`), Ukrainian (`uk`), French (`fr`) and German
(`de`) use matching paths under their language code. Keep page slugs the same across languages
so that the language picker can open the equivalent page.

- For an authored page, edit the English MDX in `src/content/docs/` and its counterparts in
  `src/content/docs/<locale>/`. Translate frontmatter, link labels and body text. Links to other
  pages stay in the current language; links to the editor and tutorial images use the shared
  `app/` and `tutorial/` destinations under the deployment base.
  Until a page has its translations, link from it to the top of a page of `docs/`, not to a section:
  every language shows its English text, and a translated page has other anchors.
- For the DSL reference, libraries and user guide, edit the English Markdown in `../docs/`
  and the matching source in `../docs/i18n/<locale>/`. Use the same filenames and relative
  repository paths as in English, but link to the **translated heading** for in-page fragments.
  `npm run sync-docs` regenerates the reference pages; do not edit those copies.
  A link by the English anchor still arrives: the copy gets the anchor of the heading at the same
  place in the page that is shown (`scripts/anchors.mjs`), or the top of the page when the
  translation has fallen behind or the heading is gone.
- Keep the `<!-- repository-only -->` and `<!-- /repository-only -->` lines of a page under
  `docs/` as they are, and translate what is between them (see [Written with AI](#written-with-ai)).
- Keep DSL syntax and runnable examples intact. The grammar listing, tutorial documents and
  rendered diagrams are shared by all five languages.
- The app is in English, so its labels stay in English: **Add shape**, **File ▸ Examples…**. A label
  of the operating system is in its user's language, with the English one after it in parentheses.
  Ukrainian keeps the English label and explains it in the parentheses: **Open Anyway** (усе одно
  відкрити).
- Use one word for one thing:

| English             | Polish         | Ukrainian       | French            | German        |
| ------------------- | -------------- | --------------- | ----------------- | ------------- |
| element             | element        | елемент         | élément           | Element       |
| box                 | prostokąt      | блок            | bloc              | Kasten        |
| block (in the text) | blok           | блок тексту     | bloc de texte     | Block         |
| container           | kontener       | контейнер       | conteneur         | Container     |
| relationship        | relacja        | зв’язок         | relation          | Beziehung     |
| line                | linia          | лінія           | ligne             | Linie         |
| line end            | koniec linii   | кінець лінії    | extrémité         | Linienende    |
| line end's mark     | zakończenie    | закінчення      | extrémité         | Linienende    |
| line of text        | wiersz         | рядок           | ligne de texte    | Zeile         |
| kind                | rodzaj         | вид             | type              | Art           |
| label               | etykieta       | підпис          | libellé           | Beschriftung  |
| name                | nazwa          | ім’я            | nom               | Name          |
| id                  | identyfikator  | ідентифікатор   | identifiant       | ID            |
| classifier          | klasyfikator   | класифікатор    | classificateur    | Klassifikator |
| tag                 | znacznik       | тег             | étiquette         | Tag           |
| group               | grupa          | група           | groupe            | Gruppe        |
| fact                | fakt           | факт            | fait              | Fakt          |
| compartment         | przegródka     | секція          | compartiment      | Abschnitt     |
| annotation          | adnotacja      | примітка        | annotation        | Anmerkung     |
| annotation box      | ramka          | рамка           | cadre             | Rahmen        |
| panel section       | sekcja         | розділ          | section           | Rubrik        |
| view                | widok          | подання         | vue               | Ansicht       |
| scenario            | scenariusz     | сценарій        | scénario          | Szenario      |
| scope               | zakres         | область         | portée            | Umfang        |
| layout              | układ          | компонування    | disposition       | Layout        |
| hint                | wskazówka      | вказівка        | indication        | Hinweis       |
| library             | biblioteka     | бібліотека      | bibliothèque      | Bibliothek    |
| theme               | motyw          | тема            | thème             | Design        |
| canvas              | płótno         | полотно         | canevas           | Zeichenfläche |
| command line        | wiersz poleceń | командний рядок | ligne de commande | Befehlszeile  |

To check a change, run `npm run build --prefix site` from the repository root. Also try
`SITE_BASE=/diadraw/ npm run build --prefix site` to catch links that assume a root deployment.
