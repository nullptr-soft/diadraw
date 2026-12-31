// Measures the built site's English pages against the readability standard below, so that a
// rewrite has a before and an after, and a page that grows past a limit shows up.
//
//   npm run readability                  every page with what is over a limit, worst first
//   npm run readability -- <address>     one page (`language/freeform/`): each paragraph, list
//                                        item and list over a limit, with its section and first words
//   npm run readability -- --json        the same numbers as JSON
//
// It reads the HTML in dist/, so run it after `npm run build`. It reads what a visitor reads: the
// pages copied from docs/, the MDX pages and their components alike. It only reports and never
// fails; the limits are goals for the pages' rewrite, not rules the pages keep today.

import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { join, relative } from 'node:path';
import { fileURLToPath } from 'node:url';
import { matches, select, selectAll } from 'hast-util-select';
import rehypeParse from 'rehype-parse';
import { unified } from 'unified';

/** The standard: what a page may hold before it is over a limit. */
export const LIMITS = {
  /** A paragraph: this many words, and this many sentences. */
  paragraphWords: 60,
  paragraphSentences: 3,
  /** A list item's own words; a longer one reads better as a table row or a section. */
  itemWords: 30,
  /** The items of one list. */
  listItems: 7,
  /** From this many items, a list of terms with their explanations reads better as a table. */
  termListItems: 3,
  /** A page's words; a longer one splits. */
  pageWords: 1500,
  /** Words in a row with no heading between them. */
  stretchWords: 300,
};

const parser = unified().use(rehypeParse);

const isElement = (node, name) =>
  node.type === 'element' && (name === undefined || node.tagName === name);

/** What is not prose: code blocks, drawn diagrams, and what a visitor does not read as text. */
const SKIPPED =
  'pre, figure, .dd-kinds, .expressive-code, script, style, svg, button, .sl-anchor-link, .sr-only';

function textOf(node, skip = () => false) {
  if (node.type === 'text') {
    return node.value;
  }
  if (!node.children || (isElement(node) && (matches(SKIPPED, node) || skip(node)))) {
    return '';
  }
  return node.children.map((child) => textOf(child, skip)).join('');
}

const words = (text) => (text.match(/\S+/g) ?? []).length;

/** A sentence ends at . ! or ? before a space and a capital, a quote, code or a bracket. */
const sentences = (text) =>
  text
    .replace(/\s+/g, ' ')
    .split(/(?<=[.!?])["')\]]*\s+(?=[\p{Lu}`"'([*])/u)
    .filter((sentence) => sentence.trim()).length;

const opening = (text) => text.replace(/\s+/g, ' ').trim().slice(0, 70);

/** Whether a list item opens with a term (bold, code, a link) that the rest of it explains. */
function opensWithTerm(item) {
  const holder = item.children.find((child) => isElement(child, 'p')) ?? item;
  const inline = holder.children.filter(
    (child) => child.type !== 'text' || child.value.trim() !== '',
  );
  const [lead, next] = inline;
  if (!lead || !isElement(lead) || !['strong', 'code', 'a', 'em'].includes(lead.tagName)) {
    return false;
  }
  if (lead.tagName === 'strong') {
    return true;
  }
  const after = next ? textOf(next).trimStart() : '';
  return /^[:,(\u2013\u2014]|^(is|are|means|draws|says|adds|opens|shows|sets|takes|writes|makes|puts)\b/.test(
    after,
  );
}

/**
 * A built page measured: its words, and each paragraph, list item and list over a limit, as
 * `{ section, words, text }` under the heading it stands under.
 */
export function measure(html) {
  const tree = parser.parse(html);
  const main = select('main', tree);
  const content = main && (select('.sl-markdown-content', main) ?? main);
  const page = {
    title: main ? textOf(select('h1', main) ?? { children: [] }).trim() : '',
    words: 0,
    paragraphs: [],
    items: [],
    lists: [],
    termLists: [],
    stretches: [],
    examples: 0,
    drawn: 0,
    tables: 0,
  };
  if (!content) {
    return page;
  }
  // A DiaDraw example is a code block in the language; a diagram is one the build drew, from a
  // ```diadraw render block or by a component of the tutorial and the concepts.
  page.examples = selectAll('pre[data-language="diadraw"]', content).length;
  page.drawn = selectAll('figure.diadraw, figure.dd-diagram', content).length;
  let section = '(top)';
  let stretch = 0;
  const endStretch = () => {
    if (stretch > LIMITS.stretchWords) {
      page.stretches.push({ section, words: stretch });
    }
    stretch = 0;
  };
  const count = (text) => {
    const n = words(text);
    page.words += n;
    stretch += n;
    return n;
  };

  const visit = (node) => {
    if (!isElement(node)) {
      return;
    }
    if (matches(SKIPPED, node)) {
      return;
    }
    if (/^h[1-6]$/.test(node.tagName)) {
      endStretch();
      section = textOf(node).trim();
      page.words += words(section);
      return;
    }
    if (node.tagName === 'p') {
      const text = textOf(node);
      const n = count(text);
      if (n > LIMITS.paragraphWords || sentences(text) > LIMITS.paragraphSentences) {
        page.paragraphs.push({
          section,
          words: n,
          sentences: sentences(text),
          text: opening(text),
        });
      }
      return;
    }
    if (node.tagName === 'ul' || node.tagName === 'ol') {
      const items = node.children.filter((child) => isElement(child, 'li'));
      const nested = (child) => isElement(child, 'ul') || isElement(child, 'ol');
      for (const item of items) {
        const own = textOf(item, nested);
        const n = count(own);
        if (n > LIMITS.itemWords) {
          page.items.push({ section, words: n, text: opening(own) });
        }
      }
      if (items.length > LIMITS.listItems) {
        page.lists.push({ section, items: items.length, text: opening(textOf(items[0], nested)) });
      }
      const terms = items.filter(opensWithTerm).length;
      if (items.length >= LIMITS.termListItems && terms >= Math.ceil(items.length * 0.75)) {
        page.termLists.push({
          section,
          items: items.length,
          text: opening(textOf(items[0], nested)),
        });
      }
      for (const item of items) {
        for (const child of item.children) {
          if (nested(child)) {
            visit(child);
          }
        }
      }
      return;
    }
    if (node.tagName === 'table') {
      // A table's words are the page's, but not a stretch's: a table is not read in a row.
      page.tables += 1;
      page.words += words(textOf(node));
      return;
    }
    for (const child of node.children) {
      visit(child);
    }
  };
  for (const child of content.children) {
    visit(child);
  }
  endStretch();
  return page;
}

function* htmlFiles(dir) {
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    const path = join(dir, entry.name);
    if (entry.isDirectory()) {
      yield* htmlFiles(path);
    } else if (entry.name === 'index.html') {
      yield path;
    }
  }
}

/** The English pages of a built site: `{ address, ...measure }`, by address. */
export function measureSite(dist) {
  const pages = [];
  for (const file of htmlFiles(dist)) {
    const html = readFileSync(file, 'utf8');
    // A page in another language, and anything that is not a page of the site (the app).
    if (!/<html[^>]*\blang="en"/.test(html) || !html.includes('sl-markdown-content')) {
      continue;
    }
    const address = relative(dist, join(file, '..')).replaceAll('\\', '/');
    pages.push({ address: address ? `${address}/` : '', ...measure(html) });
  }
  return pages.sort((a, b) => a.address.localeCompare(b.address));
}

/** The words of a page that stand in a paragraph or a list item over its limit. */
const longWords = (page) =>
  [...page.paragraphs, ...page.items].reduce((n, entry) => n + entry.words, 0);

function table(rows) {
  const widths = rows[0].map((_, column) =>
    Math.max(...rows.map((row) => String(row[column]).length)),
  );
  return rows
    .map((row) =>
      row
        .map((cell, column) =>
          column === 0
            ? String(cell).padEnd(widths[column])
            : String(cell).padStart(widths[column]),
        )
        .join('  '),
    )
    .join('\n');
}

const sum = (list, of) => list.reduce((n, page) => n + of(page), 0);

function summary(pages) {
  const header = [
    'Page',
    'Words',
    'In long text',
    'Paragraphs',
    'Items',
    'Lists',
    'Term lists',
    'Stretches',
    'Examples',
    'Diagrams',
  ];
  const row = (name, list) => [
    name,
    sum(list, (p) => p.words),
    sum(list, longWords),
    sum(list, (p) => p.paragraphs.length),
    sum(list, (p) => p.items.length),
    sum(list, (p) => p.lists.length),
    sum(list, (p) => p.termLists.length),
    sum(list, (p) => p.stretches.length),
    sum(list, (p) => p.examples),
    sum(list, (p) => p.drawn),
  ];
  // The page with the most words to rework comes first.
  const worst = [...pages].sort((a, b) => longWords(b) - longWords(a) || b.words - a.words);
  const long = pages.filter((page) => page.words > LIMITS.pageWords).length;
  return [
    `Readability of ${pages.length} English pages. The columns count what is over a limit:`,
    `  Paragraphs   over ${LIMITS.paragraphWords} words or ${LIMITS.paragraphSentences} sentences`,
    `  Items        list items over ${LIMITS.itemWords} words`,
    `  Lists        over ${LIMITS.listItems} items`,
    `  Term lists   ${LIMITS.termListItems} or more terms with their explanations, which a table shows better`,
    `  Stretches    over ${LIMITS.stretchWords} words with no heading`,
    'In long text is the words of those paragraphs and items. Examples are code blocks of DiaDraw',
    'text, and Diagrams the pictures the build drew.',
    '',
    table([
      header,
      ...worst.map((page) => row(page.address || '(home)', [page])),
      row('Total', pages),
    ]),
    '',
    `${long} of ${pages.length} pages are over ${LIMITS.pageWords} words.`,
  ].join('\n');
}

function detail(page) {
  const lines = [`${page.address || '(home)'}: ${page.title}, ${page.words} words`];
  const part = (title, list, say) => {
    if (list.length) {
      lines.push('', `${title} (${list.length})`, ...list.map((entry) => `  ${say(entry)}`));
    }
  };
  const where = (entry) => `[${entry.section}] ${entry.text}`;
  part(
    'Paragraphs over the limit',
    page.paragraphs,
    (e) => `${e.words} words, ${e.sentences} sentences  ${where(e)}`,
  );
  part('List items over the limit', page.items, (e) => `${e.words} words  ${where(e)}`);
  part('Lists over the limit', page.lists, (e) => `${e.items} items  ${where(e)}`);
  part('Lists of terms, for a table', page.termLists, (e) => `${e.items} items  ${where(e)}`);
  part(
    'Stretches with no heading',
    page.stretches,
    (e) => `${e.words} words  under [${e.section}]`,
  );
  return lines.join('\n');
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const dist = fileURLToPath(new URL('../dist', import.meta.url));
  if (!existsSync(dist)) {
    console.error('readability: build the site first (`npm run build`); dist/ is missing.');
    process.exit(1);
  }
  const pages = measureSite(dist);
  const args = process.argv.slice(2);
  const address = args.find((arg) => !arg.startsWith('--'));
  if (args.includes('--json')) {
    console.log(JSON.stringify({ limits: LIMITS, pages }, null, 2));
  } else if (address) {
    // `/` is the home page; any other address is taken with or without its slashes.
    const wanted = address.replace(/^\/+|\/+$/g, '');
    const page = pages.find((p) => p.address === (wanted ? `${wanted}/` : ''));
    if (!page) {
      console.error(`readability: no English page at ${address}`);
      process.exit(1);
    }
    console.log(detail(page));
  } else {
    console.log(summary(pages));
  }
}
