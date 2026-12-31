// A page under docs/ shows a DiaDraw file of the repository by a link that is a paragraph of its
// own:
//
//   [Order process](../../corpus/bpmn-01-order-process.draw)
//
// In the repository that is a link to the file. The site's copy of the page has the file's diagram
// there, with a link that opens it in the web app and its text to unfold: the paragraph becomes an
// example block that holds the file (scripts/example-blocks.mjs draws it). The file stays the one
// place its text is written.

import { existsSync, readFileSync } from 'node:fs';
import { join, posix } from 'node:path';

// The lines around it are blank, so it is a paragraph; one inside a code block with blank lines
// around it would be taken too, and no page has a reason to show that.
const PARAGRAPH =
  /(?<=^|\n[ \t]*\r?\n)\[([^\]\n]+)\]\(([^)\s:]+\.draw)\)[ \t]*(?=\r?\n[ \t]*\r?\n|\r?\n?$)/g;

/**
 * `markdown` with each of these paragraphs replaced by its file's block. Paths are relative to
 * `canonical`, the English page's path in the repository, as every link of a translation is, and
 * `source` is the file the text was read from, for the error about a file that is not there.
 */
export function withDrawnFiles(markdown, { root, canonical, source = canonical }) {
  return markdown.replace(PARAGRAPH, (_whole, title, target) => {
    const path = posix.normalize(posix.join(posix.dirname(canonical), target));
    const file = join(root, path);
    if (path.startsWith('../') || !existsSync(file)) {
      throw new Error(`${source}: ${target} is not in the repository`);
    }
    // Either would end the block's info string, and the file's text would spill into the page.
    if (/["`]/.test(title)) {
      throw new Error(
        `${source}: the name of ${target} holds a quotation mark or a backtick: ${title}`,
      );
    }
    const text = readFileSync(file, 'utf8').replace(/\r\n/g, '\n').trimEnd();
    // Longer than any run of backticks in the file, which would end the block.
    const longest = Math.max(2, ...Array.from(text.matchAll(/`+/g), ([run]) => run.length));
    const fence = '`'.repeat(longest + 1);
    return `${fence}diadraw example picture title="${title}"\n${text}\n${fence}`;
  });
}
