// The links of a page that scripts/sync-docs.mjs copies from the repository, rewritten for the
// site: a link to another copied page goes to that page, a guide's picture to its copy among the
// site's assets, and a link to anything else in the repository to the file on GitHub.

import { existsSync } from 'node:fs';
import { dirname, join, posix, relative, sep } from 'node:path';

/** A link from the page at `fromSlug` to `toSlug`, relative so it works under any base. */
export function pageLink(fromSlug, toSlug, hash) {
  const rel = posix.relative(fromSlug, toSlug);
  return `${rel === '' ? './' : `${rel}/`}${hash}`;
}

/**
 * Where a text is code, as [start, end) offsets: fenced blocks, and code spans as CommonMark
 * reads them, from a run of backticks to the next run of that length in the same paragraph (a
 * span may wrap onto the next line).
 */
function codeRanges(text) {
  const code =
    /^[ \t]*(`{3,}|~{3,})[^\n]*\n[\s\S]*?^[ \t]*\1[^\n]*$|(?<!`)(`+)(?!`)(?:[^\n]|\n(?![ \t]*\n))*?(?<!`)\2(?!`)/gm;
  return Array.from(text.matchAll(code), (match) => [match.index, match.index + match[0].length]);
}

/**
 * Makes the function that rewrites one page's links.
 *
 * - `root`: the repository's folder.
 * - `pages`: repository path (posix) → the site's slug, for every copied page.
 * - `blob`: the address of a repository file on GitHub, up to its path.
 * - `pictures`: the repository folder (posix) of the pictures that pages show, and `assets`: the
 *   folder that holds the copy of `docs/` for the site (`<assets>/guide/images/…`).
 * - `splitDsl`: where a link to the reference as one page (docs/dsl.md) goes now, from its hash.
 * - `shownHash`: the hash to use for a page (its repository path) and the hash of the link, since
 *   a translation has headings of its own (scripts/anchors.mjs), or undefined when the page has no
 *   such heading; without it, hashes stay.
 * - `warn`: says what was left out of a page (console.warn).
 *
 * The function takes the page's text, `canonical` (the English page's path in the repository:
 * a translation uses the English page's relative links), the page's slug, its file in the site
 * and, for a translation, `source`, the path of the file the text was read from.
 *
 * A picture that is missing or kept in another folder stops the build, because the page would
 * show a broken image, and the error names the file that has the mistake. So does a picture
 * that is not read as an image (alt text with brackets within brackets, say): it would become a
 * link to GitHub, which shows nothing. A translation is the exception for a missing picture:
 * the pull request that renamed or removed it may not edit the translations, so the translated
 * page goes without the picture until it is translated again. A section that is gone is treated
 * the same way: a translation's link opens the top of the page, and an English page's link keeps
 * its hash, so that the check of the built pages (tools/pages/build.mjs) reports it. An image in a
 * code block or a code span is an example, not a picture of the page: it stays as it is written.
 */
export function linkRewriter({
  root,
  pages,
  blob,
  pictures,
  assets,
  splitDsl,
  shownHash = (_page, hash) => hash,
  warn = console.warn,
}) {
  // An image's `![alt` is part of the match, so that a picture is told from a link. Its text may
  // hold brackets in pairs (`![Add shape [beta]](…)`), but no lone `[`: a stray `![` in prose
  // then cannot swallow the text of a link after it.
  const link = /(!\[(?:[^[\]]|\[[^[\]]*\])*)?\]\(([^)\s]+)\)/g;
  return (text, canonical, slug, file, source = canonical) => {
    const code = codeRanges(text);
    const inCode = (offset) => code.some(([start, end]) => offset >= start && offset < end);
    return text.replace(link, (whole, image = '', target, offset) => {
      if (/^[a-z]+:/i.test(target) || target.startsWith('#')) {
        return whole;
      }
      if (image && inCode(offset)) {
        return whole;
      }
      let [path, hash = ''] = target.split(/(?=#)/);
      let resolved = posix.normalize(posix.join(posix.dirname(canonical), path));
      if (image) {
        // A picture: the copy among the site's assets, by a path from this page's file. Astro
        // sizes and compresses what a page reaches that way; a file on GitHub it would not show.
        if (!resolved.startsWith(`${pictures}/`)) {
          // A translator tends to write the path from the translation's own folder.
          const read =
            source === canonical ? '' : ` (a translation's links are read from ${canonical})`;
          throw new Error(
            `${source}: a page's pictures are kept in ${pictures}/, but ${target} is ${resolved}${read}`,
          );
        }
        if (!existsSync(join(root, resolved))) {
          if (source === canonical) {
            throw new Error(`${source}: no picture at ${resolved}`);
          }
          warn(
            `sync-docs: ${source} shows ${resolved}, which is not there; the picture is left out`,
          );
          return '';
        }
        const copy = join(assets, resolved.slice('docs/'.length));
        return `${image}](${relative(dirname(file), copy).split(sep).join('/')})`;
      }
      if (resolved.startsWith(`${pictures}/`) && !inCode(offset)) {
        throw new Error(
          `${source}: ${target} is a picture, but it is not read as an image here; show it as ![what it shows](${target}), with no brackets within brackets in the text`,
        );
      }
      if (resolved === 'docs/dsl.md') {
        ({ source: resolved, hash } = splitDsl(hash));
      }
      const page = pages.get(resolved);
      if (!page) {
        return `](${blob}${resolved}${hash})`;
      }
      let shown = shownHash(resolved, hash);
      if (shown === undefined && source !== canonical) {
        warn(
          `sync-docs: ${source} links to ${resolved}${hash}, which is not there; the link opens the top of the page`,
        );
        shown = '';
      }
      return `](${pageLink(slug, page, shown ?? hash)})`;
    });
  };
}
