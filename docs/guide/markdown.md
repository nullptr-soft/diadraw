# Diagrams in Markdown

Write a diagram into a Markdown page as a fenced code block in the `diadraw` language, the way
Mermaid diagrams are written. DiaDraw draws it where the page is shown:

````md
```diadraw
model {
  customer = person "Customer"
  shop = system "Shop"
  customer -> shop "places order"
}
```
````

The diagram stays text in your documentation, so it is reviewed and versioned with the page
around it. On this website the next block is drawn when the site is built:

```diadraw render
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db = database "Orders DB" classifier "Postgres"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  layout direction right
}
```

## Two ways to draw the blocks

| Way                                                | How it works                                                                                 | Use it for                                                                         |
| -------------------------------------------------- | -------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------- |
| [When the site is built](#when-the-site-is-built)  | A plugin for your Markdown tool puts the diagram in the page as SVG. Readers load no script. | Documentation sites: Astro and Starlight, Docusaurus, Next.js, VitePress, Eleventy |
| [In the reader's browser](#in-the-readers-browser) | One script, `diadraw.js`, finds the blocks on the page and draws them.                       | A wiki, a blog engine, a CMS: anything you cannot add a plugin to                  |

Both use the same core as the apps, so a diagram looks the same everywhere.

## Writing a block

The block's language is `diadraw`. A plugin also reads the words after it on the fence line:

| Fence                      | What the plugin draws                                                           |
| -------------------------- | ------------------------------------------------------------------------------- |
| ` ```diadraw `             | The document's first view, or every element when it has no `view` block         |
| ` ```diadraw view=people ` | The view named `people`                                                         |
| ` ```diadraw source `      | Nothing: the block stays as code, for showing the text itself                   |
| ` ```diadraw render `      | The diagram, when the plugin draws only marked blocks (see [Options](#options)) |

The script in the browser never sees the fence line, because the page is HTML by then. It draws
every `diadraw` block, and a `data-view` attribute picks the view. To keep a block as code
there, give it another language, such as `text`.

### A block with errors

A block whose text has errors is not drawn; warnings do not stop it. A `view=` name that the
document does not have is an error too.

| Drawn by                    | What happens                                                            |
| --------------------------- | ----------------------------------------------------------------------- |
| remark or Sätteri           | The build stops and names each error with its line in the Markdown file |
| markdown-it                 | Rendering stops with the same message                                   |
| `diadraw.js` in the browser | The block stays as code, with the errors under it                       |

The message of a build starts like `DiaDraw block: line 8:8:`, the line and column in the
Markdown file, and then says what is wrong. [Options](#options) has the setting that lets the
build go on.

## When the site is built

The plugins are in the package `@diadraw/markdown`
([`src/markdown`](../../src/markdown/README.md)). It is not on npm yet, so build it from the
repository and install its folder, and the core's, into your site's project:

```bash
# In a checkout of DiaDraw. The build needs Emscripten, for the core.
npm ci
npx turbo run build --filter=@diadraw/markdown

# In your site's project.
npm install ../diadraw/src/wasm ../diadraw/src/markdown
```

Then pick the plugin for your tool:

| Your site is built with                                                  | Import the plugin from          |
| ------------------------------------------------------------------------ | ------------------------------- |
| Astro 7 or Starlight                                                     | `@diadraw/markdown/satteri`     |
| Docusaurus, Next.js with MDX, Astro with `unified()`, anything on remark | `@diadraw/markdown/remark`      |
| VitePress, Eleventy, anything on markdown-it                             | `@diadraw/markdown/markdown-it` |

### Astro and Starlight

Astro 7 processes Markdown with Sätteri unless told otherwise, so the plugin goes into its
`mdastPlugins`:

```js
// astro.config.mjs
import { defineConfig } from 'astro/config';
import { satteri } from '@astrojs/markdown-satteri';
import satteriDiadraw from '@diadraw/markdown/satteri';

export default defineConfig({
  markdown: { processor: satteri({ mdastPlugins: [satteriDiadraw()] }) },
});
```

### Docusaurus

Add the remark plugin to the options of the docs, and of the blog if it has diagrams:

```js
// docusaurus.config.js
module.exports = {
  presets: [
    ['classic', { docs: { remarkPlugins: [require('@diadraw/markdown/remark').default] } }],
  ],
};
```

Load the plugin with `require`, as here. Loaded with `import` in the config, it stops the build
today with `require is not a function`.

### Next.js

Give `@next/mdx` the plugin by its name. Turbopack, which Next.js builds with, takes a plugin
only that way:

```js
// next.config.mjs
import createMDX from '@next/mdx';

const withMDX = createMDX({ options: { remarkPlugins: ['@diadraw/markdown/remark'] } });
export default withMDX({ pageExtensions: ['js', 'jsx', 'md', 'mdx'] });
```

With options, the entry is a pair: `['@diadraw/markdown/remark', { blocks: 'marked' }]`.

### VitePress and Eleventy

markdown-it renders without waiting, so load the core first and hand it to the plugin:

```js
// .vitepress/config.mjs
import { loadDiaDraw } from '@diadraw/wasm';
import markdownItDiadraw from '@diadraw/markdown/markdown-it';

const diadraw = await loadDiaDraw();
export default { markdown: { config: (md) => md.use(markdownItDiadraw, { diadraw }) } };
```

In Eleventy the same call goes into `eleventyConfig.amendLibrary('md', (md) => …)`, in a
configuration function that is `async`.

### Options

Every plugin takes the same options, but for `onError`:

| Option      | What it does                                                             | Default       |
| ----------- | ------------------------------------------------------------------------ | ------------- |
| `blocks`    | `all` draws every `diadraw` block; `marked` only those marked `render`   | `all`         |
| `languages` | The code block languages to draw                                         | `['diadraw']` |
| `className` | The class of the `<figure>` around each diagram                          | `diadraw`     |
| `diadraw`   | A core that is already loaded. markdown-it needs it; the others load one | none          |

Use `blocks: 'marked'` when most blocks on your pages teach the language rather than show a
diagram. This website does that.

`onError` says what a block with errors does:

| Plugin            | `onError`            | What a block with errors does                            |
| ----------------- | -------------------- | -------------------------------------------------------- |
| remark or Sätteri | `fail`, the default  | Stops the build                                          |
| remark or Sätteri | `warn`               | Reports the errors as a warning; the block stays as code |
| markdown-it       | `throw`, the default | Stops rendering                                          |
| markdown-it       | `source`             | Stays as code, with the errors under it                  |

## In the reader's browser

Add the script to the page, after the Markdown is rendered:

```html
<script type="module" src="https://nullptr-soft.github.io/diadraw/embed/diadraw.js"></script>
```

It finds every `<pre><code class="language-diadraw">`, and `lang-diadraw`, the other spelling
renderers use, and puts the diagram in its place. The core, `diadraw.wasm`, loads from beside
the script, once per page. To serve both yourself, copy them from `src/markdown/dist/embed/`.

| To                              | Do this                                                                                             |
| ------------------------------- | --------------------------------------------------------------------------------------------------- |
| Pick a view                     | Give the `<pre>` or the `<code>` a `data-view` attribute                                            |
| Draw what the page added later  | Call `diadraw.render()` again; blocks already drawn are skipped                                     |
| Draw only when you say so       | Set `window.diadrawConfig = { startOnLoad: false }` before the script, then call `diadraw.render()` |
| Draw from your own bundled code | `import { renderDiagrams } from '@diadraw/markdown/browser'`                                        |

`diadraw.render()` returns a promise of the number of blocks it drew.

## What lands in the page

Either way a drawn block is a `<figure class="diadraw" data-view="…">` that holds the `<svg>`.
The SVG keeps its own size and is never wider than its column. In the browser, and with
markdown-it's `onError: 'source'`, the errors of a block are a `<p class="diadraw-error">` after
it.

## Not yet supported

| Where                      | Today                                                           | Planned                                                                             |
| -------------------------- | --------------------------------------------------------------- | ----------------------------------------------------------------------------------- |
| GitHub and GitLab          | They run no one else's code, so a `diadraw` block shows as text | A GitHub Action that draws each block into an SVG file beside the page and links it |
| MkDocs and Python-Markdown | No plugin                                                       | An extension that draws blocks with the `diadraw` command-line tool                 |
