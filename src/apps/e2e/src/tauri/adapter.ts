/**
 * Runs the scenarios in the desktop app, the web app in Tauri (src/apps/desktop), through
 * tauri-driver: the WebDriver server Tauri ships, which starts the app and talks to its webview's
 * own driver (WebKitWebDriver on Linux, msedgedriver for WebView2 on Windows). macOS has no
 * WebDriver for WKWebView, so the desktop app is checked there in Safari and by hand.
 *
 * Each script runs inside the app with the interpreter the native apps use, as the web's
 * in-process run does, so the desktop app has to be built on the web app's test build (see the
 * README). The scenarios then run in the webview the app ships on each system, with the app's own
 * Tauri code (its files, windows and menus) around them.
 *
 * Every scenario opens the app's window on a share link holding its document, after clearing what
 * the last one left in its storage.
 */
import { spawn, type ChildProcess } from 'node:child_process';
import type { Adapter, Session, StepResult } from '../adapter.ts';
import { shareHash } from '../web/adapter.ts';

/** Where the desktop app and the drivers are. */
export interface TauriOptions {
  /** The desktop app built on the web app's test build. */
  readonly app: string;
  /** tauri-driver, unless it is on the PATH. */
  readonly driver?: string;
  /** The port tauri-driver listens on. */
  readonly port?: number;
  /** The webview's own driver (WebKitWebDriver, msedgedriver), unless it is on the PATH. */
  readonly nativeDriver?: string;
}

/** A WebDriver error, with the command that met it. */
class WebDriverError extends Error {}

/** A WebDriver client with just the commands the runner needs (W3C WebDriver, JSON over HTTP). */
class WebDriver {
  readonly #base: string;
  #session = '';

  constructor(base: string) {
    this.#base = base;
  }

  /**
   * Sends one WebDriver command and returns its value. Throws when the driver answers with an
   * error.
   */
  async #call(method: string, path: string, body?: unknown): Promise<unknown> {
    const response = await fetch(`${this.#base}${path}`, {
      method,
      headers: { 'content-type': 'application/json' },
      ...(body === undefined ? {} : { body: JSON.stringify(body) }),
    });
    const { value } = (await response.json()) as { value: unknown };
    const error = value as { error?: string; message?: string } | null;
    if (!response.ok || error?.error) {
      throw new WebDriverError(`${method} ${path}: ${error?.error} ${error?.message ?? ''}`);
    }
    return value;
  }

  /**
   * Starts a session, which opens the app. A script may run for ten minutes, since each scenario
   * runs as one script.
   */
  async start(capabilities: Record<string, unknown>): Promise<void> {
    const value = (await this.#call('POST', '/session', {
      capabilities: { alwaysMatch: capabilities },
    })) as { sessionId: string };
    this.#session = value.sessionId;
    await this.#call('POST', `/session/${this.#session}/timeouts`, {
      script: 600_000,
      pageLoad: 60_000,
    });
  }

  /** Goes to a URL. */
  navigate(url: string): Promise<unknown> {
    return this.#call('POST', `/session/${this.#session}/url`, { url });
  }

  /** Sets the size of the window. */
  windowRect(width: number, height: number): Promise<unknown> {
    return this.#call('POST', `/session/${this.#session}/window/rect`, { width, height });
  }

  /** Makes the window as large as the screen allows. */
  maximize(): Promise<unknown> {
    return this.#call('POST', `/session/${this.#session}/window/maximize`, {});
  }

  /** Runs `script` (a function body; `arguments` holds `args`) and returns what it returns. */
  execute<T>(script: string, ...args: unknown[]): Promise<T> {
    return this.#call('POST', `/session/${this.#session}/execute/sync`, {
      script,
      args,
    }) as Promise<T>;
  }

  /** Runs `script` and waits until it calls its last argument with the result. */
  executeAsync<T>(script: string, ...args: unknown[]): Promise<T> {
    return this.#call('POST', `/session/${this.#session}/execute/async`, {
      script,
      args,
    }) as Promise<T>;
  }

  /** Ends the session, which closes the app. */
  async stop(): Promise<void> {
    if (this.#session) {
      await this.#call('DELETE', `/session/${this.#session}`).catch(() => undefined);
      this.#session = '';
    }
  }
}

/** Waits this many milliseconds. */
const sleep = (ms: number) => new Promise((resolve) => setTimeout(resolve, ms));

/** Asks `check` every 100 ms until it is true, for at most `ms`. */
async function until(what: string, ms: number, check: () => Promise<boolean>): Promise<void> {
  const deadline = Date.now() + ms;
  for (;;) {
    try {
      if (await check()) {
        return;
      }
    } catch (error) {
      // The page may be between documents; ask again.
      if (Date.now() >= deadline) {
        throw error;
      }
    }
    if (Date.now() >= deadline) {
      throw new Error(`timed out waiting for ${what}`);
    }
    await sleep(100);
  }
}

/**
 * Runs scenarios in the desktop app, through tauri-driver, with the interpreter in its test build.
 */
export class TauriAdapter implements Adapter {
  readonly platform = 'tauri-in-process';
  /** Every command goes to the interpreter, which fails a step it does not know. */
  readonly commands = { has: () => true } as unknown as ReadonlySet<string>;
  readonly #options: TauriOptions;
  #driver: ChildProcess | undefined;
  #webdriver: WebDriver | undefined;
  /** Where the app serves its pages: tauri://localhost/, or http://tauri.localhost/ on Windows. */
  #origin = '';

  constructor(options: TauriOptions) {
    this.#options = options;
  }

  /** Starts tauri-driver and the app, once for all scenarios. */
  async #start(): Promise<WebDriver> {
    if (this.#webdriver) {
      return this.#webdriver;
    }
    const port = this.#options.port ?? 4444;
    const args = ['--port', String(port)];
    if (this.#options.nativeDriver) {
      args.push('--native-driver', this.#options.nativeDriver);
    }
    const driver = spawn(this.#options.driver ?? 'tauri-driver', args, {
      stdio: ['ignore', 'inherit', 'inherit'],
    });
    this.#driver = driver;
    const started = new Promise<never>((_, reject) => {
      driver.once('error', reject);
      driver.once('exit', (code) => reject(new Error(`tauri-driver exited (${code})`)));
    });
    const webdriver = new WebDriver(`http://127.0.0.1:${port}`);
    await Promise.race([
      started,
      until('tauri-driver to listen', 10_000, async () => {
        await fetch(`http://127.0.0.1:${port}/status`);
        return true;
      }),
    ]);
    await webdriver.start({
      browserName: 'wry',
      'tauri:options': { application: this.#options.app },
    });
    this.#webdriver = webdriver;
    // Wide enough for the toolbar, the text pane, the canvas and the properties panel side by side.
    await webdriver.windowRect(1600, 1000).catch(() => undefined);
    // A system keeps a window inside the screen: then the whole screen is the widest it gets.
    if (await webdriver.execute<boolean>('return innerWidth < 1400')) {
      await webdriver.maximize().catch(() => undefined);
    }
    await until('the app to load', 30_000, () =>
      webdriver.execute<boolean>("return document.readyState === 'complete'"),
    );
    this.#origin = await webdriver.execute<string>('return location.origin + "/"');
    return webdriver;
  }

  /** Opens the document in the app's window through a share link, with the settings cleared. */
  async open(document: string): Promise<Session> {
    const webdriver = await this.#start();
    // A fresh user: nothing from the last scenario, and the shared scripts' grid settings.
    await webdriver.execute(
      `localStorage.clear();
       localStorage.setItem('diadraw.grid.show', 'false');
       localStorage.setItem('diadraw.guides.snap', 'false');`,
    );
    await webdriver.navigate('about:blank');
    await webdriver.navigate(`${this.#origin}#${shareHash(document)}`);
    await until('the app to show the document', 30_000, () =>
      webdriver.execute<boolean>(
        `const text = document.querySelector('dd-text')?.text;
         return text === arguments[0] &&
           !!document.querySelector('dd-canvas')?.shadowRoot?.querySelector('svg') &&
           'diadrawRunScript' in window;`,
        document,
      ),
    );
    return new TauriSession(webdriver);
  }

  /** Closes the app and stops tauri-driver. */
  async close(): Promise<void> {
    await this.#webdriver?.stop();
    this.#driver?.kill();
    this.#webdriver = undefined;
    this.#driver = undefined;
  }
}

/** The app's test build running a whole script in its window (src/apps/web/src/script-shell.ts). */
class TauriSession implements Session {
  readonly #webdriver: WebDriver;

  constructor(webdriver: WebDriver) {
    this.#webdriver = webdriver;
  }

  /** Runs the whole script in the page and returns its log. */
  async runScript(script: string): Promise<string> {
    const result = await this.#webdriver.executeAsync<{ log?: string; error?: string }>(
      `const done = arguments[arguments.length - 1];
       window.diadrawRunScript(arguments[0]).then(
         (log) => done({ log }),
         (error) => done({ error: String(error && error.stack || error) }),
       );`,
      script,
    );
    if (result.error !== undefined) {
      throw new Error(`the script threw: ${result.error}`);
    }
    return result.log ?? '';
  }

  /** Refuses: a script runs as a whole here. */
  run(): Promise<StepResult> {
    return Promise.reject(new Error('an in-process session runs whole scripts (runScript)'));
  }

  /** The text in the editor. */
  text(): Promise<string> {
    return this.#webdriver.execute<string>("return document.querySelector('dd-text').text");
  }

  /** Nothing: the log of `runScript` ends with the status already. */
  async status(): Promise<string> {
    return '';
  }

  /** Does nothing. */
  async close(): Promise<void> {
    // The next scenario reuses the app's window.
  }
}
