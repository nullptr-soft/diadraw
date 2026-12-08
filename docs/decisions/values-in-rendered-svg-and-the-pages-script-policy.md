# Values in rendered SVG and the pages' script policy

- **The renderer escapes what a document gives it.** Style values (`fill`, `stroke`,
  `fontColor`, `dashPattern`), theme keys and library kinds' colours are text from documents,
  share links and libraries, and hosts put the SVG into a page as markup. `color()` escapes every
  style colour, and `render_scene` and `line_sample_svg` draw with a copy of the theme whose
  colours and font family are escaped, so no value can end its attribute. Values that are valid
  colours have nothing to escape, so the SVG of ordinary documents is unchanged. Draw.io stencil
  sets, whose drawings become library shapes, get the same escaping.
- **A Content Security Policy as a second line.** The web app (`src/apps/web/src/csp.ts`, put in
  `index.html` by `vite.config.ts`) and the website (`site/scripts/csp.mjs`) carry a policy in a
  `<meta>` tag, since GitHub Pages cannot send headers. Scripts run only from the site's own files
  (and, on the website, the inline scripts the build wrote, by hash); `'wasm-unsafe-eval'` lets
  the core and the site search compile. Inline event handlers never run, so markup that slipped
  into a page could not run script. Styles may be inline, since the app and Starlight use them.
  The web app may reach Google Drive and OneDrive. The desktop app keeps the policy in its Tauri
  configuration (the web build leaves the tag out when `TAURI_ENV_PLATFORM` is set), as Tauri
  adds to it for its own IPC. Astro's own `security.csp` was not used: it does not hash the inline
  scripts Starlight adds.
