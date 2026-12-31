// Takes the pictures of the app that the guide shows, by driving the built web app in Chromium:
// each scene in scripts/screenshot-scenes.mjs opens the app on a document, does what a person
// would do to reach a state, and is saved as docs/guide/images/<name>.png. The pictures are
// committed, so a page shows them on GitHub and on the website, and the website's build does not
// depend on driving the app. Take them again when the app's look has changed.
//
//   npm run screenshots                  every scene
//   npm run screenshots -- add-shape     the scenes named
//   npm run screenshots -- --check       take none; say which pictures differ from the committed ones
//   npm run screenshots -- --chromium /path/to/chrome    another browser than Playwright's own
//
// Needs the web app built (src/apps/web/dist: `npm run build -w @diadraw/web` after the core, or
// the Pages build) and Playwright from the repository's own install (`npm ci` at the root, then
// `npx playwright install chromium` once). A picture is the same from run to run on one machine;
// fonts make it differ between systems, so --check is for the system that took the pictures.

import { existsSync, mkdirSync, readFileSync, statSync, writeFileSync } from 'node:fs';
import { join, normalize, sep } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import sharp from 'sharp';
// The share link's encoder in this folder, with its test (example-blocks.test.mjs).
import { shareToken } from './example-blocks.mjs';
import { scenes } from './screenshot-scenes.mjs';

const root = fileURLToPath(new URL('../..', import.meta.url));
const dist = join(root, 'src/apps/web/dist');
const images = join(root, 'docs/guide/images');

/** The size of the app's window, in CSS pixels, for a scene that names no `size` of its own. */
const VIEWPORT = { width: 1000, height: 620 };
/** Device pixels per CSS pixel: sharp on a high-density screen. */
const SCALE = 2;

/**
 * What would make two runs differ, or a picture go out of date for no reason: the version beside
 * the name and the text cursor's blink. The version takes no room either: its width is its
 * digits', and the menus after it would move with every release. Playwright applies the styles
 * while it takes the picture, inside shadow roots too, which is where the source pane and the
 * canvas are; a style added to the page would stop at them.
 */
const STILL = `
  .app-version { display: none !important; }
  .cm-cursor, .cm-cursorLayer { display: none !important; }
`;
/** `animations` ends every transition and animation, and stops the ones that never end. */
const SHOT = { type: 'png', style: STILL, animations: 'disabled', caret: 'hide' };

/**
 * The path the app was built to be served under: `/diadraw/app/` in a Pages build. An app built
 * for any folder (`./`, as the release's zip is) is served at `/`.
 */
function builtBase() {
  const index = join(dist, 'index.html');
  if (!existsSync(index)) {
    throw new Error(
      'screenshots: build the web app first (npm run build -w @diadraw/web); src/apps/web/dist is missing.',
    );
  }
  const base = /(?:src|href)="([^"]*?)assets\//.exec(readFileSync(index, 'utf8'))?.[1];
  return base?.startsWith('/') ? base : '/';
}

/** Serves the built app to the browser from the disk, at http://localhost under its base. */
async function serveFromDisk(context, base) {
  await context.route('**/*', (route) => {
    const url = new URL(route.request().url());
    if (url.origin !== 'http://localhost' || !url.pathname.startsWith(base)) {
      // Nothing comes from the network: a picture must not depend on what is out there.
      return route.abort();
    }
    const file = normalize(
      join(dist, decodeURIComponent(url.pathname.slice(base.length)) || 'index.html'),
    );
    if (!file.startsWith(dist + sep) || !existsSync(file) || !statSync(file).isFile()) {
      return route.fulfill({ status: 404, body: '' });
    }
    // Playwright reads the file and names its type from the extension (.wasm included).
    return route.fulfill({ path: file });
  });
}

/**
 * Draws a numbered disc over each control a scene's `labels` name, for a page that explains them
 * by number. The discs belong to the picture, not to the app: they lie over its page and take no
 * clicks.
 */
async function label(page, labels) {
  const discs = [];
  for (const [index, { on, x = 0.5, y = 0.5 }] of labels.entries()) {
    const box = await page.locator(on).first().boundingBox();
    if (!box) {
      throw new Error(`label ${index + 1} is on ${on}, which the picture does not show`);
    }
    const left = box.x + box.width * x;
    const top = box.y + box.height * y;
    const { width, height } = page.viewportSize();
    if (left < 0 || top < 0 || left > width || top > height) {
      throw new Error(`label ${index + 1} on ${on} is outside the window`);
    }
    discs.push({ number: index + 1, left, top });
  }
  await page.evaluate((placed) => {
    for (const { number, left, top } of placed) {
      const disc = document.createElement('div');
      disc.textContent = String(number);
      Object.assign(disc.style, {
        position: 'fixed',
        left: `${left}px`,
        top: `${top}px`,
        width: '32px',
        height: '32px',
        transform: 'translate(-50%, -50%)',
        borderRadius: '50%',
        background: '#b3261e',
        color: '#fff',
        font: '700 19px/32px Inter, sans-serif',
        textAlign: 'center',
        boxShadow: '0 0 0 2px #fff, 0 1px 6px rgb(0 0 0 / 40%)',
        pointerEvents: 'none',
        zIndex: '2147483647',
      });
      document.body.append(disc);
    }
  }, discs);
}

/** One scene's picture, as PNG bytes. */
async function take(browser, base, scene) {
  const context = await browser.newContext({
    viewport: scene.size ?? VIEWPORT,
    deviceScaleFactor: SCALE,
    colorScheme: 'light',
    reducedMotion: 'reduce',
    locale: 'en-US',
    timezoneId: 'UTC',
  });
  try {
    await serveFromDisk(context, base);
    // Each scene opens the app in a fresh browser, as a newcomer does, and the app offers a
    // newcomer the tour once, in a bar along the bottom. The pictures show the app as it is on
    // any later visit: here the tour has been offered already (the web app's tutorial-record.ts).
    await context.addInitScript(() => {
      if (localStorage.getItem('diadraw.onboarding') === null) {
        localStorage.setItem('diadraw.onboarding', '{"offered":true}');
      }
    });
    const page = await context.newPage();
    // A control a scene cannot find is a scene to fix, not one to wait half a minute for.
    page.setDefaultTimeout(10_000);
    const thrown = [];
    page.on('pageerror', (error) => thrown.push(String(error)));
    // A scene with no document is the app as it first opens, on its own Welcome document.
    const hash = scene.document === undefined ? '' : `#${await shareToken(scene.document)}`;
    try {
      await page.goto(`http://localhost${base}${hash}`);
      // The app has the document and has drawn it, as the end-to-end tests wait for it.
      await page.waitForFunction(
        (expected) => {
          const text = document.querySelector('dd-text')?.text;
          return (
            (expected === null ? !!text : text === expected) &&
            !!document.querySelector('dd-canvas')?.shadowRoot?.querySelector('svg')
          );
        },
        scene.document ?? null,
        { timeout: 30_000 },
      );
      // A control by its automation id (tools/automation/ids.json): the `id` attribute, which
      // Playwright was told below is this app's test id.
      await scene.steps?.({ page, control: (id) => page.getByTestId(id).first() });
      if (scene.labels) {
        await label(page, scene.labels);
      }
      await page.evaluate(() => document.fonts.ready);
      // Two frames, so what the last step changed is drawn.
      await page.evaluate(
        () => new Promise((done) => requestAnimationFrame(() => requestAnimationFrame(done))),
      );
      // The app's messages over the canvas: a picture of a mistake would teach it. They are drawn
      // with the diagram, before the text pane has marked and counted the errors.
      const message = page.locator('.messages .error').first();
      if (await message.count()) {
        throw new Error(`the app shows an error: ${(await message.textContent())?.trim()}`);
      }
    } catch (error) {
      // What the app threw is the likely cause of a wait that ran out: say it with the error.
      const cause = thrown.length ? `; the app threw: ${thrown.join('; ')}` : '';
      throw new Error(`${error instanceof Error ? error.message : error}${cause}`);
    }
    if (thrown.length) {
      throw new Error(`the app threw: ${thrown.join('; ')}`);
    }
    const picture = scene.clip
      ? await page.locator(scene.clip).first().screenshot(SHOT)
      : await page.screenshot(SHOT);
    // The app's few flat colours fit a palette of 256, at about a third of the size in the
    // repository. No dithering: it would speckle the flat areas.
    return await sharp(picture)
      .png({ palette: true, colours: 256, effort: 10, dither: 0 })
      .toBuffer();
  } finally {
    await context.close();
  }
}

let values;
let positionals;
try {
  ({ values, positionals } = parseArgs({
    options: { check: { type: 'boolean' }, chromium: { type: 'string' } },
    allowPositionals: true,
  }));
} catch (error) {
  console.error(`screenshots: ${error.message}`);
  console.error('usage: npm run screenshots -- [<scene>…] [--check] [--chromium <path>]');
  process.exit(1);
}
const unknown = positionals.filter((name) => !scenes.some((scene) => scene.name === name));
if (unknown.length) {
  console.error(
    `screenshots: no scene named ${unknown.join(', ')} (there are: ${scenes.map((s) => s.name).join(', ')})`,
  );
  process.exit(1);
}
const wanted = positionals.length ? scenes.filter((s) => positionals.includes(s.name)) : scenes;

let chromium;
try {
  let selectors;
  ({ chromium, selectors } = await import('playwright'));
  // The app's controls carry their automation ids as plain `id`s.
  selectors.setTestIdAttribute('id');
} catch {
  console.error('screenshots: Playwright is not installed; run `npm ci` at the repository root.');
  process.exit(1);
}
const base = builtBase();
const browser = await chromium.launch(values.chromium ? { executablePath: values.chromium } : {});
let failed = false;
try {
  mkdirSync(images, { recursive: true });
  for (const scene of wanted) {
    const file = join(images, `${scene.name}.png`);
    let picture;
    try {
      picture = await take(browser, base, scene);
    } catch (error) {
      failed = true;
      console.error(
        `screenshots: ${scene.name}: ${error instanceof Error ? error.message : error}`,
      );
      continue;
    }
    const same = existsSync(file) && readFileSync(file).equals(picture);
    if (values.check) {
      failed ||= !same;
      console.log(`${same ? 'same   ' : 'differs'}  docs/guide/images/${scene.name}.png`);
    } else {
      if (!same) {
        writeFileSync(file, picture);
      }
      console.log(
        `${same ? 'same ' : 'wrote'}  docs/guide/images/${scene.name}.png  (${Math.round(picture.length / 1024)} KB)`,
      );
    }
  }
} finally {
  await browser.close();
}
process.exit(failed ? 1 : 0);
