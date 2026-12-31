// A Sätteri plugin for the site's own pages. A DiaDraw code block marked `example` keeps its text
// and gets, under it, the diagram the text draws and a link that opens the text in the web app:
//
//   ```diadraw example
//   model {
//     customer = person "Customer"
//   }
//   ```
//
// With `picture` after `example` the diagram comes first and the text is folded away under it: for
// a page where the diagrams are the point, such as the examples. It needs `title="…"`, the
// diagram's name: it says what the picture is to a reader who cannot see it, tells the links and the
// folded texts of a page apart, and stands over the text, where the site's code frames show it.
//
// `view=name` picks the view to draw, as in a ```diadraw render block (which shows only the
// diagram, drawn by the plugin in src/markdown). The text must be a whole document that the core
// reads with no diagnostic, error or warning: a reader copies it and opens it in the app, so one
// the core does not accept fails the build, with the page and the line.

import { readdirSync, readFileSync } from 'node:fs';
import { join, relative } from 'node:path';
import { fileURLToPath } from 'node:url';
import { select, selectAll } from 'hast-util-select';
import rehypeParse from 'rehype-parse';
import { unified } from 'unified';
import { escaped } from './escaped.mjs';

const LANGUAGES = ['diadraw', 'draw'];

/**
 * A document as the web app's share link carries it after `#`: deflated and base64url-encoded
 * behind `v1:` (src/apps/web/src/share.ts; src/share.ts does the same for the components).
 */
export async function shareToken(source) {
  const packed = new Blob([new TextEncoder().encode(source)])
    .stream()
    .pipeThrough(new CompressionStream('deflate-raw'));
  const bytes = new Uint8Array(await new Response(packed).arrayBuffer());
  return `v1:${Buffer.from(bytes).toString('base64url')}`;
}

/**
 * The words after the language in a block's info string: `example`, `picture`, `view=name` and
 * `title="A name"`.
 */
export function exampleMeta(meta) {
  let title;
  const rest = (meta ?? '').replace(/(?<=^|\s)title="([^"]*)"/, (_whole, name) => {
    title = name;
    return '';
  });
  const words = rest.trim().split(/\s+/);
  const view = words.find((word) => word.startsWith('view='))?.slice('view='.length);
  return {
    example: words.includes('example'),
    picture: words.includes('picture'),
    view: view?.replace(/^(["'])(.*)\1$/, '$2'),
    title,
  };
}

/**
 * The lines of a page's file above the text the processor was given: a Markdown page comes
 * without its frontmatter, so a line counted in that text is that many short of the file's.
 */
function frontmatterLines(path, source) {
  try {
    const whole = readFileSync(path, 'utf8');
    const at = whole.indexOf(source);
    return at > 0 ? whole.slice(0, at).split('\n').length - 1 : 0;
  } catch {
    return 0;
  }
}

/**
 * The plugin.
 *
 * - `load` gives the DiaDraw core (`loadDiaDraw` of @diadraw/wasm); it is called at the first example.
 * - `renderBlock` and `hashText` are @diadraw/markdown's, so an example is drawn as a rendered block is.
 * - `base` is the site's base path, which the app is served under (`<base>app/`).
 * - `labels` maps a locale (`en`, `pl`, …) to its `diadraw.openDiagram`, `diadraw.exampleAlt` and
 *   `diadraw.exampleText` (see `exampleLabels`).
 * - `root` is the folder whose files' paths errors are given from.
 */
export default function exampleBlocks({ load, renderBlock, hashText, base, labels, root }) {
  const app = `${base.replace(/\/?$/, '/')}app/`;
  let core;
  let count = 0;
  return {
    name: 'diadraw-example',
    options: { position: true },
    async code(node, context) {
      if (!LANGUAGES.includes(node.lang)) {
        return undefined;
      }
      const meta = exampleMeta(node.meta);
      if (!meta.example) {
        return undefined;
      }
      const path = context.fileURL ? fileURLToPath(context.fileURL) : '';
      const file = path && root ? relative(root, path) : path || 'a page';
      // The fence's line; the document's first line is the one after it.
      const fence = node.position?.start.line ?? 0;
      const fail = (line, message) => {
        throw new Error(
          `${file}:${frontmatterLines(path, context.source) + fence + line}: DiaDraw example: ${message}`,
        );
      };
      if (meta.picture && !meta.title) {
        fail(0, 'a picture needs a title="…"');
      }
      core ??= load();
      const dd = await core;
      const { diagnostics } = dd.parse(node.value);
      if (diagnostics.length) {
        const [first] = diagnostics;
        fail(first.line, `${first.severity}: ${first.message} (column ${first.column})`);
      }
      const drawn = renderBlock(dd, node.value, {
        view: meta.view,
        idPrefix: `ex${hashText(node.value)}${count++}-`,
      });
      if (!drawn.ok) {
        fail(0, drawn.message);
      }
      const locale = /\/content\/docs\/([a-z]{2})\//.exec(path.replaceAll('\\', '/'))?.[1];
      const label = labels[locale] ?? labels.en;
      const href = `${app}#${await shareToken(node.value)}`;
      // An HTML block ends at the first blank line, so the SVG goes in without any. Each part
      // stands on a line of its own: in an MDX page, closing tags that share a line nest wrongly.
      const svg = drawn.svg.replace(/\n\s*\n/g, '\n').trim();
      // For a screen reader: a page of pictures has the same link and the same summary under each.
      const of = meta.picture ? `<span class="sr-only">: ${escaped(meta.title)}</span>` : '';
      const figure = [
        `<figure class="dd-diagram dd-example" data-view="${escaped(drawn.view)}" data-pagefind-ignore>`,
        `<div class="dd-example-picture" role="img" aria-label="${escaped(meta.picture ? meta.title : label.alt)}">`,
        svg,
        '</div>',
        `<figcaption><a href="${escaped(href)}">${escaped(label.open)}${of}</a></figcaption>`,
        '</figure>',
      ].join('\n');
      const insert = (where, raw) => context[where](node, { raw, mdxExpressions: false });
      if (meta.picture) {
        const open = `<details class="dd-example-text">\n<summary class="dd-example-summary">${escaped(label.text)}${of}</summary>`;
        insert('insertBefore', `${figure}\n${open}`);
        insert('insertAfter', '</details>');
      } else {
        insert('insertAfter', figure);
      }
      return undefined;
    },
  };
}

/** The labels of every language, from the site's UI strings (src/content/i18n/). */
export function exampleLabels(folder) {
  const labels = {};
  for (const locale of ['en', 'pl', 'uk', 'fr', 'de']) {
    const strings = JSON.parse(readFileSync(new URL(`${locale}.json`, folder), 'utf8'));
    labels[locale] = {
      open: strings['diadraw.openDiagram'],
      alt: strings['diadraw.exampleAlt'],
      text: strings['diadraw.exampleText'],
    };
  }
  return labels;
}

/**
 * The examples' figures in a built page: how many, and what is wrong with them, as messages. A
 * figure holds the picture, with the diagram and nothing else, and then the caption with the
 * link. The Markdown processor has nested the caption inside the picture before (in an MDX page),
 * where it stands on the diagram's white and cannot be read in the dark theme.
 */
export function examplesIn(html) {
  const tree = unified().use(rehypeParse).parse(html);
  const figures = selectAll('figure.dd-example', tree);
  const problems = [];
  for (const figure of figures) {
    const elements = figure.children.filter((child) => child.type === 'element');
    const [picture, caption] = elements;
    const whole =
      elements.length === 2 &&
      picture.tagName === 'div' &&
      select('svg', picture) &&
      !select('figcaption, a', picture) &&
      caption.tagName === 'figcaption' &&
      /#v1:/.test(String(select('a', caption)?.properties.href));
    if (!whole) {
      problems.push(
        `the figure of an example (view "${figure.properties.dataView}") is not a picture and then a caption with its link`,
      );
    }
  }
  return { count: figures.length, problems };
}

function* pages(dir) {
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    const path = join(dir, entry.name);
    if (entry.isDirectory()) {
      yield* pages(path);
    } else if (entry.name.endsWith('.html')) {
      yield path;
    }
  }
}

/** An Astro integration: after a build, every example's figure in every page must be whole. */
export function checkExamples() {
  return {
    name: 'diadraw-examples',
    hooks: {
      'astro:build:done': ({ dir, logger }) => {
        const dist = fileURLToPath(dir);
        let figures = 0;
        const failures = [];
        for (const file of pages(dist)) {
          const html = readFileSync(file, 'utf8');
          if (!html.includes('dd-example')) {
            continue;
          }
          const { count, problems } = examplesIn(html);
          figures += count;
          failures.push(...problems.map((problem) => `${relative(dist, file)}: ${problem}`));
        }
        if (failures.length) {
          throw new Error(`diadraw-examples:\n${failures.join('\n')}`);
        }
        logger.info(`${figures} examples drawn under their text`);
      },
    },
  };
}
