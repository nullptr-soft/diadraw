# @diadraw/site

The DiaDraw website, built with [Astro](https://astro.build) and
[Starlight](https://starlight.astro.build): a home page, getting started, a tutorial, the
reference, feedback and contact. GitHub Pages serves it with the web app under `app/`; see
[Website and GitHub Pages](../README.md#website-and-github-pages) for building and deploying both.

It has its own dependencies and lockfile, outside the npm workspaces, because Astro needs a newer
Node (22) than the rest of the repository supports (20).

```bash
npm ci --prefix site
npm run dev --prefix site     # http://localhost:4321
npm run build --prefix site   # site/dist
```

| Path                          | What it is                                                                                                                                                                                                                                                                                                                |
| ----------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `src/content/docs/`           | The pages, in Markdown and MDX. The sidebar is in `astro.config.mjs`.                                                                                                                                                                                                                                                     |
| `scripts/sync-docs.mjs`       | Runs before every build: copies `docs/dsl/`, `docs/diadraw.grammar`, `docs/libraries.md` and `docs/guide/` into `src/content/docs/reference/`, and the plugin's skill (`plugins/diadraw/skills/diadraw/`) into `src/content/docs/agents`, rewriting links (`scripts/doc-links.mjs`). Edit those, not the copies.          |
| `src/tutorial/`               | The tutorial's documents, one per step. The page shows each with an Open in DiaDraw link that carries it in the app's share format (`src/share.ts`).                                                                                                                                                                      |
| `scripts/render-tutorial.mjs` | Checks the tutorial's documents with the core (any diagnostic fails) and renders their views to `public/tutorial/`, where the tutorial shows them. Needs `src/wasm` built; the Pages build runs it.                                                                                                                       |
| `scripts/check-examples.mjs`  | Checks the examples in the skill's files with the core: every `diadraw` block must parse with no diagnostic and draw. Needs `src/wasm` built; the Pages build runs it.                                                                                                                                                    |
| `scripts/example-blocks.mjs`  | Draws a ` ```diadraw example ` block's diagram under its text, with a link that opens the text in the app (see [Examples](#examples)), and checks after a build that every such figure is whole.                                                                                                                          |
| `src/styles/diagrams.css`     | How a diagram the build drew stands in a page: on white in both themes.                                                                                                                                                                                                                                                   |
| `scripts/markdown-copies.mjs` | Runs after every build, for AI agents: writes a Markdown copy of each page (`<page>/index.md`), `llms.txt`, `llms-full.txt` and `llms-small.txt` from the built HTML. `src/localizedMetadata.ts` links each page to its copy.                                                                                             |
| `scripts/screenshots.mjs`     | Takes the pictures of the app that the guide shows, by driving the built web app in Chromium, into `docs/guide/images/` (see [Pictures of the app](#pictures-of-the-app)). Its scenes are in `scripts/screenshot-scenes.mjs`.                                                                                             |
| `scripts/readability.mjs`     | Measures the built English pages against the limits under [Readability](#readability): `npm run readability --prefix site`. It reports and never fails.                                                                                                                                                                   |
| `scripts/*.test.mjs`          | The scripts' tests, on Node's test runner: `npm test --prefix site`. The Pages build runs them.                                                                                                                                                                                                                           |
| `src/llms.md`                 | What `llms.txt` opens with: the site's name, a summary and where to start. The list of pages under it is generated from the sidebar and the pages' descriptions.                                                                                                                                                          |
| `src/components/`             | `TryIt` (a tutorial step), `AppLink` (a button to the app, under the site's base), `SiteTitle` (the title with the version from `VERSION`), `SocialIcons` (the header's Give feedback button and GitHub link, replacing Starlight's own) and `PageTitle` (the page's title with Copy page and View as Markdown under it). |

DiaDraw code blocks (`diadraw` or `draw`) are highlighted with the VS Code extension's grammar,
`src/apps/vscode/syntaxes/diadraw.tmLanguage.json`.

## Examples

A block of DiaDraw text is written in one of three ways:

| The block opens with                                       | The page shows                                                                     | Use it for                                   |
| ---------------------------------------------------------- | ---------------------------------------------------------------------------------- | -------------------------------------------- |
| ` ```diadraw ` (in `docs/`, also a block with no language) | The text                                                                           | A fragment, or text that is wrong on purpose |
| ` ```diadraw example `                                     | The text, under it the diagram it draws, and a link that opens the text in the app | A whole document whose picture teaches       |
| ` ```diadraw render `                                      | The diagram alone                                                                  | A picture whose text does not matter         |

`view=name` after `example` or `render` picks the view to draw; without it the first view is
drawn. An example must be a whole document that the core reads with no diagnostic, error or
warning: the build stops with the page and the line otherwise.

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
holds them all in one file but the credits, and `llms-small.txt` only the three pages under
`agents/`, small enough for an agent to read in one fetch; the `small` and `notInFull` options in
`astro.config.mjs` say which pages. They exist only in a build, not under `npm run dev`.

- Under its title each page has **Copy page**, which puts its Markdown copy on the clipboard for
  pasting into an AI assistant, and **View as Markdown**, which opens the copy
  (`src/components/PageTitle.astro`). Their labels are in `src/content/i18n/`.
- A new page needs a `description` in its frontmatter: it is the page's line in `llms.txt`. The
  pages copied from `docs/` take theirs from the chapter list of `docs/guide/README.md` or
  `docs/dsl/README.md`.
- The three pages under `agents/` are where an agent starts, and `src/llms.md` names them first.
  They are the plugin's skill: its instructions, its DSL cheat sheet and its diagram patterns,
  in English in every language. In those files a `diadraw` block is a whole document that
  `scripts/check-examples.mjs` checks, and a syntax template goes in a `text` block.
- A new component needs a look at its Markdown: build the site and read the page's `index.md`.
  `simplify` in `scripts/markdown-copies.mjs` says how each component is written.
- Why it works this way is in
  [The website has a Markdown copy of every page](../docs/decisions/the-website-has-a-markdown-copy-of-every-page.md)
  and [The plugin's skill is the website's page for agents](../docs/decisions/the-plugins-skill-is-the-websites-page-for-agents.md).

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
npm run readability --prefix site -- reference/dsl/freeform/    # one page: what is over a limit, by section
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
- For the DSL reference, libraries and user guide, edit the English Markdown in `../docs/`
  and the matching source in `../docs/i18n/<locale>/`. Use the same filenames and relative
  repository paths as in English, but link to the **translated heading** for in-page fragments.
  `npm run sync-docs` regenerates the reference pages; do not edit those copies.
- Keep DSL syntax and runnable examples intact. The grammar listing, tutorial documents and
  rendered diagrams are shared by all five languages.

To check a change, run `npm run build --prefix site` from the repository root. Also try
`SITE_BASE=/diadraw/ npm run build --prefix site` to catch links that assume a root deployment.
