/**
 * Runs the shared scenarios (src/apps/shell-tests) against an app and reports what passed.
 *
 *   npm run e2e -- --platform web [--url <served app>] [--headed] [--slow-mo <ms>]
 *                  [--results <dir>] [<scenario>…]
 *   npm run e2e -- --platform web-in-process [<scenario>…]
 *   npm run e2e -- --platform tauri-in-process [--app <diadraw-desktop>] [<scenario>…]
 *
 * `web` drives the web app with real input; `web-in-process` runs each script inside the app's
 * test build (`npm run build:e2e -w @diadraw/web`) with the interpreter the native apps use.
 * `tauri-in-process` runs each script inside the desktop app built on that test build, through
 * tauri-driver (Linux and Windows).
 *
 * Each scenario's log goes to <results>/<platform>/<name>.log, and where it differs from the
 * expected one, the difference to <name>.diff. The exit status is 1 when a scenario failed or
 * could not run, and 0 when every one that could run passed.
 */
import { mkdirSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import type { Adapter } from './adapter.ts';
import { runScenario, type ScenarioResult } from './runner.ts';
import { loadScenarios } from './script.ts';
import { TauriAdapter } from './tauri/adapter.ts';
import { WebAdapter } from './web/adapter.ts';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '../../../..');

const { values, positionals } = parseArgs({
  allowPositionals: true,
  options: {
    platform: { type: 'string', default: 'web' },
    url: { type: 'string' },
    dist: { type: 'string' },
    headed: { type: 'boolean', default: false },
    'slow-mo': { type: 'string' },
    chromium: { type: 'string' },
    app: { type: 'string' },
    driver: { type: 'string' },
    'native-driver': { type: 'string' },
    results: { type: 'string', default: join(root, 'src/apps/e2e/results') },
    scenarios: { type: 'string', default: join(root, 'src/apps/shell-tests') },
  },
});

/** The adapter for a platform named on the command line. Throws for a name there is none for. */
function adapterFor(platform: string): Adapter {
  if (platform === 'web' || platform === 'web-in-process') {
    const inProcess = platform === 'web-in-process';
    return new WebAdapter({
      dist: values.dist ?? join(root, inProcess ? 'src/apps/web/dist-e2e' : 'src/apps/web/dist'),
      inProcess,
      headed: values.headed,
      ...(values.url ? { url: values.url } : {}),
      ...(values['slow-mo'] ? { slowMo: Number(values['slow-mo']) } : {}),
      ...(values.chromium ? { executablePath: values.chromium } : {}),
    });
  }
  if (platform === 'tauri-in-process') {
    // The debug build that the README's steps make, on the web app's test build.
    const exe = process.platform === 'win32' ? 'diadraw-desktop.exe' : 'diadraw-desktop';
    return new TauriAdapter({
      app: values.app ?? join(root, 'src/apps/desktop/src-tauri/target/debug', exe),
      ...(values.driver ? { driver: values.driver } : {}),
      ...(values['native-driver'] ? { nativeDriver: values['native-driver'] } : {}),
    });
  }
  throw new Error(`no adapter for ${platform} yet (see docs/decisions)`);
}

const adapter = adapterFor(values.platform);
const scenarios = loadScenarios(values.scenarios, positionals);
const out = join(values.results, adapter.platform);
rmSync(out, { recursive: true, force: true });
mkdirSync(out, { recursive: true });

const results: ScenarioResult[] = [];
try {
  for (const scenario of scenarios) {
    const result = await runScenario(adapter, scenario);
    results.push(result);
    const note =
      result.outcome === 'not-runnable'
        ? `needs ${result.missing.join(', ')}`
        : result.outcome === 'error'
          ? result.error!.split('\n')[0]
          : `${result.seconds}s`;
    console.log(`${result.outcome.padEnd(12)} ${scenario.name.padEnd(24)} ${note}`);
    if (result.log) {
      writeFileSync(join(out, `${scenario.name}.log`), result.log);
    }
    if (result.diff) {
      writeFileSync(join(out, `${scenario.name}.diff`), result.diff);
    }
    if (result.error) {
      writeFileSync(join(out, `${scenario.name}.error`), result.error);
    }
  }
} finally {
  await adapter.close();
}

/** How many scenarios ended this way. */
const count = (outcome: ScenarioResult['outcome']) =>
  results.filter((r) => r.outcome === outcome).length;
console.log(
  `\n${adapter.platform}: ${count('pass')} passed, ${count('fail')} failed, ` +
    `${count('error')} could not run, ${count('not-runnable')} not runnable yet ` +
    `(of ${results.length}). Logs and differences: ${out}`,
);
process.exitCode = count('fail') + count('error') > 0 ? 1 : 0;
