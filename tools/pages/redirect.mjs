// Writes a site that only redirects to the public one, for a Pages deploy from a copy of the
// repository that is not the public repository (pages.yml decides which).
//
//   node tools/pages/redirect.mjs --to <public address> --from-base <this site's base path>
//                                 --out <dir>
//
// Every page of the site, the app under app/ included, goes to the same path on the public site:
// index.html handles the root and 404.html, which Pages serves for any other path, the rest.

import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { parseArgs } from 'node:util';

const { values } = parseArgs({
  options: {
    to: { type: 'string' },
    'from-base': { type: 'string', default: '/' },
    out: { type: 'string' },
  },
});

if (!values.to || !values.out) {
  console.error('Usage: node tools/pages/redirect.mjs --to <url> --from-base <path> --out <dir>');
  process.exit(1);
}

const to = new URL(values.to);
if (!to.pathname.endsWith('/')) to.pathname += '/';
let fromBase = values['from-base'];
if (!fromBase.startsWith('/')) fromBase = '/' + fromBase;
if (!fromBase.endsWith('/')) fromBase += '/';

const escape = (s) => s.replaceAll('&', '&amp;').replaceAll('"', '&quot;').replaceAll('<', '&lt;');
const page = `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>DiaDraw has moved</title>
<meta name="robots" content="noindex">
<link rel="canonical" href="${escape(to.href)}">
<meta http-equiv="refresh" content="0; url=${escape(to.href)}">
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
<p>DiaDraw lives at <a href="${escape(to.href)}">${escape(to.href)}</a>.</p>
</body>
</html>
`;

mkdirSync(values.out, { recursive: true });
writeFileSync(join(values.out, 'index.html'), page);
writeFileSync(join(values.out, '404.html'), page);
writeFileSync(join(values.out, '.nojekyll'), '');
console.log(`Wrote a redirect to ${to.href} (from ${fromBase}) in ${values.out}`);
