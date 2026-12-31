// Which section of the site holds each book of docs/ and each chapter, for the pages
// (sync-docs.mjs) and for the sidebar (astro.config.mjs).

import { readFileSync, readdirSync } from 'node:fs';
import { join, posix } from 'node:path';
import { chapterGroups, firstPage } from './books.mjs';
import { withoutRepositoryOnly } from './repository-only.mjs';

/**
 * Folders of chapters under docs/ (books.mjs) → the section of the site that holds them. A
 * book's first page is its index, and lists the chapters in their order: the folder's README, or
 * the page beside the folder (docs/libraries.md).
 */
export const books = new Map([
  ['guide', 'guide'],
  ['dsl', 'language'],
  ['libraries', 'libraries'],
]);

/**
 * The guide's chapters that answer the question of another section → their site slugs. They stay
 * chapters of the guide in docs/, and its first page describes them; astro.config.mjs lists them
 * in the sidebar.
 */
export const placed = new Map([
  ['docs/guide/what-is-diadraw.md', 'start/what-is-diadraw'],
  ['docs/guide/install.md', 'start/install'],
  ['docs/guide/tour.md', 'start/tour'],
  ['docs/guide/canvas-tutorial.md', 'learn/canvas-tutorial'],
  ['docs/guide/examples.md', 'learn/examples'],
  ['docs/guide/cheat-sheet.md', 'learn/cheat-sheet'],
  ['docs/guide/c4-diagrams.md', 'diagrams/c4'],
  ['docs/guide/flowcharts.md', 'diagrams/flowcharts'],
  ['docs/guide/sequence-diagrams.md', 'diagrams/sequence'],
  ['docs/guide/bpmn-diagrams.md', 'diagrams/bpmn'],
  ['docs/guide/cloud-diagrams.md', 'diagrams/aws-and-google-cloud'],
  ['docs/guide/freeform-diagrams.md', 'diagrams/freeform'],
  ['docs/guide/uml.md', 'diagrams/uml'],
  ['docs/guide/er-diagrams.md', 'diagrams/er-diagrams'],
  ['docs/guide/command-line.md', 'integrations/command-line'],
  ['docs/guide/vscode.md', 'integrations/vscode'],
  ['docs/guide/import-export.md', 'integrations/import-export'],
  ['docs/guide/markdown.md', 'integrations/markdown'],
  ['docs/guide/confluence.md', 'integrations/confluence'],
  ['docs/guide/python.md', 'integrations/python'],
  ['docs/guide/agents.md', 'integrations/agents'],
  ['docs/guide/feedback.md', 'about/feedback'],
  ['docs/guide/releases.md', 'about/releases'],
  ['docs/guide/code.md', 'about/code'],
]);

/** The chapters in the folder `dir` (a repository path, posix) of `root`: their names, sorted. */
export function chapterFiles(root, dir) {
  return readdirSync(join(root, dir))
    .filter((file) => file.endsWith('.md') && file !== 'README.md')
    .map((file) => file.slice(0, -'.md'.length))
    .sort();
}

/**
 * The sidebar of a book's section: its first page, then a closed group for each heading over the
 * first page's list, with that part's chapters. `labels` has the headings in the other languages
 * (src/chapter-groups.json). A chapter that another section holds is left out, and so is a
 * heading with no chapter left. One that the list forgets goes last.
 */
export function bookSidebar(root, book, labels) {
  const dir = `docs/${book}`;
  const section = books.get(book);
  const first = firstPage(root, dir);
  const text = withoutRepositoryOnly(readFileSync(join(root, first), 'utf8'), first);
  const here = (name) => !placed.has(posix.join(dir, `${name}.md`));
  const slug = (name) => `${section}/${name}`;
  const items = [section];
  const listed = new Set();
  for (const { heading, names } of chapterGroups(text, first, dir)) {
    for (const name of names) {
      listed.add(name);
    }
    const slugs = names.filter(here).map(slug);
    if (slugs.length === 0) {
      continue;
    }
    const translations = Object.hasOwn(labels, heading) ? labels[heading] : undefined;
    if (!translations) {
      console.warn(`sidebar: "${heading}" (${first}) has no translations; it stays in English`);
    }
    items.push({ label: heading, translations: translations ?? {}, collapsed: true, items: slugs });
  }
  for (const name of chapterFiles(root, dir).filter((name) => here(name) && !listed.has(name))) {
    console.warn(`sidebar: ${dir}/${name}.md is not in the list of ${first}; it goes last`);
    items.push(slug(name));
  }
  return items;
}
