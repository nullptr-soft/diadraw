// Writes a site that only redirects to the public one, for a Pages deploy from a copy of the
// repository that is not the public repository (pages.yml and publish-branch.mjs decide which).
//
//   node tools/pages/redirect.mjs --to <public address> --from-base <this site's base path>
//                                 --out <dir>
//
// Every page of the site, the app under app/ included, goes to the same path on the public site:
// index.html handles the root and 404.html, which Pages serves for any other path, the rest.

import { mkdirSync, writeFileSync } from 'node:fs';
import { join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';

/** The repository whose Pages serve the site; .github/workflows/pages.yml names it too. */
export const PUBLIC_REPOSITORY = 'nullptr-soft/diadraw';
/** Where that repository's Pages serve it. */
export const PUBLIC_SITE = 'https://nullptr-soft.github.io/diadraw/';

/** Whether `repository` (owner/name) is the public one, ignoring case as GitHub does. */
export function isPublicRepository(repository) {
  return repository.toLowerCase() === PUBLIC_REPOSITORY.toLowerCase();
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const { values } = parseArgs({
    options: {
      to: { type: 'string', default: PUBLIC_SITE },
      'from-base': { type: 'string', default: '/' },
      out: { type: 'string' },
    },
  });
  if (!values.out) {
    console.error(
      'Usage: node tools/pages/redirect.mjs --out <dir> [--to <url>] [--from-base <path>]',
    );
    process.exit(1);
  }
  writeRedirect({ to: values.to, fromBase: values['from-base'], out: values.out });
}

/**
 * Writes index.html, 404.html and .nojekyll to `out`: pages that send any path under `fromBase`
 * (this site's base path) to the same path under `to`.
 */
export function writeRedirect({ to: toAddress, fromBase: base, out }) {
  const to = new URL(toAddress);
  if (!to.pathname.endsWith('/')) {
    to.pathname += '/';
  }
  let fromBase = base;
  if (!fromBase.startsWith('/')) {
    fromBase = '/' + fromBase;
  }
  if (!fromBase.endsWith('/')) {
    fromBase += '/';
  }

  const escapeHtml = (s) =>
    s.replaceAll('&', '&amp;').replaceAll('"', '&quot;').replaceAll('<', '&lt;');
  const page = `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>DiaDraw has moved</title>
<meta name="robots" content="noindex">
<link rel="canonical" href="${escapeHtml(to.href)}">
<meta http-equiv="refresh" content="0; url=${escapeHtml(to.href)}">
<script>
  (function () {
    var to = ${JSON.stringify(to.href)};
    var base = ${JSON.stringify(fromBase)};
    var path = location.pathname;
    var rest = path.indexOf(base) === 0 ? path.slice(base.length) : path.replace(/^\\//, '');
    location.replace(to + rest + location.search + location.hash);
  })();
</script>
</head>
<body>
<p>DiaDraw lives at <a href="${escapeHtml(to.href)}">${escapeHtml(to.href)}</a>.</p>
</body>
</html>
`;

  mkdirSync(out, { recursive: true });
  writeFileSync(join(out, 'index.html'), page);
  writeFileSync(join(out, '404.html'), page);
  writeFileSync(join(out, '.nojekyll'), '');
  console.log(`Wrote a redirect to ${to.href} (from ${fromBase}) in ${out}`);
}
