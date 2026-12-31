// The anchors of a page's headings, and the anchor that a link to one of them needs in a language.
//
// A page is shown in English until it is translated, and it is translated apart from the pages that
// link to it. So a link can name a heading by its English anchor when the page that is shown has the
// heading in another language: the heading at the same place is the one that is meant.

/** GitHub's (and Starlight's) anchor for a heading. */
export const anchor = (heading) =>
  heading
    .toLowerCase()
    .replace(/[^\p{L}\p{N} _-]/gu, '')
    .replace(/ /g, '-');

/**
 * The headings under a page's title, in order, each with its level and its anchor. A heading that is
 * there again gets a number, as in a built page. A line in a code block is no heading.
 */
export function headings(text) {
  const prose = text.replace(/^[ \t]*(`{3,}|~{3,})[^\n]*\n[\s\S]*?^[ \t]*\1[ \t]*$/gm, '');
  const seen = new Map();
  return Array.from(prose.matchAll(/^(#{2,6}) (.+)$/gm), ([, level, heading]) => {
    const id = anchor(heading.replace(/\[([^\]]*)\]\([^)]*\)/g, '$1').trim());
    const times = seen.get(id) ?? 0;
    seen.set(id, times + 1);
    return { level: level.length, id: times ? `${id}-${times}` : id };
  });
}

/**
 * The hash that leads to a heading in the page that is shown, `''` for the top of the page.
 *
 * - `hash`: what the link says, with its `#`, or `''`.
 * - `english`: the English page's text, and `shown`: the text of the page the reader gets, the
 *   same one when the page has no translation.
 *
 * An English anchor becomes the anchor of the heading at the same place in the translation. A
 * translation that has fallen behind can have other headings; then the link goes to the top of
 * the page. For an anchor that neither page has, the answer is undefined.
 */
export function shownHash(hash, english, shown) {
  const id = hash.slice(1);
  const there = headings(shown);
  if (!id || there.some((heading) => heading.id === id)) {
    return hash;
  }
  const from = headings(english);
  const place = from.findIndex((heading) => heading.id === id);
  if (place < 0) {
    return undefined;
  }
  const same =
    from.length === there.length && from.every(({ level }, i) => level === there[i].level);
  return same ? `#${there[place].id}` : '';
}
