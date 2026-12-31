// What a page under docs/ says only to someone who reads it in the repository: the lines from a
// `<!-- repository-only -->` line to the next `<!-- /repository-only -->` line. The site says the
// same thing in a place of its own (who wrote the text is in its footer, on every page), so the
// copy of the page for the site leaves these lines out.
//
// A marker is a whole line, in a code block too. Its words anywhere else in a page, inside a line
// or indented, stop the build. So a page cannot show the markers as an example.

const OPEN = '<!-- repository-only -->';
const CLOSE = '<!-- /repository-only -->';
// The blank line before the block goes with it, so that none is left doubled. `(?<!\r)`: in a file
// with Windows line endings `^` also matches between \r and \n, and would leave the \r behind.
const BLOCK = new RegExp(
  `(?:(?<!\\r)^\\r?\\n)?^${OPEN}\\r?\\n[\\s\\S]*?^${CLOSE}(?:\\r?\\n|$)`,
  'gm',
);

/**
 * `markdown` without its repository-only blocks. A marker left without its other half would hide
 * lines meant for the site, or let through lines that are not, so it is an error that names
 * `source`.
 */
export function withoutRepositoryOnly(markdown, source) {
  const unpaired = (marker) =>
    new Error(`${source}: ${marker} without its other half, each on a line of its own`);
  const rest = markdown.replace(BLOCK, (block) => {
    // A second opening marker in a block: the first was never closed, and all the lines down to
    // the next block's end would go with it.
    if (block.indexOf(OPEN) !== block.lastIndexOf(OPEN)) {
      throw unpaired(OPEN);
    }
    return '';
  });
  for (const marker of [OPEN, CLOSE]) {
    if (rest.includes(marker)) {
      throw unpaired(marker);
    }
  }
  return rest;
}
