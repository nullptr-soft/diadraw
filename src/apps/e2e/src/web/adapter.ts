/**
 * Drives the web app in Chromium through Playwright with real input: mouse moves, presses and
 * drags, key presses and typing, as a person would. It finds what to act on by the shared
 * automation ids (tools/automation/ids.json) and the canvas's accessible items (`item.<id>`, a
 * treeitem per element and line), and reads back what the page shows.
 *
 * Every scenario gets a fresh browser context (no drafts, no settings) and opens the app on a
 * share link that holds the scenario's document.
 */
import { deflateRawSync } from 'node:zlib';
import type { Browser, BrowserContext, Dialog, Locator, Page } from 'playwright';
import type { Adapter, Session, StepResult } from '../adapter.ts';
import { commandOf, fieldValue, restOf, type Step } from '../script.ts';
import { serve, type StaticServer } from './server.ts';

/** A point on the page, in CSS pixels. */
interface Point {
  x: number;
  y: number;
}

export interface WebOptions {
  /** The built app to serve (src/apps/web/dist), unless `url` is given. */
  readonly dist?: string;
  /** An app already served (a dev server, the GitHub Pages site). */
  readonly url?: string;
  /** Shows the browser window. */
  readonly headed?: boolean;
  /** Waits this long after every step, to watch a headed run. */
  readonly slowMo?: number;
  /** A Chromium other than Playwright's own. */
  readonly executablePath?: string;
  /**
   * Runs each script inside the page instead, with the interpreter the native apps use (the
   * app's test build, `npm run build:e2e -w @diadraw/web`, has it): the web's in-process run.
   */
  readonly inProcess?: boolean;
}

/** `share.ts`'s link format: `v1:` and the text, deflated and base64url-encoded. */
export function shareHash(text: string): string {
  return 'v1:' + deflateRawSync(Buffer.from(text, 'utf8')).toString('base64url');
}

/** An attribute selector for an id, which may hold `.`, `>` and `:`. */
const byId = (id: string) => `[id="${id.replaceAll('\\', '\\\\').replaceAll('"', '\\"')}"]`;

/** The web app's `data-field` names are camelCase; the scripts and automation ids use kebab-case. */
const kebab = (key: string) => key.replace(/[A-Z]/g, (c) => '-' + c.toLowerCase());

/** The first move of a drag, in pixels: past the canvas's drag threshold (4), well inside the box. */
const START_STEP = 6;

/** The modifier that adds to a selection and starts shortcuts: ⌘ on a Mac, Ctrl elsewhere. */
const MOD = 'ControlOrMeta';

const COMMANDS = [
  'view',
  'select',
  'resize',
  'fit',
  'drag',
  'connect',
  'reconnect',
  'rename',
  'relabel',
  'add-select',
  'band',
  'select-all',
  'delete-selection',
  'selection',
  'delete',
  'set',
  'enter',
  'invalid',
  'notation',
  'styles',
  'look',
  'grid',
  'add',
  'add-port',
  'remove-from-view',
  'connectors',
  'draw-line',
  'open-inside',
  'new-view',
  'new-sequence-diagram',
  'rename-at',
  'rename-selected',
  'rename-view',
  'remove-view',
  'clear-canvas',
  'indent',
  'wrap',
  'group-statements',
  'format',
  'fold',
  'folds',
  'steps',
  'add-step',
  'select-step',
  'edit-step',
  'step-up',
  'step-down',
  'remove-step',
  'click-step',
  'drag-step',
  'draw-message',
  'message-end',
  'views',
  'text-pane',
  'properties-panel',
  'panels',
  'undo',
  'redo',
  'type',
  'caret',
] as const;

export class WebAdapter implements Adapter {
  readonly platform: string;
  /** In process, every command goes to the interpreter, which fails a step it does not know. */
  readonly commands: ReadonlySet<string>;
  readonly #options: WebOptions;
  #browser: Browser | undefined;
  #server: StaticServer | undefined;

  constructor(options: WebOptions) {
    this.#options = options;
    this.platform = options.inProcess ? 'web-in-process' : 'web';
    this.commands = options.inProcess
      ? ({ has: () => true } as unknown as ReadonlySet<string>)
      : new Set(COMMANDS);
  }

  async #start(): Promise<{ browser: Browser; url: string }> {
    if (!this.#browser) {
      const { chromium } = await import('playwright');
      this.#browser = await chromium.launch({
        headless: !this.#options.headed,
        ...(this.#options.executablePath ? { executablePath: this.#options.executablePath } : {}),
      });
    }
    let url = this.#options.url;
    if (url === undefined) {
      this.#server ??= await serve(this.#options.dist!);
      url = this.#server.url;
    }
    return { browser: this.#browser, url };
  }

  async open(document: string): Promise<Session> {
    const { browser, url } = await this.#start();
    // Wide enough for the toolbar, the text pane, the canvas and the properties panel side by side.
    const context = await browser.newContext({ viewport: { width: 1600, height: 1000 } });
    const page = await context.newPage();
    const session = this.#options.inProcess
      ? new InProcessSession(context, page)
      : new WebSession(context, page, this.#options.slowMo ?? 0);
    await session.load(url, document);
    return session;
  }

  async close(): Promise<void> {
    await this.#browser?.close();
    await this.#server?.close();
    this.#browser = undefined;
    this.#server = undefined;
  }
}

/** Opens the app on a share link holding `source`, and waits until it shows it. */
async function openOn(page: Page, url: string, source: string): Promise<void> {
  // Shared scripts specify their own grid step and begin with guides off.
  await page.addInitScript(() => {
    localStorage.setItem('diadraw.grid.show', 'false');
    localStorage.setItem('diadraw.guides.snap', 'false');
  });
  await page.goto(`${url}#${shareHash(source)}`);
  await page.waitForFunction(
    (expected) => {
      const text = (document.querySelector('dd-text') as unknown as { text?: string } | null)?.text;
      return (
        text === expected && !!document.querySelector('dd-canvas')?.shadowRoot?.querySelector('svg')
      );
    },
    source,
    { timeout: 30_000 },
  );
}

/** The app's test build running a whole script in the page (src/apps/web/src/script-shell.ts). */
class InProcessSession implements Session {
  readonly #context: BrowserContext;
  readonly #page: Page;
  /** Errors the page threw, reported with the run. */
  readonly #errors: string[] = [];

  constructor(context: BrowserContext, page: Page) {
    this.#context = context;
    this.#page = page;
    page.on('pageerror', (error) => this.#errors.push(error.message));
  }

  async load(url: string, source: string): Promise<void> {
    await openOn(this.#page, url, source);
    await this.#page.waitForFunction(() => 'diadrawRunScript' in window, undefined, {
      timeout: 10_000,
    });
  }

  async runScript(script: string): Promise<string> {
    const log = await this.#page.evaluate(
      (s) =>
        (
          window as unknown as { diadrawRunScript: (s: string) => Promise<string> }
        ).diadrawRunScript(s),
      script,
    );
    if (this.#errors.length) {
      throw new Error(`the page threw: ${this.#errors.join('; ')}`);
    }
    return log;
  }

  run(): Promise<StepResult> {
    return Promise.reject(new Error('an in-process session runs whole scripts (runScript)'));
  }

  text(): Promise<string> {
    return this.#page.evaluate(
      () => (document.querySelector('dd-text') as unknown as { text: string }).text,
    );
  }

  async status(): Promise<string> {
    return '';
  }

  async close(): Promise<void> {
    await this.#context.close();
  }
}

class WebSession implements Session {
  readonly #context: BrowserContext;
  readonly #page: Page;
  readonly #slowMo: number;
  /** What the next prompt is answered with; `null` takes what it suggests. */
  readonly #answers: (string | null)[] = [];
  /** The last message the status bar showed since the text last changed. */
  #message = '';
  /** Whether the last step typed into a field without committing it. */
  #typing = false;
  /** Errors the page threw, reported with the step that caused them. */
  readonly #errors: string[] = [];

  constructor(context: BrowserContext, page: Page, slowMo: number) {
    this.#context = context;
    this.#page = page;
    this.#slowMo = slowMo;
    page.on('dialog', (dialog) => void this.#answer(dialog));
    page.on('pageerror', (error) => this.#errors.push(error.message));
  }

  async #answer(dialog: Dialog): Promise<void> {
    if (dialog.type() !== 'prompt') {
      return dialog.accept();
    }
    const answer = this.#answers.shift();
    if (answer === undefined) {
      return dialog.dismiss();
    }
    return dialog.accept(answer ?? dialog.defaultValue());
  }

  async load(url: string, source: string): Promise<void> {
    const page = this.#page;
    // Notes each message the status bar shows, as it shows it (the web app clears it 2.5 s later).
    await page.addInitScript(() => {
      const w = window as unknown as { ddFlashed: string };
      let shown = '';
      w.ddFlashed = '';
      new MutationObserver(() => {
        const text = document.getElementById('status')?.textContent?.trim() ?? '';
        if (text && text !== shown) {
          w.ddFlashed = text;
        }
        shown = text;
      }).observe(document, { subtree: true, childList: true, characterData: true });
    });
    await openOn(page, url, source);
    await this.#settle();
  }

  async close(): Promise<void> {
    await this.#context.close();
  }

  async text(): Promise<string> {
    return this.#page.evaluate(
      () => (document.querySelector('dd-text') as unknown as { text: string }).text,
    );
  }

  /**
   * The native status bar's line: the last message since the text last changed, else what the
   * diagnostics say (`1 error, first on line …`), else nothing. The web app shows a message
   * for 2.5 s and the diagnostics above the canvas, so the session keeps the message (#message).
   */
  async status(): Promise<string> {
    if (this.#message) {
      return this.#message;
    }
    const diagnostics = this.#page.locator('dd-app p.error[role="alert"]');
    if ((await diagnostics.count()) === 0) {
      return '';
    }
    return ((await diagnostics.first().textContent()) ?? '').replace(/\s+/g, ' ').trim();
  }

  async run(step: Step): Promise<StepResult> {
    this.#errors.length = 0;
    // `enter` types into a field without committing it, and the native shells never commit it.
    // Here leaving the field commits it, as it does for a person. What the app refuses (outlined
    // as invalid) stays typed when it is left, as the native shells keep it; anything else the
    // next step but `invalid` first abandons with Escape, which puts the fields back.
    if (this.#typing && commandOf(step) !== 'invalid') {
      const refused = await this.#page.evaluate(
        () => document.activeElement?.getAttribute('aria-invalid') === 'true',
      );
      if (!refused) {
        await this.#page.keyboard.press('Escape');
        await this.#settle();
      }
    }
    this.#typing = commandOf(step) === 'enter' || (this.#typing && commandOf(step) === 'invalid');
    const before = await this.text();
    await this.#page.evaluate(() => ((window as unknown as { ddFlashed: string }).ddFlashed = ''));
    const result = await this.#perform(step);
    await this.#settle();
    // A change clears the message, as the native apps show the diagnostics again after one; a
    // message the step showed replaces it.
    const flashed = await this.#page.evaluate(
      () => (window as unknown as { ddFlashed: string }).ddFlashed,
    );
    if (flashed) {
      this.#message = flashed;
    } else if ((await this.text()) !== before) {
      this.#message = '';
    }
    if (this.#errors.length) {
      throw new Error(`the page threw: ${this.#errors.join('; ')}`);
    }
    return typeof result === 'boolean' ? { ok: result } : result;
  }

  /** Waits for the app to draw what the last step changed (it renders 60 ms after an edit). */
  async #settle(): Promise<void> {
    await this.#page.evaluate(
      () =>
        new Promise<void>((resolve) =>
          requestAnimationFrame(() => requestAnimationFrame(() => setTimeout(resolve, 150))),
        ),
    );
    if (this.#slowMo) {
      await this.#page.waitForTimeout(this.#slowMo);
    }
  }

  async #perform(step: Step): Promise<boolean | StepResult> {
    const w = step.words;
    const page = this.#page;
    const number = (i: number) => Number(w[i]);
    switch (commandOf(step)) {
      case 'view': {
        if (w.length < 2) {
          return false;
        }
        // With one view the picker is off: there is nothing to choose.
        const shown = await page.locator(byId('views')).getAttribute('data-value');
        return shown === w[1] || this.#choose(byId('views'), w[1]!);
      }
      case 'select': {
        if (w.length < 2) {
          return false;
        }
        const at = (await this.#center(w[1]!)) ?? (await this.#labelPoint(w[1]!));
        if (!at) {
          return false;
        }
        await page.mouse.click(at.x, at.y);
        return true;
      }
      case 'add-select': {
        if (w.length < 2) {
          return false;
        }
        const at = (await this.#center(w[1]!)) ?? (await this.#labelPoint(w[1]!));
        if (!at) {
          return false;
        }
        await page.keyboard.down(MOD);
        await page.mouse.click(at.x, at.y);
        await page.keyboard.up(MOD);
        return true;
      }
      case 'resize': {
        if (w.length < 4 || !(await this.#clickItem(w[1]!))) {
          return false;
        }
        const corner = await this.#handle(byId('corner.2'));
        if (!corner) {
          return false;
        }
        const scale = await this.#scale();
        await this.#drag(corner, {
          x: corner.x + number(2) * scale,
          y: corner.y + number(3) * scale,
        });
        return true;
      }
      case 'fit': {
        if (w.length < 2 || !(await this.#clickItem(w[1]!))) {
          return false;
        }
        const corner = await this.#handle(byId('corner.0'));
        if (!corner) {
          return false;
        }
        await page.mouse.dblclick(corner.x, corner.y);
        return true;
      }
      case 'drag': {
        if (w.length < 4) {
          return false;
        }
        const from = await this.#center(w[1]!);
        if (!from) {
          return false;
        }
        const scale = await this.#scale();
        // A fifth word (`option`) holds Alt, which places the element by its neighbours.
        await this.#drag(
          from,
          { x: from.x + number(2) * scale, y: from.y + number(3) * scale },
          w.length > 4 ? ['Alt'] : [],
        );
        return true;
      }
      case 'connect': {
        if (w.length < 3 || !(await this.#clickItem(w[1]!))) {
          return false;
        }
        const handle = await this.#handle(byId('connect-handle'));
        const to = await this.#center(w[2]!);
        if (!handle || !to) {
          return false;
        }
        await this.#drag(handle, to);
        return true;
      }
      case 'reconnect': {
        if (w.length < 4 || (w[2] !== 'source' && w[2] !== 'target')) {
          return false;
        }
        const line = await this.#labelPoint(w[1]!);
        if (!line) {
          return false;
        }
        await page.mouse.click(line.x, line.y);
        const end = await this.#handle(byId(`${w[2]}-end`));
        const to = await this.#center(w[3]!);
        if (!end || !to) {
          return false;
        }
        await this.#drag(end, to);
        return true;
      }
      case 'rename':
      case 'relabel': {
        if (w.length < 2) {
          return false;
        }
        const node = commandOf(step) === 'rename';
        const at = node ? await this.#center(w[1]!) : await this.#labelPoint(w[1]!);
        if (!at) {
          return false;
        }
        await page.mouse.dblclick(at.x, at.y);
        const editor = page.locator('dd-canvas .inline-edit');
        if (!(await this.#appears(editor))) {
          return false;
        }
        await page.keyboard.press(`${MOD}+A`);
        await this.#typeOrClear(restOf(step, 2));
        await page.keyboard.press('Enter');
        return true;
      }
      case 'band': {
        if (w.length < 5) {
          return false;
        }
        const a = await this.#toScreen(number(1), number(2));
        const b = await this.#toScreen(number(3), number(4));
        await this.#drag(a, b, w.length > 5 ? ['Shift'] : []);
        return true;
      }
      case 'select-all':
        await this.#focusCanvas();
        await page.keyboard.press(`${MOD}+A`);
        return true;
      case 'delete-selection':
        await this.#focusCanvas();
        await page.keyboard.press('Delete');
        return true;
      case 'delete':
        if (w.length < 2 || !(await this.#clickItem(w[1]!))) {
          return false;
        }
        await this.#focusCanvas();
        await page.keyboard.press('Delete');
        return true;
      case 'selection':
        return {
          ok: true,
          observed: `selected:${(await this.#selection()).map((id) => ' ' + id).join('')}\n`,
        };
      case 'set':
        return w.length > 1 && this.#setField(w[1]!, fieldValue(step, 2), true);
      case 'enter':
        return w.length > 1 && this.#setField(w[1]!, restOf(step, 2), false);
      case 'invalid':
        return { ok: true, observed: await this.#invalid() };
      case 'notation':
        await this.#clearSelection();
        return this.#setField('view-notation', restOf(step, 1), true);
      case 'styles':
        await this.#clearSelection();
        return true;
      case 'grid':
        return w.length > 1 && this.#grid(number(1));
      case 'add':
        return w.length > 1 && this.#add(w[1]!);
      case 'look':
        // The properties panel's swatch of a predefined style.
        return w.length > 1 && this.#changesText(() => this.#click(byId(`look.${w[1]!}`)));
      case 'add-port': {
        if (w.length < 2 || !(await this.#clickItem(w[1]!))) {
          return false;
        }
        return this.#changesText(() => this.#click(byId('action.add-port')));
      }
      case 'remove-from-view':
        if (w.length < 2 || !(await this.#clickItem(w[1]!))) {
          return false;
        }
        return this.#changesText(() => this.#click(byId('action.remove-from-view')));
      case 'connectors':
      case 'draw-line': {
        if (w.length < 2) {
          return false;
        }
        const at = await this.#labelPoint(w[1]!);
        if (!at) {
          return false;
        }
        await page.mouse.click(at.x, at.y);
        // Draw as Connectors asks for the label (suggesting a free one); none draws a line.
        this.#answers.push(
          commandOf(step) === 'draw-line' ? '' : w.length > 2 ? restOf(step, 2) : null,
        );
        return this.#changesText(() => this.#click(byId('action.draw-connectors')));
      }
      case 'open-inside':
        if (w.length < 2 || !(await this.#clickItem(w[1]!))) {
          return false;
        }
        return this.#click(byId('action.open-inside'));
      case 'new-view':
      case 'rename-view':
        if (w.length < 2) {
          return false;
        }
        return this.#manageView(commandOf(step) === 'new-view' ? 'new' : 'rename', w[1]!);
      case 'new-sequence-diagram':
        if (w.length < 2) {
          return false;
        }
        return (
          (await this.#click('[data-menu-for="diagram-views"] [data-value="scenario"]')) &&
          this.#submitDialog(w[1]!)
        );
      case 'remove-view':
        return this.#manageView('remove');
      case 'clear-canvas':
        return this.#click(byId('action.clear-canvas'), true);
      case 'rename-at':
      case 'rename-selected': {
        if (w.length < 2) {
          return false;
        }
        // Rename Element (F2): in the text on the name at the cursor, on the canvas on the one
        // selected element. It asks for the new name, or says why it cannot.
        if (commandOf(step) === 'rename-selected') {
          await this.#focusCanvas();
        } else {
          await page.locator(byId('text-pane')).focus();
        }
        await page.keyboard.press('F2');
        await this.#settle();
        return this.#submitDialog(restOf(step, 1));
      }
      case 'indent':
        return w.length > 1 && this.#choose(byId('indent-size'), w[1]!);
      case 'wrap':
        return w.length > 1 && this.#choose(byId('wrap-properties'), w[1]!);
      case 'group-statements': {
        if (w.length < 2 || (w[1] !== 'true' && w[1] !== 'false')) {
          return false;
        }
        const box = await this.#reveal(byId('group-statements'));
        if (!box) {
          return false;
        }
        await box.setChecked(w[1] === 'true');
        return true;
      }
      case 'format':
        return this.#click(byId('action.format'), true);
      case 'fold':
        return w.length > 1 && this.#fold(number(1));
      case 'folds': {
        const markers = await this.#folds();
        return {
          ok: true,
          observed: `folds:${markers.map((m) => ` ${m.line}${m.folded ? '*' : ''}`).join('')}\n`,
        };
      }
      case 'click-step': {
        const at = await this.#sequencePoint('step', number(1));
        if (!at) {
          return false;
        }
        await page.mouse.click(at.x, at.y);
        return true;
      }
      case 'drag-step': {
        const from = await this.#sequencePoint('step', number(1));
        const gap = await this.#sequencePoint('lifeline', number(2), '');
        if (!from || !gap) {
          return false;
        }
        await this.#drag(from, { x: from.x, y: gap.y });
        return true;
      }
      case 'draw-message': {
        if (w.length < 4) {
          return false;
        }
        const from = await this.#sequencePoint('lifeline', number(3), w[1]!);
        const to = await this.#sequencePoint('lifeline', number(3), w[2]!);
        if (!from || !to) {
          return false;
        }
        await this.#drag(from, to);
        return true;
      }
      case 'message-end': {
        if (w.length < 4 || (w[2] !== 'source' && w[2] !== 'target')) {
          return false;
        }
        const message = await this.#sequencePoint('step', number(1));
        if (!message) {
          return false;
        }
        await page.mouse.click(message.x, message.y);
        const end = await this.#sequencePoint(w[2], 0);
        const to = await this.#sequencePoint('lifeline', 0, w[3]!);
        if (!end || !to) {
          return false;
        }
        await this.#drag(end, { x: to.x, y: end.y });
        return true;
      }
      case 'steps':
        return { ok: true, observed: await this.#steps() };
      case 'add-step':
        return w.length > 1 && this.#choose(byId('steps-add'), restOf(step, 1), true);
      case 'select-step': {
        const row = await this.#stepRow(number(1));
        if (!row) {
          return false;
        }
        await row.click();
        return true;
      }
      case 'edit-step': {
        if (w.length < 3) {
          return false;
        }
        const row = await this.#stepRow(number(1));
        if (!row) {
          return false;
        }
        await row.click();
        await page.keyboard.press(`${MOD}+A`);
        await this.#typeOrClear(restOf(step, 2));
        await page.keyboard.press('Enter');
        return true;
      }
      case 'step-up':
        return this.#click(byId('steps-up'));
      case 'step-down':
        return this.#click(byId('steps-down'));
      case 'remove-step':
        return this.#click(byId('steps-remove'));
      case 'views':
        return { ok: true, observed: await this.#views() };
      case 'text-pane':
        return this.#click(
          `.workspace [data-value="${(await page.locator('dd-text').isVisible()) ? 'Canvas' : 'Split'}"]`,
        );
      case 'properties-panel':
        return this.#click(byId('action.properties-panel'));
      case 'panels':
        return { ok: true, observed: await this.#panels() };
      case 'undo':
        return this.#click(byId('action.undo'), true);
      case 'redo':
        return this.#click(byId('action.redo'), true);
      case 'type': {
        if (w.length < 2) {
          return false;
        }
        // Types a line at the end of the text.
        await page.locator(byId('text-pane')).click();
        await page.keyboard.press(`${MOD}+End`);
        await page.keyboard.type(restOf(step, 1));
        await page.keyboard.press('Enter');
        return true;
      }
      case 'caret': {
        if (w.length < 3) {
          return false;
        }
        // Puts the cursor on line w[1], column w[2] (both from 1) with the keyboard.
        await page.locator(byId('text-pane')).click();
        await page.keyboard.press(`${MOD}+Home`);
        for (let i = 1; i < number(1); i++) {
          await page.keyboard.press('ArrowDown');
        }
        for (let i = 1; i < number(2); i++) {
          await page.keyboard.press('ArrowRight');
        }
        return true;
      }
      default:
        return false;
    }
  }

  // ── Finding things ──

  /** Waits a moment for `locator` to show; whether it did. */
  async #appears(locator: Locator, timeout = 2000): Promise<boolean> {
    try {
      await locator.first().waitFor({ state: 'visible', timeout });
      return true;
    } catch {
      return false;
    }
  }

  /** The middle of a visible control or handle, if it shows. */
  async #handle(selector: string): Promise<Point | undefined> {
    const handle = this.#page.locator(selector).first();
    if (!(await this.#appears(handle))) {
      return undefined;
    }
    const box = await handle.boundingBox();
    return box ? { x: box.x + box.width / 2, y: box.y + box.height / 2 } : undefined;
  }

  /**
   * Opens the menu that holds `selector` when it is closed (and the menu that holds that menu's
   * opener, for a submenu), as a person opens View to reach its commands.
   */
  async #reveal(selector: string): Promise<Locator | undefined> {
    const control = this.#page.locator(selector).first();
    if ((await control.count()) === 0) {
      return undefined;
    }
    if (await control.isVisible()) {
      return control;
    }
    // A field in a folded section of the properties: open the section, as a person would.
    const folded = await control.evaluate((e) => {
      let opened = false;
      for (
        let d = e.closest('details:not([open])');
        d;
        d = d.parentElement?.closest('details:not([open])') ?? null
      ) {
        d.querySelector<HTMLElement>(':scope > summary')?.click();
        opened = true;
      }
      return opened;
    });
    if (folded && (await control.isVisible())) {
      return control;
    }
    const menu = await control.evaluate((e) =>
      e.closest('[data-menu-for]')?.getAttribute('data-menu-for'),
    );
    if (menu) {
      const opener = await this.#reveal(`[data-menu="${menu}"]`);
      if (opener && (await opener.isEnabled())) {
        await opener.click();
      }
    }
    return (await control.isVisible()) ? control : undefined;
  }

  /** Closes a menu left open by a command that did not run. */
  async #closeMenus(): Promise<void> {
    // Escape closes the innermost menu: once per open menu, a submenu and the menu it is in.
    for (let i = 0; i < 4 && (await this.#page.locator('.menu.open').count()); i++) {
      await this.#page.keyboard.press('Escape');
    }
  }

  /**
   * Clicks a control (bringing its tab to the front); false when it is missing or disabled. A
   * menu command the native shells run whether or not it has something to do (Undo with nothing
   * to undo) is `idle` here: its control being off is not a failure.
   */
  async #click(selector: string, idle = false): Promise<boolean> {
    const control = await this.#reveal(selector);
    if (!control) {
      return false;
    }
    if (!(await control.isEnabled())) {
      await this.#closeMenus();
      return idle;
    }
    await control.click();
    return true;
  }

  /**
   * Picks an entry of a pop-up by its value, or by its label; false when it has none such (or,
   * unless `idle` as for #click, when it is off).
   */
  async #choose(selector: string, choice: string, byLabel = false, idle = false): Promise<boolean> {
    const select = await this.#reveal(selector);
    if (!select) {
      return false;
    }
    if (!(await select.isEnabled())) {
      return idle;
    }
    // A picker that is a button opens a menu of choices: the items with its `data-choice` action.
    if ((await select.evaluate((e) => e.tagName)) !== 'SELECT') {
      const menu = await select.getAttribute('data-menu');
      const action = await select.getAttribute('data-choice');
      const items = this.#page.locator(`[data-menu-for="${menu}"] [data-action="${action}"]`);
      const all = await items.evaluateAll((list) =>
        list.map((b) => ({
          value: (b as HTMLElement).dataset.value ?? '',
          label: b.textContent?.trim() ?? '',
          disabled: (b as HTMLButtonElement).disabled,
        })),
      );
      const at = all.findIndex((o) => (byLabel ? o.label === choice : o.value === choice));
      if (at < 0) {
        return false;
      }
      if (all[at]!.disabled) {
        return idle;
      }
      if ((await select.getAttribute('aria-expanded')) !== 'true') {
        await select.click();
      }
      await items.nth(at).click();
      return true;
    }
    const options = await select.evaluate((s) =>
      [...(s as HTMLSelectElement).options].map((o) => ({
        value: o.value,
        label: o.label,
        disabled: o.disabled,
      })),
    );
    const option = options.find((o) => (byLabel ? o.label === choice : o.value === choice));
    if (!option) {
      return false;
    }
    if (option.disabled) {
      return idle;
    }
    await select.selectOption(option.value);
    return true;
  }

  /**
   * The middle of an element on the canvas, scrolled into sight first; undefined when the canvas
   * shows no element with that id (a line's id finds nothing here: see `#labelPoint`).
   */
  async #center(id: string): Promise<Point | undefined> {
    const item = this.#page.locator(`dd-canvas ${byId(`item.${id}`)}.dd-node`).first();
    if ((await item.count()) === 0) {
      return undefined;
    }
    await item.scrollIntoViewIfNeeded();
    // A container's middle may be under one of its children: a person clicks the point nearest
    // the middle where the element itself shows.
    return item.evaluate((g) => {
      const box = g.getBoundingClientRect();
      const middle = { x: box.x + box.width / 2, y: box.y + box.height / 2 };
      const root = g.getRootNode() as ShadowRoot;
      const own = (x: number, y: number) => root.elementFromPoint(x, y)?.closest('.dd-node') === g;
      const candidates: { x: number; y: number; d: number }[] = [];
      for (let x = box.left + 2; x < box.right - 1; x += 4) {
        for (let y = box.top + 2; y < box.bottom - 1; y += 4) {
          candidates.push({ x, y, d: Math.hypot(x - middle.x, y - middle.y) });
        }
      }
      candidates.sort((a, b) => a.d - b.d);
      if (own(middle.x, middle.y)) {
        return middle;
      }
      const found = candidates.find((c) => own(c.x, c.y));
      return found ? { x: found.x, y: found.y } : middle;
    });
  }

  /** Where a line's label sits, or its middle when it has none. */
  async #labelPoint(id: string): Promise<Point | undefined> {
    const item = this.#page.locator(`dd-canvas ${byId(`item.${id}`)}.dd-edge`).first();
    if ((await item.count()) === 0) {
      return undefined;
    }
    await item.scrollIntoViewIfNeeded();
    return item.evaluate((g) => {
      const label = g.querySelector('rect');
      if (label) {
        const r = label.getBoundingClientRect();
        return { x: r.x + r.width / 2, y: r.y + r.height / 2 };
      }
      const path = g.querySelector('path') as SVGPathElement | null;
      const ctm = path?.getScreenCTM();
      if (!path || !ctm) {
        return undefined;
      }
      const p = path.getPointAtLength(path.getTotalLength() / 2).matrixTransform(ctm);
      return { x: p.x, y: p.y };
    });
  }

  /**
   * Where a sequence view's canvas draws a part, on the page: line `n` of the scenario (`step`),
   * `element`'s lifeline at gap `n` ('' for the first lifeline), or an end of the selected message.
   */
  async #sequencePoint(
    what: 'step' | 'lifeline' | 'source' | 'target',
    n: number,
    element = '',
  ): Promise<Point | undefined> {
    const p = await this.#page
      .locator('dd-canvas')
      .first()
      .evaluate(
        (canvas, [what, n, element]) => {
          type At = { x: number; y: number } | undefined;

          const c = canvas as unknown as {
            stepPoint(line: number): At;

            lifelinePoint(element: string, gap: number): At;

            messageEnd(end: string): At;
          };
          if (what === 'step') {
            return c.stepPoint(n as number) ?? null;
          }
          if (what === 'lifeline') {
            return c.lifelinePoint(element as string, n as number) ?? null;
          }
          return c.messageEnd(what as string) ?? null;
        },
        [what, n, element] as const,
      );
    return p ? this.#toScreen(p.x, p.y) : undefined;
  }

  /** Selects an element by clicking it. */
  async #clickItem(id: string): Promise<boolean> {
    const at = await this.#center(id);
    if (!at) {
      return false;
    }
    await this.#page.mouse.click(at.x, at.y);
    return true;
  }

  /** The drawing's SVG: its user units are the diagram's. */
  #svg() {
    return this.#page.locator('dd-canvas svg').first();
  }

  /** CSS pixels per diagram unit, at the canvas's zoom. */
  async #scale(): Promise<number> {
    return this.#svg().evaluate((svg) => (svg as SVGSVGElement).getScreenCTM()?.a ?? 1);
  }

  /**
   * A point in diagram units on the page. A person's mouse stays on the canvas, so a point beyond
   * what it shows is taken to its nearest edge.
   */
  async #toScreen(x: number, y: number): Promise<Point> {
    const point = await this.#svg().evaluate(
      (svg, [x, y]) => {
        const ctm = (svg as SVGSVGElement).getScreenCTM()!;
        return { x: ctm.a * x! + ctm.c * y! + ctm.e, y: ctm.b * x! + ctm.d * y! + ctm.f };
      },
      [x, y],
    );
    // What the person can reach: the drawing, where the canvas shows it.
    const drawing = (await this.#svg().boundingBox())!;
    const canvas = (await this.#page.locator(byId('canvas')).boundingBox())!;
    const inset = 2;
    const left = Math.max(drawing.x, canvas.x) + inset;
    const top = Math.max(drawing.y, canvas.y) + inset;
    const right = Math.min(drawing.x + drawing.width, canvas.x + canvas.width) - inset;
    const bottom = Math.min(drawing.y + drawing.height, canvas.y + canvas.height) - inset;
    return {
      x: Math.min(Math.max(point.x, left), right),
      y: Math.min(Math.max(point.y, top), bottom),
    };
  }

  // ── Doing things ──

  /**
   * Presses at `from`, moves to `to` in five steps and lets go, holding `keys` throughout. The
   * first move goes only a few pixels, past the canvas's drag threshold, as a hand does: the drag
   * starts (and takes the pointer) while it is still over what was pressed. A first step of a
   * fifth of the way can land on the toolbar shown under a selected box, so the canvas would never
   * hear the drag.
   */
  async #drag(from: Point, to: Point, keys: string[] = []): Promise<void> {
    const { mouse, keyboard } = this.#page;
    for (const key of keys) {
      await keyboard.down(key);
    }
    await mouse.move(from.x, from.y);
    await mouse.down();
    const length = Math.hypot(to.x - from.x, to.y - from.y);
    if (length > START_STEP) {
      await mouse.move(
        from.x + ((to.x - from.x) * START_STEP) / length,
        from.y + ((to.y - from.y) * START_STEP) / length,
      );
    }
    for (let i = 1; i <= 5; i++) {
      await mouse.move(from.x + ((to.x - from.x) * i) / 5, from.y + ((to.y - from.y) * i) / 5);
    }
    await mouse.up();
    for (const key of keys.reverse()) {
      await keyboard.up(key);
    }
  }

  /** Types `text` into the focused field, over what is selected there; nothing deletes it. */
  async #typeOrClear(text: string): Promise<void> {
    if (text) {
      await this.#page.keyboard.type(text);
    } else {
      await this.#page.keyboard.press('Delete');
    }
  }

  /** Gives the canvas the keyboard, as a click on it would. */
  async #focusCanvas(): Promise<void> {
    await this.#page.locator(byId('canvas')).focus();
  }

  /** Escape on the canvas selects nothing, so the panel shows the theme and styles. */
  async #clearSelection(): Promise<void> {
    await this.#focusCanvas();
    await this.#page.keyboard.press('Escape');
    await this.#settle();
  }

  /** Runs `act`; whether it ran and changed the text. */
  async #changesText(act: () => Promise<boolean>): Promise<boolean> {
    const before = await this.text();
    if (!(await act())) {
      return false;
    }
    await this.#settle();
    return (await this.text()) !== before;
  }

  /** View management and Rename use editor dialogs instead of browser prompts. */
  async #submitDialog(name?: string): Promise<boolean> {
    const form = this.#page.locator('dd-editor-dialog dialog[open]');
    if (!(await form.isVisible())) {
      return false;
    }
    if (name !== undefined) {
      await form.locator('input[name=name]').fill(name);
    }
    await form.locator('button[type=submit]').click();
    return true;
  }

  async #manageView(action: string, name?: string): Promise<boolean> {
    const selector = `[data-menu-for="views"] [data-action="view-action"][data-value="${action}"]`;
    if (!(await this.#click(selector))) {
      return action === 'remove' && (await this.#page.locator(selector).isDisabled());
    }
    return this.#submitDialog(name);
  }

  /** Shows the grid with that step (choosing a size shows it), or hides it for 0. */
  async #grid(step: number): Promise<boolean> {
    if (step > 0) {
      if (!(await this.#click(`[data-action="grid-size"][data-value="${step}"]`))) {
        return false;
      }
    }
    const toggle = await this.#reveal(byId('action.grid'));
    if (!toggle) {
      return false;
    }
    if (((await toggle.getAttribute('aria-checked')) === 'true') !== step > 0) {
      await toggle.click();
    } else {
      await this.#closeMenus();
    }
    return true;
  }

  /**
   * Adds an element of a kind: opens the gallery of its library (Basic for a built-in kind), as a
   * person does, then clicks it there. The other galleries are tried when it is not in that one.
   */
  async #add(kind: string): Promise<boolean> {
    const page = this.#page;
    if (!(await this.#click(byId('add')))) {
      return false;
    }
    const colon = kind.indexOf(':');
    const library = colon < 0 ? ':basic' : kind.slice(0, colon);
    const names = await page
      .locator('[data-gallery]')
      .evaluateAll((buttons) => buttons.map((b) => (b as HTMLElement).dataset.gallery!));
    const tried = [library, ...names.filter((n) => n !== library)].filter((n) => names.includes(n));
    const choice = page.locator(byId(`add.${kind}`));
    for (const name of tried) {
      const gallery = await this.#reveal(`[data-gallery="${name}"]`);
      if (!gallery) {
        continue;
      }
      await gallery.click();
      if (await this.#appears(choice, 500)) {
        await choice.first().click();
        return true;
      }
    }
    // Closes the last gallery opened.
    await page.keyboard.press('Escape');
    return false;
  }

  // ── Fields ──

  /**
   * The field a script names, as the panel in sight shows it: the selected element's or line's
   * (`element.<f>`, `relationship.<f>`), else the theme and styles panel's (`style.<f>`).
   */
  async #field(name: string): Promise<Locator | undefined> {
    for (const panel of ['element', 'relationship', 'style']) {
      const field = this.#page.locator(byId(`${panel}.${name}`)).first();
      if ((await field.count()) && (await field.isVisible())) {
        return field;
      }
    }
    // A field in a folded section of a panel that shows: open the section.
    for (const panel of ['element', 'relationship', 'style']) {
      const selector = byId(`${panel}.${name}`);
      const field = this.#page.locator(selector).first();
      if (!(await field.count())) {
        continue;
      }
      const shown = await field.evaluate((e) => {
        const section = e.closest('details');
        return !!section && section.checkVisibility();
      });
      if (shown) {
        return this.#reveal(selector);
      }
    }
    return undefined;
  }

  /**
   * Types `value` into a field and, when `commit`, commits it as a person would (Enter in a line,
   * Tab out of a box of several lines). The Properties panel's richer controls (tags as chips, a
   * key and value per property, the style editor) are used through their own parts.
   */
  async #setField(name: string, value: string, commit: boolean): Promise<boolean> {
    const page = this.#page;
    // style.<key>: one key of the selected item's style editor.
    if (name.startsWith('style.') && name !== 'style.') {
      const editor = await this.#field('style');
      return editor !== undefined && commit && this.#setStyleKey(editor, name.slice(6), value);
    }
    // fact.<name>: a pop-up under Facts that picks the element the fact names.
    if (name.startsWith('fact.')) {
      return commit && this.#choose(`dd-inspector [data-fact="${name.slice(5)}"]`, value);
    }
    const field = await this.#field(name);
    if (!field) {
      return false;
    }
    const tag = await field.evaluate((e) => e.tagName.toLowerCase());
    if (tag === 'input' && (await field.getAttribute('type')) === 'checkbox') {
      if (commit) {
        await field.setChecked(value === 'true');
      }
      return commit;
    }
    if (tag === 'input' || tag === 'textarea') {
      await field.click();
      await page.keyboard.press(`${MOD}+A`);
      await this.#typeOrClear(value);
      if (commit) {
        await page.keyboard.press(tag === 'input' ? 'Enter' : 'Tab');
      }
      return true;
    }
    if (!commit) {
      return false;
    }
    switch (tag) {
      case 'select':
        return this.#chooseIn(field, value);
      case 'dd-tags':
      case 'dd-selectors':
        return this.#setTags(field, value);
      case 'dd-props':
        return this.#setProps(field, value);
      case 'dd-style-editor':
        return this.#setStyle(field, value);
      case 'dd-style-blocks':
        return this.#setBlocks(field, value);
      case 'dd-theme-keys':
        return this.#setThemeKeys(field, value);
      default:
        return false;
    }
  }

  /** Picks an entry of a pop-up field by value or label. */
  async #chooseIn(select: Locator, value: string): Promise<boolean> {
    const options = await select.evaluate((s) =>
      [...(s as HTMLSelectElement).options].map((o) => ({ value: o.value, label: o.label })),
    );
    const option = options.find((o) => o.value === value) ?? options.find((o) => o.label === value);
    if (!option) {
      return false;
    }
    await select.selectOption(option.value);
    return true;
  }

  /** Tags are chips: removes the ones not wanted, then pastes the missing ones and presses Enter. */
  async #setTags(field: Locator, value: string): Promise<boolean> {
    const page = this.#page;
    const wanted = value
      .split(',')
      .map((t) => t.trim())
      .filter(Boolean);
    // Each chip's × is labelled `Remove <tag>`.
    const removers = field.locator('.dd-chip button');
    const chips = async () =>
      (await removers.evaluateAll((all) => all.map((b) => b.getAttribute('aria-label') ?? ''))).map(
        (l) => l.replace(/^Remove /, ''),
      );
    for (let i = (await chips()).length - 1; i >= 0; i--) {
      if (!wanted.includes((await chips())[i]!)) {
        await removers.nth(i).click();
        await this.#settle();
      }
    }
    const have = await chips();
    const missing = wanted.filter((t) => !have.includes(t));
    if (missing.length) {
      await field.locator('input').click();
      await page.keyboard.insertText(missing.join(', '));
      await page.keyboard.press('Enter');
    }
    return true;
  }

  /** Properties are rows of a key and a value: removes, changes and adds rows to match. */
  async #setProps(field: Locator, value: string): Promise<boolean> {
    const page = this.#page;
    const wanted = value
      .split('\n')
      .filter((l) => l.trim())
      .map((l) => {
        const at = l.indexOf('=');
        return at < 0 ? [l.trim(), ''] : [l.slice(0, at).trim(), l.slice(at + 1).trim()];
      });
    const rows = () => field.locator('.dd-row');
    const keyOf = (i: number) => rows().nth(i).locator('.dd-prop-key').inputValue();
    // Rows whose key is not wanted go first, from the last.
    for (let i = (await rows().count()) - 1; i >= 0; i--) {
      const key = await keyOf(i);
      if (!wanted.some(([k]) => k === key)) {
        await rows().nth(i).locator('.dd-remove').click();
        await this.#settle();
      }
    }
    let typed = false;
    for (const [key, v] of wanted) {
      const count = await rows().count();
      let at = -1;
      for (let i = 0; i < count; i++) {
        if ((await keyOf(i)) === key) {
          at = i;
        }
      }
      if (at >= 0) {
        const cell = rows().nth(at).locator('.dd-prop-value');
        if ((await cell.inputValue()) === v) {
          continue;
        }
        await cell.click();
        await page.keyboard.press(`${MOD}+A`);
        await this.#typeOrClear(v!);
      } else {
        await field.locator('.dd-add').click();
        await page.keyboard.type(key!);
        await page.keyboard.press('Tab');
        if (v) {
          await page.keyboard.type(v);
        }
      }
      typed = true;
    }
    if (typed) {
      await page.keyboard.press('Enter');
    }
    return true;
  }

  /** The whole style: Clear style, then the keys typed into Other. */
  async #setStyle(editor: Locator, value: string): Promise<boolean> {
    const clear = editor.locator('.dd-clear-style');
    if (await clear.isEnabled()) {
      await clear.click();
      await this.#settle();
    }
    if (!value) {
      return true;
    }
    await editor.locator('.dd-other').click();
    await this.#page.keyboard.press(`${MOD}+A`);
    await this.#page.keyboard.type(value);
    await this.#page.keyboard.press('Tab');
    return true;
  }

  /** One key of a style editor, through its control: a colour well, a box, a check box, a pop-up, toggles. */
  async #setStyleKey(editor: Locator, key: string, value: string): Promise<boolean> {
    const page = this.#page;
    if (key === 'other') {
      await editor.locator('.dd-other').click();
      await page.keyboard.press(`${MOD}+A`);
      await this.#typeOrClear(value);
      await page.keyboard.press('Tab');
      return true;
    }
    const control = editor.locator(`[data-key="${key}"]`).first();
    if ((await control.count()) === 0 || !(await control.isVisible())) {
      // Open markers hide their fill checkbox. The raw style field still accepts a fill
      // preference for when the marker is changed to a closed shape.
      if ((key === 'startFill' || key === 'endFill') && value) {
        const other = await editor.locator('.dd-other').inputValue();
        return this.#setStyleKey(
          editor,
          'other',
          [other, `${key}=${value}`].filter(Boolean).join(';'),
        );
      }
      return false;
    }
    const tag = await control.evaluate((e) => e.tagName.toLowerCase());
    const type = await control.getAttribute('type');
    if (tag === 'dd-color') {
      return this.#setColor(control, value);
    }
    if (tag === 'select') {
      if (!value) {
        const first = await control.evaluate(
          (s) => (s as HTMLSelectElement).options[0]?.value ?? '',
        );
        await control.selectOption(first);
        return true;
      }
      return this.#chooseIn(control, value);
    }
    if (tag === 'input' && type === 'checkbox') {
      const want = value === '1';
      if ((await control.isChecked()) !== want) {
        await control.click();
      }
      return true;
    }
    if (tag === 'input') {
      await control.click();
      await page.keyboard.press(`${MOD}+A`);
      await this.#typeOrClear(value);
      await page.keyboard.press('Tab');
      return true;
    }
    if (tag === 'span') {
      // Bold, Italic and Underline toggles: bits 1, 2 and 4 of fontStyle.
      const bits = Number(value || '0');
      const buttons = control.locator('button');
      for (let i = 0; i < (await buttons.count()); i++) {
        const on = (bits & (1 << i)) !== 0;
        if (((await buttons.nth(i).getAttribute('aria-pressed')) === 'true') !== on) {
          await buttons.nth(i).click();
          await this.#settle();
        }
      }
      return true;
    }
    return false;
  }

  /**
   * A colour well: its × goes back to the default; Custom… under it turns the swatches into the
   * custom picker, whose hex field takes the colour on Enter.
   */
  async #setColor(control: Locator, value: string): Promise<boolean> {
    if (!value) {
      const reset = control.locator('..').locator(':scope > button[title^="Reset"]');
      const clear = (await reset.count()) ? reset.first() : control.locator('.dd-clear');
      if (await clear.isVisible()) {
        await clear.click();
      }
      return true;
    }
    await control.locator('.dd-well').click();
    await control.locator('.dd-custom').click();
    const hex = control.locator('.dd-hex');
    await hex.fill(value.toLowerCase());
    await hex.press('Enter');
    return true;
  }

  /**
   * Style blocks (`selector: keys` per line): removes the blocks there, then adds each one, its
   * selector and then its keys in the block's style editor (Other).
   */
  async #setBlocks(field: Locator, value: string): Promise<boolean> {
    const page = this.#page;
    const remove = field.locator('.dd-block .dd-remove');
    while ((await remove.count()) > 0) {
      await remove.last().click();
      await this.#settle();
    }
    for (const line of value.split('\n').filter((l) => l.trim())) {
      const at = line.indexOf(':');
      const selector = at < 0 ? line.trim() : line.slice(0, at).trim();
      const keys = at < 0 ? '' : line.slice(at + 1).trim();
      await field.locator('.dd-add-block').click();
      await page.keyboard.type(selector);
      await page.keyboard.press('Enter');
      await this.#settle();
      if (keys) {
        const block = field.locator('.dd-block').last();
        if ((await block.locator('dd-style-editor').count()) === 0) {
          await block.locator('.dd-toggle').click();
        }
        await this.#setStyle(block.locator('dd-style-editor'), keys);
        await this.#settle();
      }
    }
    return true;
  }

  /** A theme's keys (`key=value` per line): each key's control, emptied when not listed. */
  async #setThemeKeys(field: Locator, value: string): Promise<boolean> {
    const page = this.#page;
    const wanted = new Map(
      value
        .split('\n')
        .filter((l) => l.includes('='))
        .map(
          (l) => [l.slice(0, l.indexOf('=')).trim(), l.slice(l.indexOf('=') + 1).trim()] as const,
        ),
    );
    const controls = field.locator('[data-key]');
    for (let i = 0; i < (await controls.count()); i++) {
      const control = controls.nth(i);
      const key = (await control.getAttribute('data-key'))!;
      const want = wanted.get(key) ?? '';
      wanted.delete(key);
      const tag = await control.evaluate((e) => e.tagName.toLowerCase());
      if (tag === 'dd-color') {
        const has = await control.evaluate((e) => (e as unknown as { value: string }).value);
        if (has !== want) {
          await this.#setColor(control, want);
        }
      } else if ((await control.inputValue()) !== want) {
        await control.click();
        await page.keyboard.press(`${MOD}+A`);
        await this.#typeOrClear(want);
        await page.keyboard.press('Enter');
      }
      await this.#settle();
    }
    // A key the panel has no control for cannot be typed.
    return wanted.size === 0;
  }

  // ── Reading things ──

  /** The selected elements, then the selected lines, as the canvas marks them. */
  async #selection(): Promise<string[]> {
    return this.#page.locator('dd-canvas').evaluate((canvas) => {
      const selected = [
        ...canvas.shadowRoot!.querySelectorAll('[role="treeitem"][aria-selected="true"]'),
      ];
      const ids = (kind: string) =>
        selected.filter((e) => e.classList.contains(kind)).map((e) => e.getAttribute('data-id')!);
      return [...ids('dd-node'), ...ids('dd-edge')];
    });
  }

  /** The selected item's fields outlined as invalid, and why, as the native shells log them. */
  async #invalid(): Promise<string> {
    const problems = await this.#page.locator(byId('inspector')).evaluate((inspector) =>
      [...inspector.querySelectorAll('[data-field][aria-invalid="true"]')]
        .filter((e) => (e as HTMLElement).checkVisibility())
        .map((e) => ({
          field: e.getAttribute('data-field')!,
          message: e.getAttribute('title') ?? '',
        })),
    );
    return (
      'invalid:' +
      problems.map((p) => ' ' + kebab(p.field)).join('') +
      '\n' +
      problems.map((p) => `  ${kebab(p.field)}: ${p.message}\n`).join('')
    );
  }

  async #views(): Promise<string> {
    const current = await this.#page.locator(byId('views')).getAttribute('data-value');
    const views = await this.#page
      .locator('[data-menu-for="views"] [data-action="view"]')
      .evaluateAll((items) => items.map((b) => (b as HTMLElement).dataset.value!));
    return `views:${views.map((v) => ' ' + v + (v === current ? '*' : '')).join('')}\n`;
  }

  /** Which side panels show, and whether the View menu's ticks say otherwise. */
  async #panels(): Promise<string> {
    const page = this.#page;
    const text = await page.locator('dd-text').isVisible();
    const properties = await page.locator('.properties').first().isVisible();
    const checked = async (id: string) => page.locator(byId(id)).isChecked();
    const agree =
      ((await page.locator('.workspace [data-value=Canvas]').getAttribute('aria-pressed')) ===
        'false') ===
        text && (await checked('action.properties-panel')) === properties;
    return (
      'panels:' +
      (text ? ' text' : '') +
      (properties ? ' properties' : '') +
      (text || properties ? '' : ' none') +
      (agree ? '' : ' (the menu differs)') +
      '\n'
    );
  }

  /** The text pane's fold markers: the line each is on (from 1), and whether it is folded. */
  async #folds(): Promise<{ line: number; folded: boolean; x: number; y: number }[]> {
    return this.#page.locator('dd-text').evaluate((pane) => {
      const root = pane.shadowRoot!;
      const numbers = [...root.querySelectorAll('.cm-lineNumbers .cm-gutterElement')]
        .map((e) => ({ line: Number(e.textContent), box: e.getBoundingClientRect() }))
        .filter((n) => n.box.height > 0);
      return [...root.querySelectorAll('.cm-foldGutter .cm-gutterElement span[title]')].flatMap(
        (marker) => {
          // CodeMirror keeps a hidden marker to size the gutter.
          if (!marker.checkVisibility({ visibilityProperty: true })) {
            return [];
          }
          const box = marker.getBoundingClientRect();
          const middle = box.y + box.height / 2;
          const row = numbers.find((n) => middle >= n.box.top && middle < n.box.bottom);
          if (!row) {
            return [];
          }
          return [
            {
              line: row.line,
              folded: marker.getAttribute('title') === 'Unfold line',
              x: box.x + box.width / 2,
              y: middle,
            },
          ];
        },
      );
    });
  }

  async #fold(line: number): Promise<boolean> {
    const marker = (await this.#folds()).find((m) => m.line === line);
    if (!marker) {
      return false;
    }
    await this.#page.mouse.click(marker.x, marker.y);
    return true;
  }

  /** The steps panel's row `n` (from 1). */
  async #stepRow(n: number): Promise<Locator | undefined> {
    const panel = await this.#reveal(byId('steps'));
    if (!panel) {
      return undefined;
    }
    const rows = panel.locator('[role="treeitem"] input');
    if (!(n >= 1 && n <= (await rows.count()))) {
      return undefined;
    }
    return rows.nth(n - 1);
  }

  /** The scenario's steps, indented by depth, the selected one marked, and the last edit's error. */
  async #steps(): Promise<string> {
    const { rows, error } = await this.#page.locator(byId('steps')).evaluate((panel) => ({
      rows: [...panel.querySelectorAll('[role="treeitem"]')].map((li) => ({
        depth: Number(li.getAttribute('aria-level')) - 1,
        selected: li.getAttribute('aria-selected') === 'true',
        text: li.querySelector('input')!.value,
      })),
      error: (() => {
        const alert = panel.querySelector<HTMLElement>('.steps-error');
        return alert && !alert.hidden ? alert.textContent!.trim() : '';
      })(),
    }));
    return (
      'steps:\n' +
      rows.map((r) => `  ${r.selected ? '*' : ' '}${'  '.repeat(r.depth)}${r.text}\n`).join('') +
      (error ? `  error: ${error}\n` : '')
    );
  }
}
