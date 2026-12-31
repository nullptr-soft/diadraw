// The books of the reference that scripts/sync-docs.mjs copies: a folder of chapters and the
// first page, which is the book's index and lists the chapters in their order, each on a line
// that says what the chapter covers.

import { existsSync } from 'node:fs';
import { join, posix } from 'node:path';

/**
 * The first page of the book whose chapters are in the folder `dir` (a repository path, posix):
 * the folder's README, or the page beside the folder. docs/libraries.md is such a page: it was
 * there before it had chapters, and it keeps its place, its translations and the links to it.
 * A README in the folder wins, so a folder with a page beside it must not get one.
 */
export function firstPage(root, dir) {
  return existsSync(join(root, dir, 'README.md')) ? posix.join(dir, 'README.md') : `${dir}.md`;
}

/** A text as a pattern that matches only that text. */
const literal = (text) => text.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');

/**
 * A chapter's item in the list of the page `first`, up to the end of its link, as a pattern that
 * captures the chapter's name: `- [Title](name.md)` in a README, `- [Title](libraries/name.md)`
 * in a page beside its folder `dir`.
 */
function chapterItem(first, dir) {
  const folder = posix.relative(posix.dirname(first), dir);
  return `^- \\[[^\\]]+\\]\\(${literal(folder ? `${folder}/` : '')}([\\w-]+)\\.md\\)`;
}

/**
 * The names of the chapters in the folder `dir`, in the order the list of the page `first`
 * (its `text`) has them. A link to a chapter in the page's other text is not part of the list.
 */
export function chapterOrder(text, first, dir) {
  return Array.from(text.matchAll(new RegExp(chapterItem(first, dir), 'gm')), (match) => match[1]);
}

/**
 * The list of the page `first` (its `text`), a part at a time: each `###` heading over chapters
 * of the folder `dir`, with their names in order. Every chapter has to be under such a heading.
 */
export function chapterGroups(text, first, dir) {
  const groups = [];
  const seen = new Set();
  // Each part starts at a heading of level 1 to 3; the first is what stands before them all.
  for (const part of text.split(/^(?=#{1,3} )/m)) {
    const names = chapterOrder(part, first, dir);
    if (names.length === 0) {
      continue;
    }
    // Under any other heading, the group in the sidebar would have that heading's name.
    const heading = /^### (.*)/.exec(part)?.[1].trim();
    if (!heading) {
      throw new Error(`${first}: the chapter ${names[0]} is in the list under no ### heading`);
    }
    for (const name of names) {
      if (seen.has(name)) {
        throw new Error(`${first}: the chapter ${name} is in the list twice`);
      }

      seen.add(name);
    }
    groups.push({ heading, names });
  }
  return groups;
}

/**
 * Each chapter's name → what its line in the list says of it: the text after `: `, up to the
 * next item or a blank line. A chapter whose item says nothing is left out.
 */
export function chapterLines(text, first, dir) {
  const line = new RegExp(
    `${chapterItem(first, dir)}:\\s+([\\s\\S]*?)(?=\\n- |\\n\\n|\\n?(?![\\s\\S]))`,
    'gm',
  );
  return new Map(Array.from(text.matchAll(line), ([, name, says]) => [name, says]));
}
