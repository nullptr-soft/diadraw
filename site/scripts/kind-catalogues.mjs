// A library's page under docs/libraries/ shows every kind of the library by a link to its manifest
// that is a paragraph of its own, and every kind of line by one to the manifest's `relationships`:
//
//   [Every kind of the uml library](../../assets/builtin/uml/diadraw-library.json)
//   [Every kind of line of the uml library](../../assets/builtin/uml/diadraw-library.json#relationships)
//
// In the repository those are links to the manifest. The site's copy of the page has the kinds
// there, each drawn, with its name and what to write, in the groups that Add shape has.
// scripts/render-kinds.mjs makes the pictures and the list this reads; a site built without them
// (`npm run sync-docs` alone, before the core is built) keeps the link.

import { posix } from 'node:path';
import { escaped } from './escaped.mjs';

const PARAGRAPH =
  /(?<=^|\n[ \t]*\n)\[([^\]\n]+)\]\(([^)\s#:]*\/)diadraw-library\.json(#relationships)?\)[ \t]*(?=\n[ \t]*\n|\n?$)/g;

/** With more kinds than this the groups are folded: AWS has over seven hundred. */
const FOLDED = 100;

/** The kinds of `items` as a list: the picture, the name and what a document writes. */
function list(items, written, folder) {
  const rows = items.map(({ name, label, file, width, height }) =>
    [
      `<li><img class="dd-kind" src="${folder}/${file}" width="${width}" height="${height}" loading="lazy" decoding="async" alt="">`,
      `<span>${escaped(label)}</span> <code>${escaped(written(name))}</code></li>`,
    ].join(''),
  );
  return `<ul>\n${rows.join('\n')}\n</ul>`;
}

/** The kinds by their group, in the manifest's order. */
function groups(kinds) {
  const byName = new Map();
  for (const kind of kinds) {
    byName.set(kind.category, [...(byName.get(kind.category) ?? []), kind]);
  }
  return [...byName];
}

function catalogue({ kinds, lines }, library, onlyLines, folder) {
  if (onlyLines) {
    return list(lines, (name) => `-[${library}:${name}]->`, folder);
  }
  const written = (name) => `${library}:${name}`;
  return groups(kinds)
    .map(([group, items]) => {
      const shown = list(items, written, folder);
      return kinds.length > FOLDED
        ? `<details>\n<summary>${escaped(group)} (${items.length})</summary>\n${shown}\n</details>`
        : `<p>${escaped(group)}</p>\n${shown}`;
    })
    .join('\n');
}

/**
 * `markdown` with each of these paragraphs replaced by the library's kinds, as HTML in one block.
 *
 * - `catalogues`: what render-kinds.mjs wrote (`public/kinds/kinds.json`), or undefined.
 * - `canonical`: the English page's path in the repository, which its links are relative to.
 * - `source`: the file that has `markdown`, for a message; a translation's is not `canonical`.
 * - `toRoot`: the way from the page to the site's root, such as `../../`, so that the pictures are
 *   found under any base.
 */
export function withKindCatalogues(
  markdown,
  { catalogues, canonical, source = canonical, toRoot },
) {
  if (!catalogues) {
    return markdown;
  }
  return markdown.replace(PARAGRAPH, (_whole, _text, path, lines) => {
    const folder = posix.normalize(posix.join(posix.dirname(canonical), path));
    const library = posix.basename(folder);
    if (folder !== `assets/builtin/${library}/` || !Object.hasOwn(catalogues, library)) {
      throw new Error(`${source}: ${folder} is no built-in library whose kinds are drawn`);
    }
    const drawn = catalogue(catalogues[library], library, !!lines, `${toRoot}kinds/${library}`);
    return `<div class="dd-kinds">\n${drawn}\n</div>`;
  });
}
