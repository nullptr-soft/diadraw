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

| Path                          | What it is                                                                                                                                                                                                                                   |
| ----------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `src/content/docs/`           | The pages, in Markdown and MDX. The sidebar is in `astro.config.mjs`.                                                                                                                                                                        |
| `scripts/sync-docs.mjs`       | Runs before every build: copies `docs/dsl/`, `docs/diadraw.grammar`, `docs/libraries.md` and `docs/guide/` into `src/content/docs/reference/`, rewriting links. Edit those, not the copies.                                                  |
| `src/tutorial/`               | The tutorial's documents, one per step. The page shows each with an Open in DiaDraw link that carries it in the app's share format (`src/share.ts`).                                                                                         |
| `scripts/render-tutorial.mjs` | Checks the tutorial's documents with the core (any diagnostic fails) and renders their views to `public/tutorial/`, where the tutorial shows them. Needs `src/wasm` built; the Pages build runs it.                                          |
| `scripts/markdown-copies.mjs` | Runs after every build, for AI agents: writes a Markdown copy of each page (`<page>/index.md`), `llms.txt` and `llms-full.txt` from the built HTML. `src/localizedMetadata.ts` links each page to its copy.                                  |
| `src/llms.md`                 | What `llms.txt` opens with: the site's name, a summary and where to start. The list of pages under it is generated from the sidebar and the pages' descriptions.                                                                             |
| `src/components/`             | `TryIt` (a tutorial step), `AppLink` (a button to the app, under the site's base), `SiteTitle` (the title with the version from `VERSION`) and `SocialIcons` (the header's Give feedback button and GitHub link, replacing Starlight's own). |

DiaDraw code blocks (`diadraw` or `draw`) are highlighted with the VS Code extension's grammar,
`src/apps/vscode/syntaxes/diadraw.tmLanguage.json`.

## What AI agents read

The build follows [llms.txt](https://llmstxt.org/) (version 2.1). Every page has a Markdown copy at
its address with `index.md` added, in every language, and names it in its `<head>`. `llms.txt`
lists the English pages by the sidebar's groups, each with its description, and `llms-full.txt`
holds them all in one file. They exist only in a build, not under `npm run dev`.

- A new page needs a `description` in its frontmatter: it is the page's line in `llms.txt`. The
  pages copied from `docs/` take theirs from the chapter list of `docs/guide/README.md` or
  `docs/dsl/README.md`.
- A new component needs a look at its Markdown: build the site and read the page's `index.md`.
  `simplify` in `scripts/markdown-copies.mjs` says how each component is written.
- Why it works this way is in
  [The website has a Markdown copy of every page](../docs/decisions/the-website-has-a-markdown-copy-of-every-page.md).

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
