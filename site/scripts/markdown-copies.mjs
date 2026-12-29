// What an AI agent reads in place of the HTML (https://llmstxt.org/, version 2.1): written into
// the built site after `astro build`.
//
//   <page>/index.md   a Markdown copy of every page, in every language: the page's address with
//                     index.md added. src/localizedMetadata.ts links it from the page's <head>.
//   llms.txt          the index: what DiaDraw is (src/llms.md), then every English page with its
//                     description, in the sidebar's sections and order.
//   llms-full.txt     every English page in one file, in the same order, but those it leaves out
//                     (`notInFull`: the credits, a list of components no agent needs).
//   llms-small.txt    the few pages an agent needs to draw a diagram (`small`), in one file that
//                     fits in its context in one fetch.
//
// The copies are made from the finished HTML, so they hold what a reader sees, whatever component
// drew it: a code block is its source, a callout a quote, a card a list item, and a diagram drawn
// from a block a line that names it. Links between pages go to the Markdown copies.

import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { matches, select, selectAll } from 'hast-util-select';
import rehypeParse from 'rehype-parse';
import rehypeRemark from 'rehype-remark';
import remarkGfm from 'remark-gfm';
import remarkStringify from 'remark-stringify';
import { unified } from 'unified';

const COPY = 'index.md';
/** What a Markdown copy leaves out, with comments: scripts, styles, icons, buttons, the footer. */
// .page-actions holds Copy page and View as Markdown (src/components/PageTitle.astro).
// An example's diagram and its link into the app go too: the copy keeps the example's text, which
// says the same (scripts/example-blocks.mjs).
const DROPPED =
  'script, style, link, svg, button, footer, .sl-anchor-link, .sr-only, .page-actions, figure.dd-example';

const parser = unified().use(rehypeParse);
const writer = unified()
  .use(rehypeRemark)
  .use(remarkGfm, { tablePipeAlign: false })
  .use(remarkStringify, { bullet: '-', emphasis: '_', rule: '-', listItemIndent: 'one' });

const element = (tagName, children = [], properties = {}) => ({
  type: 'element',
  tagName,
  properties,
  children,
});
const textNode = (value) => ({ type: 'text', value });
const isElement = (node, tagName) =>
  node.type === 'element' && (!tagName || node.tagName === tagName);
/** The text inside a node, with runs of whitespace as one space. */
const textOf = (node) =>
  (node.type === 'text' ? node.value : (node.children ?? []).map(textOf).join(''))
    .replace(/\s+/g, ' ')
    .trim();

/** Removes every descendant of `node` that `test` accepts. */
function remove(node, test) {
  if (!node.children) {
    return;
  }
  node.children = node.children.filter((child) => !test(child));
  for (const child of node.children) {
    remove(child, test);
  }
}

/** Replaces `node`, in place, with an element. */
function become(node, tagName, children, properties = {}) {
  node.tagName = tagName;
  node.properties = properties;
  node.children = children;
}

/** Starlight's and the site's components, as the plain HTML that says the same in Markdown. */
function simplify(main) {
  // A code block: its source is on the Copy button, with a DEL character between lines.
  for (const block of selectAll('.expressive-code', main)) {
    const pre = select('pre', block);
    const source = select('button[data-code]', block)?.properties.dataCode;
    const code =
      source === undefined ? textOf(pre ?? block) : String(source).replaceAll('\x7f', '\n');
    const language = pre?.properties.dataLanguage;
    become(block, 'pre', [
      element('code', [textNode(code)], language ? { className: [`language-${language}`] } : {}),
    ]);
  }
  // A diagram the build drew from a ```diadraw block: Markdown cannot hold it, so name it.
  for (const figure of selectAll('figure.diadraw', main)) {
    const view = figure.properties.dataView;
    become(figure, 'p', [element('em', [textNode(view ? `Diagram: ${view}` : 'Diagram')])]);
  }
  // A callout: a quote that opens with its label.
  for (const aside of selectAll('aside.starlight-aside', main)) {
    const title = select('.starlight-aside__title', aside);
    const body = select('.starlight-aside__content', aside);
    become(aside, 'blockquote', [
      element('p', [element('strong', [textNode(title ? textOf(title) : '')])]),
      ...(body?.children ?? []),
    ]);
  }
  // Cards and link cards: list items that open with the card's title.
  for (const card of selectAll('article.card', main)) {
    const title = select('.title', card);
    const body = select('.body', card);
    become(card, 'li', [
      element('p', [element('strong', [textNode(title ? textOf(title) : '')])]),
      ...(body?.children ?? []),
    ]);
  }
  for (const card of selectAll('.sl-link-card', main)) {
    const link = select('a', card);
    const description = select('.description', card);
    become(card, 'li', [
      element('a', [textNode(link ? textOf(link) : '')], { href: link?.properties.href }),
      ...(description ? [textNode(`: ${textOf(description)}`)] : []),
    ]);
  }
  // The home page's buttons: a list, or their labels run together.
  for (const actions of selectAll('.hero .actions', main)) {
    become(
      actions,
      'ul',
      selectAll('a', actions).map((link) => element('li', [link])),
    );
  }
  for (const grid of selectAll('.card-grid', main)) {
    become(
      grid,
      'ul',
      grid.children.filter((child) => isElement(child, 'li')),
    );
  }
  // A card outside a grid is still a list item, so it gets a list of its own.
  wrapLooseItems(main);
  remove(main, (node) => node.type === 'comment' || (isElement(node) && matches(DROPPED, node)));
  // A picture with no description is decoration.
  remove(main, (node) => isElement(node, 'img') && !node.properties.alt);
}

function wrapLooseItems(node) {
  if (!node.children) {
    return;
  }
  const inList = isElement(node, 'ul') || isElement(node, 'ol');
  node.children = node.children.map((child) =>
    isElement(child, 'li') && !inList ? element('ul', [child]) : child,
  );
  for (const child of node.children) {
    wrapLooseItems(child);
  }
}

/**
 * Makes every link and picture address absolute, and sends a link to another page of the site to
 * that page's Markdown copy. `pages` holds the paths of the site's pages, as in their addresses.
 */
function absoluteLinks(main, address, pages, origin) {
  const absolute = (value, toCopy) => {
    if (typeof value !== 'string' || value.startsWith('#')) {
      return value;
    }
    let target;
    try {
      target = new URL(value, address);
    } catch {
      return value;
    }
    if (toCopy && target.origin === address.origin && pages.has(target.pathname)) {
      target.pathname += COPY;
    }
    // Without a site address (a local build), addresses start at the server's root.
    return origin ? target.href : target.href.slice(target.origin.length);
  };
  for (const link of selectAll('a[href]', main)) {
    link.properties.href = absolute(link.properties.href, true);
  }
  for (const image of selectAll('img[src]', main)) {
    image.properties.src = absolute(image.properties.src, false);
  }
}

/** A built page as Markdown: its title, description and the Markdown of its content. */
export function pageToMarkdown(html, address, pages, origin) {
  const tree = parser.parse(html);
  const main = select('main', tree);
  const heading = main && select('h1', main);
  if (!heading) {
    return undefined;
  }
  const title = textOf(heading);
  const description = select('meta[name="description"]', tree)?.properties.content ?? '';
  simplify(main);
  absoluteLinks(main, address, pages, origin);
  const mdast = writer.runSync({ type: 'root', children: main.children });
  return { title, description, markdown: writer.stringify(mdast).trim() };
}

/** The sidebar of a built page: links `{ label, href }` and groups `{ label, items }`. */
export function sidebarOf(html) {
  const list = select('nav.sidebar ul.top-level', parser.parse(html));
  const walk = (ul) =>
    ul.children
      .filter((node) => isElement(node, 'li'))
      .map((item) => {
        const details = item.children.find((node) => isElement(node, 'details'));
        if (details) {
          const summary = details.children.find((node) => isElement(node, 'summary'));
          const inner = details.children.find((node) => isElement(node, 'ul'));
          return { label: summary ? textOf(summary) : '', items: inner ? walk(inner) : [] };
        }
        const link = item.children.find((node) => isElement(node, 'a'));
        return link ? { label: textOf(link), href: link.properties.href } : undefined;
      })
      .filter(Boolean);
  return list ? walk(list) : undefined;
}

/**
 * The sidebar as llms.txt sections, `{ title, links }`: a group is a section, a group inside it
 * a section named "Group: Inner", and links outside any group form the sections `loose` names,
 * the first run and then the rest. A page listed twice keeps its first place.
 */
export function sectionsOf(sidebar, loose) {
  const sections = [];
  const seen = new Set();
  const add = (title, entries) => {
    const links = entries.filter(({ href }) => !seen.has(href));
    for (const { href } of links) {
      seen.add(href);
    }
    if (links.length > 0) {
      sections.push({ title, links });
    }
  };
  const group = (title, items) => {
    add(
      title,
      items.filter((item) => item.href),
    );
    for (const inner of items.filter((item) => item.items)) {
      group(`${title}: ${inner.label}`, inner.items);
    }
  };
  let run = [];
  let runs = 0;
  const flush = () => {
    if (run.length > 0) {
      add(runs++ === 0 ? loose.first : loose.rest, run);
      run = [];
    }
  };
  for (const entry of sidebar) {
    if (entry.items) {
      flush();
      group(entry.label, entry.items);
    } else {
      run.push(entry);
    }
  }
  flush();
  return sections;
}

const frontmatter = (fields) =>
  `---\n${Object.entries(fields)
    .map(([key, value]) => `${key}: ${JSON.stringify(value)}`)
    .join('\n')}\n---\n`;

const words = (text) => text.split(/\s+/).filter(Boolean).length;

/** Pages as one Markdown file: each with the address it came from, between rules. */
const joined = (pages) =>
  `${pages
    .map(({ url, markdown }) => markdown.replace(/^(# .+)$/m, `$1\n\nSource: ${url}`))
    .join('\n\n---\n\n')}\n`;

/** About how many thousand words `text` holds, for the line that lists its file. */
const thousands = (text) => `${Math.round(words(text) / 1000)},000`;

/**
 * The pages of the files that hold several: `inFull` is `ordered` (every English page, in
 * llms.txt's order) without the pages `notInFull` names, and `small` those `small` names, in its
 * order. `english` maps a page's address path to the page and `rootPath` is the site's base path;
 * the options are paths under it, such as `agents/dsl/`. A path that names no English page, or
 * names one twice, stops the build.
 */
export function bundles(ordered, english, rootPath, { small, notInFull }) {
  const pagesAt = (option, paths) => {
    if (new Set(paths).size !== paths.length) {
      throw new Error(`markdown-copies: ${option} names a page twice: ${paths.join(', ')}`);
    }
    return paths.map((path) => {
      const page = english.get(rootPath + path);
      if (!page) {
        throw new Error(`markdown-copies: ${option} names ${path}, which is no English page`);
      }
      return page;
    });
  };
  const leftOut = pagesAt('notInFull', notInFull);
  const out = new Set(leftOut.map(({ url }) => url));
  return {
    inFull: ordered.filter(({ url }) => !out.has(url)),
    leftOut,
    small: pagesAt('small', small),
  };
}

/**
 * The Astro integration. `locales` are the folders of the other languages, `intro` the Markdown
 * file llms.txt opens with (its first lines are the `# title` and the `> summary`), and `loose`
 * names the sections of the sidebar's links that are in no group. `small` lists the English pages
 * of llms-small.txt, in its order, and `notInFull` the English pages llms-full.txt leaves out,
 * both as paths under the site's base such as `agents/dsl/` (see `bundles`). `src/llms.md` links
 * llms-small.txt, so `small` names at least one page.
 */
export default function markdownCopies({ locales, intro, loose, small, notInFull = [] }) {
  if (!small?.length) {
    throw new Error('markdown-copies: `small` names no page for llms-small.txt');
  }
  let site;
  let base;
  return {
    name: 'diadraw-markdown-copies',
    hooks: {
      'astro:config:done': ({ config }) => {
        site = config.site;
        base = config.base.replace(/\/?$/, '/');
      },
      'astro:build:done': ({ dir, pages, logger }) => {
        const out = fileURLToPath(dir);
        // Without `site` the addresses are root-relative; the origin only resolves them.
        const root = new URL(base, site ?? 'http://localhost');
        // Every page but the "not found" page, which Astro writes as 404.html.
        const paths = pages
          .map(({ pathname }) => pathname)
          .filter((pathname) => !/(^|\/)404\/?$/.test(pathname))
          .map((pathname) => pathname.replace(/([^/])$/, '$1/'));
        const known = new Set(paths.map((pathname) => root.pathname + pathname));
        /** Site path of an English page → its copy. */
        const english = new Map();
        let sidebar;
        for (const pathname of paths) {
          const html = readFileSync(join(out, pathname, 'index.html'), 'utf8');
          const address = new URL(pathname, root);
          const page = pageToMarkdown(html, address, known, site);
          if (!page) {
            throw new Error(`markdown-copies: ${pathname}index.html has no <main> with a heading`);
          }
          const url = site ? address.href : address.pathname;
          const { title, description, markdown } = page;
          writeFileSync(
            join(out, pathname, COPY),
            `${frontmatter({ title, description, url })}\n${markdown}\n`,
          );
          if (!locales.includes(pathname.split('/')[0])) {
            english.set(address.pathname, { pathname, url, ...page });
            sidebar ??= sidebarOf(html);
          }
        }
        if (!sidebar) {
          throw new Error('markdown-copies: no English page has a sidebar to order llms.txt by');
        }

        const sections = sectionsOf(sidebar, loose);
        const inSidebar = sections.flatMap(({ links }) => links.map(({ href }) => href));
        // A sidebar link into the site is a page; any other address is listed as it is.
        const missing = inSidebar.filter(
          (href) => href.startsWith(root.pathname) && !english.has(href),
        );
        if (missing.length > 0) {
          throw new Error(`markdown-copies: the sidebar links to no page at ${missing.join(', ')}`);
        }
        // The home page first, the sidebar's pages in order, then any page the sidebar leaves out.
        const ordered = [...new Set([root.pathname, ...inSidebar, ...english.keys()])]
          .map((href) => english.get(href))
          .filter(Boolean);
        const {
          inFull,
          leftOut,
          small: smallPages,
        } = bundles(ordered, english, root.pathname, { small, notInFull });
        const full = joined(inFull);
        writeFileSync(join(out, 'llms-full.txt'), full);
        const smallText = joined(smallPages);
        writeFileSync(join(out, 'llms-small.txt'), smallText);

        const [head, ...rest] = readFileSync(intro, 'utf8')
          .trim()
          .split(/\n{2,}/);
        const summary = rest[0]?.startsWith('>') ? [rest.shift()] : [];
        // The introduction is written by hand: a link in it to a page that has moved stops the build.
        for (const [, target] of rest.join('\n').matchAll(/\]\(([^)#]*index\.md)(?:#[^)]*)?\)/g)) {
          if (!english.has(root.pathname + target.slice(0, -COPY.length))) {
            throw new Error(
              `markdown-copies: ${intro} links to ${target}, which is no page's copy`,
            );
          }
        }
        const line = ({ label, href }) => {
          const page = english.get(href);
          if (!page) {
            return `- [${label}](${href})`;
          }
          const { pathname, title, description } = page;
          return `- [${title}](${pathname}${COPY})${description ? `: ${description}` : ''}`;
        };
        const list = ({ title, links }) => `## ${title}\n\n${links.map(line).join('\n')}`;
        const index = [
          head,
          ...summary,
          // Relative links resolve against this line wherever the file is read (version 2.1).
          ...(site ? [`Base URL: ${root.href}`] : []),
          ...rest,
          ...sections.map(list),
          [
            '## Pages in one file',
            '',
            `- [llms-small.txt](llms-small.txt): what an agent needs to draw a diagram, in one Markdown file of about ${thousands(smallText)} words: ${smallPages.map(({ title }) => title).join(', ')}.`,
            `- [llms-full.txt](llms-full.txt): ${inFull.length} English pages in one Markdown file, about ${thousands(full)} words${leftOut.length > 0 ? `; it leaves out ${leftOut.map(({ title }) => title).join(', ')}` : ''}. Fetch single pages when you know which you need.`,
          ].join('\n'),
        ].join('\n\n');
        writeFileSync(join(out, 'llms.txt'), `${index}\n`);
        logger.info(
          `${paths.length} Markdown copies, llms.txt (${ordered.length} pages), llms-full.txt (${inFull.length}) and llms-small.txt (${smallPages.length})`,
        );
      },
    },
  };
}
