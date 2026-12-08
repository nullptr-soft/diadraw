# Website and GitHub Pages

- **Starlight on Astro** for the website (`site/`): documentation navigation, search (Pagefind),
  dark mode and code highlighting come with it, and pages are Markdown, like `docs/`.
- **`docs/` stays the one source.** The reference pages are copied from `docs/dsl.md`,
  `docs/diadraw.grammar`, `docs/libraries.md` and `docs/guide/` before every build, with links
  rewritten to the site's pages or to the repository on GitHub; only the getting started,
  tutorial, feedback and contact pages are written for the site.
- **The tutorial is checked by the engine.** Its documents are `.draw` files that the Pages build
  parses (any diagnostic fails it) and renders with the WebAssembly core, and each step opens in
  the app through a share link built at build time, so the tutorial cannot drift from the DSL.
- **One Pages deployment** holds the site at the root and the web app under `app/`, both built
  for the address Pages reports (custom domains included), by `tools/pages/build.mjs` in the
  `pages.yml` workflow; the build fails on any broken local link.
- **The site keeps its own dependencies.** Astro needs Node 22 and the workspaces support Node
  20, so `site/` has its own lockfile and is not an npm workspace.
