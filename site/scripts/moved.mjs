// The addresses that pages of the site had before they moved (src/moved.txt), written into the
// built site after `astro build`: at each one, in every language, a page that sends the reader to
// the new address, and an index.md that names the new Markdown copy, for an AI agent that kept the
// old copy's address. GitHub Pages cannot send a redirect itself.

import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

/** An address in the list: a page's path under the site's base, without slashes at its ends. */
const ADDRESS = /^[a-z0-9-]+(?:\/[a-z0-9-]+)*$/;

/**
 * The list's lines as old address → new address. A line that is no pair of addresses, and an old
 * address that is there twice, stop the build.
 */
export function readMoved(text) {
  const moved = new Map();
  for (const [index, line] of text.split(/\r?\n/).entries()) {
    if (line.trim() === '' || line.startsWith('#')) {
      continue;
    }
    const [from, to, ...rest] = line.trim().split(/\s+/);
    if (!ADDRESS.test(from) || !ADDRESS.test(to ?? '') || rest.length > 0) {
      throw new Error(`moved: line ${index + 1} is not "<old address> <new address>": ${line}`);
    }
    if (moved.has(from)) {
      throw new Error(`moved: line ${index + 1} lists ${from} a second time`);
    }
    moved.set(from, to);
  }
  return moved;
}

/**
 * Stops the build when a line of the list leads to no page, or when an old address is a page
 * again, in any language, which the redirect would replace. `pages` holds the addresses of the
 * site's pages, `locales` the folders of the other languages, and `opened` the addresses that the
 * apps open: each has to be a page, or an old address of one.
 */
export function checkMoved(moved, pages, { locales = [], opened = [] } = {}) {
  const problems = [];
  for (const address of opened) {
    if (!pages.has(address) && !moved.has(address)) {
      problems.push(`the apps open ${address}, which is no page; add its line to the list`);
    }
  }
  for (const [from, to] of moved) {
    if (!pages.has(to)) {
      problems.push(`${from} leads to ${to}, which is no page`);
    }
    for (const old of [from, ...locales.map((code) => `${code}/${from}`)]) {
      if (pages.has(old)) {
        problems.push(`${old} is a page, so it cannot lead to ${to}`);
      }
    }
  }
  if (problems.length > 0) {
    throw new Error(`moved: src/moved.txt\n  ${problems.join('\n  ')}`);
  }
}

const escapeHtml = (text) =>
  text.replaceAll('&', '&amp;').replaceAll('"', '&quot;').replaceAll('<', '&lt;');

/**
 * The page at an old address. `path` is the new address from the server's root, `url` the whole
 * of it for search engines, when the site knows its host, and `lang` the new page's language. The
 * script keeps what follows the path, `#heading` above all, which a refresh would drop; the
 * refresh is for a browser without scripts, and in <noscript> so that it never overtakes the
 * script.
 */
export function movedPage(path, { url = path, lang = 'en' } = {}) {
  const href = escapeHtml(path);
  const address = escapeHtml(url);
  // No `<` in the script, which could end it.
  const target = JSON.stringify(path).replaceAll('<', '\\u003c');
  return `<!doctype html>
<html lang="${lang}">
<head>
<meta charset="utf-8">
<title>DiaDraw</title>
<link rel="canonical" href="${address}">
<script>location.replace(${target} + location.search + location.hash);</script>
<noscript><meta http-equiv="refresh" content="0; url=${href}"></noscript>
</head>
<body>
<p><a href="${href}">${address}</a></p>
</body>
</html>
`;
}

/**
 * The Astro integration. `list` is the file with the addresses, `locales` the folders of the other
 * languages, and `opened` the addresses that the apps open (`guide/`). It goes before the Content
 * Security Policy (scripts/csp.mjs), which has to allow the pages' script.
 */
export default function moved({ list, locales, opened = [] }) {
  let site;
  let base;
  let addresses;
  const bare = (address) => address.replace(/\/$/, '');
  return {
    name: 'diadraw-moved',
    hooks: {
      'astro:config:done': ({ config }) => {
        site = config.site;
        base = config.base.replace(/\/?$/, '/');
        addresses = readMoved(readFileSync(list, 'utf8'));
      },
      'astro:build:done': ({ dir, pages, logger }) => {
        const out = fileURLToPath(dir);
        checkMoved(addresses, new Set(pages.map(({ pathname }) => bare(pathname))), {
          locales,
          opened: opened.map(bare),
        });
        for (const locale of ['', ...locales]) {
          for (const [from, to] of addresses) {
            const path = `${base}${locale && `${locale}/`}${to}/`;
            const url = site ? new URL(path, site).href : path;
            const folder = join(out, locale, from);
            mkdirSync(folder, { recursive: true });
            writeFileSync(
              join(folder, 'index.html'),
              movedPage(path, { url, lang: locale || 'en' }),
            );
            writeFileSync(join(folder, 'index.md'), `This page has moved to <${url}index.md>.\n`);
          }
        }
        logger.info(`${addresses.size} old addresses lead to the new ones, in every language`);
      },
    },
  };
}
