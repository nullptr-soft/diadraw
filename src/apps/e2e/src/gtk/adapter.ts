/**
 * Drives the GTK app (src/apps/gtk) with real input, under a virtual display: the helper
 * (src/apps/e2e/gtk/helper.py) finds controls and canvas items through AT-SPI by their automation
 * ids (tools/automation/ids.json), and presses, moves and types through XTest, so every gesture
 * goes through the X server and GTK's own event handling as a person's would.
 *
 * It runs in the GTK e2e image (src/apps/e2e/gtk/run.sh), whose GTK (4.22) is the first that shows
 * the ids to AT-SPI. Every scenario starts the app afresh, on a copy of its document, with
 * settings and data folders of its own.
 */
import { spawn, type ChildProcessWithoutNullStreams } from 'node:child_process';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { createInterface, type Interface } from 'node:readline';
import { fileURLToPath } from 'node:url';
import type { Adapter, Session, StepResult } from '../adapter.ts';
import { commandOf, fieldValue, restOf, type Step } from '../script.ts';

const here = dirname(fileURLToPath(import.meta.url));
const HELPER = resolve(here, '../../gtk/helper.py');

/** What the helper says of a control or a canvas item; x and y are on the screen. */
interface Found {
  id: string;
  x: number;
  y: number;
  width: number;
  height: number;
  name: string;
  role: string;
  selected: boolean;
  focused: boolean;
  showing: boolean;
}

interface Point {
  x: number;
  y: number;
}

const middle = (f: Found): Point => ({ x: f.x + f.width / 2, y: f.y + f.height / 2 });

export interface GtkOptions {
  /** The app to start: the dev preset's build of diadraw-gtk. */
  readonly app: string;
}

/** The commands the adapter performs; a scenario with another is reported as not runnable yet. */
const COMMANDS = [
  'select',
  'add-select',
  'resize',
  'fit',
  'drag',
  'connect',
  'reconnect',
  'rename',
  'relabel',
  'band',
  'select-all',
  'delete-selection',
  'delete',
  'selection',
  'add',
  'undo',
  'redo',
  'type',
] as const;

export class GtkAdapter implements Adapter {
  readonly platform = 'gtk';
  readonly commands: ReadonlySet<string> = new Set(COMMANDS);
  readonly #options: GtkOptions;

  constructor(options: GtkOptions) {
    this.#options = options;
  }

  async open(document: string, scenario: string): Promise<Session> {
    const home = mkdtempSync(join(tmpdir(), `diadraw-e2e-${scenario}-`));
    const file = join(home, `${scenario}.draw`);
    writeFileSync(file, document);
    const helper = new Helper();
    try {
      // A fresh user: no settings, no drafts, no recent files.
      await helper.ask('launch', {
        argv: [this.#options.app, file],
        env: {
          HOME: home,
          XDG_CONFIG_HOME: join(home, 'config'),
          XDG_DATA_HOME: join(home, 'data'),
          XDG_STATE_HOME: join(home, 'state'),
          XDG_CACHE_HOME: join(home, 'cache'),
        },
      });
    } catch (error) {
      helper.close();
      rmSync(home, { recursive: true, force: true });
      throw error;
    }
    const session = new GtkSession(helper, home);
    await session.settle();
    return session;
  }

  async close(): Promise<void> {}
}

/** The helper process: one JSON request per line in, one JSON answer per line out. */
class Helper {
  readonly #process: ChildProcessWithoutNullStreams;
  readonly #lines: Interface;
  readonly #waiting: ((line: string) => void)[] = [];
  #stderr = '';

  constructor() {
    this.#process = spawn('python3', [HELPER], { stdio: ['pipe', 'pipe', 'pipe'] });
    this.#process.stderr.on('data', (chunk: Buffer) => {
      this.#stderr = (this.#stderr + chunk.toString()).slice(-4000);
    });
    this.#lines = createInterface({ input: this.#process.stdout });
    this.#lines.on('line', (line) => this.#waiting.shift()?.(line));
    this.#process.on('exit', () => {
      for (const resolve of this.#waiting.splice(0)) {
        resolve('');
      }
    });
  }

  ask<T = unknown>(op: string, args: object = {}): Promise<T> {
    return new Promise<T>((resolve, reject) => {
      this.#waiting.push((line) => {
        if (!line) {
          return reject(new Error(`the helper stopped: ${this.#stderr}`));
        }
        const answer = JSON.parse(line) as { ok: boolean; value?: T; error?: string };
        if (answer.ok) {
          resolve(answer.value as T);
        } else {
          reject(new Error(`${op}: ${answer.error}`));
        }
      });
      this.#process.stdin.write(JSON.stringify({ op, ...args }) + '\n');
    });
  }

  close(): void {
    this.#process.stdin.end();
  }
}

const sleep = (ms: number) => new Promise<void>((r) => setTimeout(r, ms));

class GtkSession implements Session {
  readonly #helper: Helper;
  readonly #home: string;

  constructor(helper: Helper, home: string) {
    this.#helper = helper;
    this.#home = home;
  }

  async close(): Promise<void> {
    try {
      await this.#helper.ask('quit');
    } finally {
      this.#helper.close();
      rmSync(this.#home, { recursive: true, force: true });
    }
  }

  async text(): Promise<string> {
    return (await this.#helper.ask<string | null>('text', { id: 'text-pane' })) ?? '';
  }

  /** The status bar keeps its message until the text changes, as the in-process runs read it. */
  async status(): Promise<string> {
    return (await this.#helper.ask<string | null>('text', { id: 'status' })) ?? '';
  }

  /**
   * Waits until the app has done what the last step asked: GTK handles the input, the app
   * renders the view again, and the canvas's items follow, all on its main loop. The text and
   * the items read the same twice in a row once it is idle.
   */
  async settle(): Promise<void> {
    let last = '';
    for (let i = 0; i < 40; i++) {
      await sleep(i === 0 ? 120 : 80);
      const now = JSON.stringify(await this.#helper.ask('state'));
      if (now === last) {
        return;
      }
      last = now;
    }
  }

  async run(step: Step): Promise<StepResult> {
    const result = await this.#perform(step);
    await this.settle();
    return typeof result === 'boolean' ? { ok: result } : result;
  }

  async #perform(step: Step): Promise<boolean | StepResult> {
    const w = step.words;
    const number = (i: number) => Number(w[i]);
    switch (commandOf(step)) {
      case 'select':
      case 'add-select': {
        if (w.length < 2) {
          return false;
        }
        const item = await this.#shown(`item.${w[1]}`);
        if (!item) {
          return false;
        }
        // Ctrl-click adds to the selection or takes out.
        if (commandOf(step) === 'add-select') {
          await this.#withKeys(['ctrl'], () => this.#click(middle(item)));
        } else {
          await this.#click(middle(item));
        }
        return true;
      }
      case 'resize': {
        if (w.length < 4 || !(await this.#selectItem(w[1]!))) {
          return false;
        }
        const corner = await this.#shown('corner.2');
        if (!corner) {
          return false;
        }
        const from = middle(corner);
        await this.#drag(from, { x: from.x + number(2), y: from.y + number(3) });
        return true;
      }
      case 'fit': {
        if (w.length < 2 || !(await this.#selectItem(w[1]!))) {
          return false;
        }
        const corner = await this.#shown('corner.0');
        if (!corner) {
          return false;
        }
        await this.#helper.ask('double', middle(corner));
        return true;
      }
      case 'drag': {
        if (w.length < 4) {
          return false;
        }
        const item = await this.#shown(`item.${w[1]}`);
        if (!item) {
          return false;
        }
        const from = middle(item);
        // A fifth word (`option`) holds Alt, which places the element by its neighbours.
        await this.#withKeys(w.length > 4 ? ['alt'] : [], () =>
          this.#drag(from, { x: from.x + number(2), y: from.y + number(3) }),
        );
        return true;
      }
      case 'connect': {
        if (w.length < 3 || !(await this.#selectItem(w[1]!))) {
          return false;
        }
        const handle = await this.#shown('connect-handle');
        const to = await this.#shown(`item.${w[2]}`);
        if (!handle || !to) {
          return false;
        }
        await this.#drag(middle(handle), middle(to));
        return true;
      }
      case 'reconnect': {
        if (w.length < 4 || (w[2] !== 'source' && w[2] !== 'target')) {
          return false;
        }
        if (!(await this.#selectItem(w[1]!))) {
          return false;
        }
        const end = await this.#shown(`${w[2]}-end`);
        const to = await this.#shown(`item.${w[3]}`);
        if (!end || !to) {
          return false;
        }
        await this.#drag(middle(end), middle(to));
        return true;
      }
      case 'rename':
      case 'relabel': {
        if (w.length < 2) {
          return false;
        }
        const item = await this.#shown(`item.${w[1]}`);
        if (!item) {
          return false;
        }
        await this.#helper.ask('double', middle(item));
        await this.settle();
        // The inline editor opens with its text selected: typing replaces it.
        await this.#helper.ask('key', { combo: 'ctrl+a' });
        const text = restOf(step, 2);
        if (text) {
          await this.#helper.ask('type', { text });
        } else {
          await this.#helper.ask('key', { combo: 'Delete' });
        }
        // A name may span lines, so Enter starts a new one and Ctrl+Enter commits it; a line's
        // label is one line, committed by Enter.
        await this.#helper.ask('key', {
          combo: commandOf(step) === 'rename' ? 'ctrl+Return' : 'Return',
        });
        return true;
      }
      case 'band': {
        if (w.length < 5) {
          return false;
        }
        const a = await this.#toScreen(number(1), number(2));
        const b = await this.#toScreen(number(3), number(4));
        if (!a || !b) {
          return false;
        }
        await this.#withKeys(w.length > 5 ? ['shift'] : [], () => this.#drag(a, b));
        return true;
      }
      case 'select-all':
        if (!(await this.#focusCanvas())) {
          return false;
        }
        await this.#helper.ask('key', { combo: 'ctrl+a' });
        return true;
      case 'delete-selection':
        if (!(await this.#focusCanvas())) {
          return false;
        }
        await this.#helper.ask('key', { combo: 'Delete' });
        return true;
      case 'delete':
        if (w.length < 2 || !(await this.#selectItem(w[1]!))) {
          return false;
        }
        await this.#helper.ask('key', { combo: 'Delete' });
        return true;
      case 'selection': {
        // The canvas lists its elements, then its lines, as the native interpreters log them.
        const selected = (await this.#items())
          .filter((i) => i.selected)
          .map((i) => i.id.slice('item.'.length));
        return { ok: true, observed: `selected:${selected.map((id) => ' ' + id).join('')}\n` };
      }
      case 'add':
        return w.length > 1 && this.#add(w[1]!);
      // Edit › Undo and Redo by their shortcuts, which the window handles wherever the focus is
      // (the text pane's own undo is the same history).
      case 'undo':
        await this.#helper.ask('key', { combo: 'ctrl+z' });
        return true;
      case 'redo':
        await this.#helper.ask('key', { combo: 'ctrl+shift+z' });
        return true;
      case 'type': {
        if (w.length < 2) {
          return false;
        }
        // Types a line at the end of the text.
        const pane = await this.#find('text-pane');
        if (!pane) {
          return false;
        }
        await this.#click(middle(pane));
        await this.#helper.ask('key', { combo: 'ctrl+End' });
        await this.#helper.ask('type', { text: fieldValue(step, 1) });
        await this.#helper.ask('key', { combo: 'Return' });
        return true;
      }
      default:
        return false;
    }
  }

  // ── Finding things ──

  #find(id: string): Promise<Found | null> {
    return this.#helper.ask<Found | null>('find', { id });
  }

  /**
   * A canvas item or handle, scrolled into sight first as a person would, with the mouse wheel
   * over the canvas: a press only reaches what the canvas's scroll view shows.
   */
  async #shown(id: string): Promise<Found | null> {
    for (let turn = 0; turn < 40; turn++) {
      const found = await this.#find(id);
      const canvas = await this.#find('canvas');
      if (!found || !canvas) {
        return found;
      }
      const at = middle(found);
      const margin = 8;
      const button =
        at.y < canvas.y + margin
          ? 4
          : at.y > canvas.y + canvas.height - margin
            ? 5
            : at.x < canvas.x + margin
              ? 6
              : at.x > canvas.x + canvas.width - margin
                ? 7
                : 0;
      if (!button) {
        return found;
      }
      await this.#helper.ask('wheel', { ...middle(canvas), button, count: 3 });
      await this.settle();
    }
    return this.#find(id);
  }

  /** The canvas's elements and lines, in its order. */
  #items(): Promise<Found[]> {
    return this.#helper.ask<Found[]>('items', { prefix: 'item.' });
  }

  /**
   * A point in diagram units on the screen. The canvas draws the diagram from the top left of its
   * drawing at 1 view pixel a unit (the app opens at 100%); a point beyond what it shows is taken
   * to the nearest edge, where a person's mouse would stop.
   */
  async #toScreen(x: number, y: number): Promise<Point | undefined> {
    const canvas = await this.#find('canvas');
    if (!canvas) {
      return undefined;
    }
    const drawing = await this.#drawing();
    const inset = 2;
    const left = Math.max(drawing?.x ?? canvas.x, canvas.x) + inset;
    const top = Math.max(drawing?.y ?? canvas.y, canvas.y) + inset;
    const right =
      Math.min(drawing ? drawing.x + drawing.width : Infinity, canvas.x + canvas.width) - inset;
    const bottom =
      Math.min(drawing ? drawing.y + drawing.height : Infinity, canvas.y + canvas.height) - inset;
    const origin = drawing ?? canvas;
    return {
      x: Math.min(Math.max(origin.x + x, left), right),
      y: Math.min(Math.max(origin.y + y, top), bottom),
    };
  }

  /** The drawing inside the canvas's scroll view: a tree of the canvas's items. */
  #drawing(): Promise<Found | null> {
    return this.#helper.ask<Found | null>('inside', { id: 'canvas', role: 'tree' });
  }

  // ── Doing things ──

  async #click(at: Point): Promise<void> {
    await this.#helper.ask('click', at);
  }

  /** Presses at `a`, moves to `b` in five steps and lets go, as the in-process runs drag. */
  async #drag(a: Point, b: Point): Promise<void> {
    await this.#helper.ask('press', a);
    for (let i = 1; i <= 5; i++) {
      await this.#helper.ask('move', {
        x: a.x + ((b.x - a.x) * i) / 5,
        y: a.y + ((b.y - a.y) * i) / 5,
      });
      await sleep(15);
    }
    await this.#helper.ask('release', b);
  }

  async #withKeys(keys: string[], act: () => Promise<void>): Promise<void> {
    for (const key of keys) {
      await this.#helper.ask('hold', { key });
    }
    try {
      await act();
    } finally {
      for (const key of keys.reverse()) {
        await this.#helper.ask('let-go', { key });
      }
    }
  }

  /** Clicks an element or a line, so it alone is selected; false when it is not drawn. */
  async #selectItem(id: string): Promise<boolean> {
    const item = await this.#shown(`item.${id}`);
    if (!item) {
      return false;
    }
    await this.#click(middle(item));
    await this.settle();
    return true;
  }

  /**
   * Gives the canvas the keyboard focus, as a person does: a click on the drawing where nothing
   * is (a corner of it), which selects nothing. With something selected that would change the
   * selection, so then the canvas must already have the focus (the gestures that selected it
   * gave it); false when it has not. GTK's AT-SPI cannot grab the focus without input.
   */
  async #focusCanvas(): Promise<boolean> {
    const drawing = await this.#drawing();
    if (!drawing) {
      return false;
    }
    if (drawing.focused) {
      return true;
    }
    const items = await this.#items();
    if (items.some((i) => i.selected)) {
      return false;
    }
    const inset = 3;
    const corners: Point[] = [
      { x: drawing.x + inset, y: drawing.y + inset },
      { x: drawing.x + drawing.width - inset, y: drawing.y + inset },
      { x: drawing.x + inset, y: drawing.y + drawing.height - inset },
      { x: drawing.x + drawing.width - inset, y: drawing.y + drawing.height - inset },
    ];
    const free = corners.find(
      (p) =>
        !items.some(
          (i) => p.x >= i.x && p.x <= i.x + i.width && p.y >= i.y && p.y <= i.y + i.height,
        ),
    );
    if (!free) {
      return false;
    }
    await this.#click(free);
    await this.settle();
    return true;
  }

  /** Add: types the kind into the panel's search and clicks its entry. */
  async #add(kind: string): Promise<boolean> {
    let search = await this.#find('add-search');
    if (!search?.showing) {
      const add = await this.#find('add');
      if (!add) {
        return false;
      }
      await this.#click(middle(add));
      search = await this.#appears('add-search');
    }
    if (!search) {
      return false;
    }
    await this.#click(middle(search));
    await this.#helper.ask('key', { combo: 'ctrl+a' });
    await this.#helper.ask('type', { text: kind });
    // GTK's search entry reports the text 150 ms after the typing stops, and the panel filters then.
    await sleep(400);
    const entry = await this.#appears(`add.${kind}`);
    if (!entry) {
      return false;
    }
    await this.#click(middle(entry));
    return true;
  }

  /** The control with that id once it shows, waiting up to five seconds; null if it never does. */
  async #appears(id: string): Promise<Found | null> {
    for (let i = 0; i < 50; i++) {
      const found = await this.#find(id);
      if (found?.showing && found.width > 0 && found.height > 0) {
        return found;
      }
      await sleep(100);
    }
    return null;
  }
}
