# Values in rendered SVG and the pages' script policy

- **The renderer escapes what a document gives it.** Style values (`fill`, `stroke`,
  `fontColor`, `dashPattern`), theme keys and library kinds' colours are text from documents,
  share links and libraries, and hosts put the SVG into a page as markup. `color()` escapes every
  style colour, and `render_scene` and `line_sample_svg` draw with a copy of the theme whose
  colours and font family are escaped, so no value can end its attribute. Values that are valid
  colours have nothing to escape, so the SVG of ordinary documents is unchanged. Draw.io stencil
  sets, whose drawings become library shapes, get the same escaping.
- **A paint never names something to fetch.** `fill="url(https://…)"` is a valid attribute, and a
  page that shows the SVG would ask that address for a picture, which tells it who reads the page.
  Escaping does not help, and pages that draw Markdown code blocks may have no policy of their own.
  So the renderer draws a colour only when its CSS functions are ones that name a colour (`rgb`,
  `light-dark`, …), with no CSS escape in it (`is_plain_paint` in `base/color.hpp`). Any other
  value draws as if it were left out: the theme's colour, and the default theme's for a theme's
  own key. Checking a document warns that such a value is no colour; building a library does not yet.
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
