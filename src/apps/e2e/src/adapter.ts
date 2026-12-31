/**
 * What the runner needs from an app: start it on a document, perform each step as a person would,
 * and read back what the person sees. One adapter per way of driving an app (Playwright for the
 * web app; Appium, NovaWindows and AT-SPI for the native ones, in later steps).
 */
import type { Step } from './script.ts';

/** What a step did. */
export interface StepResult {
  /** Whether the gesture could be performed: `ok   ` or `FAIL ` in the log. */
  readonly ok: boolean;
  /**
   * What an observing command (`selection`, `views`, `invalid`, …) saw, one or more whole lines
   * each ending in a newline. The log has them before the step's own line, as the native shells
   * write them.
   */
  readonly observed?: string;
}

/** An app opened on one document. */
export interface Session {
  run(step: Step): Promise<StepResult>;

  /**
   * Runs the whole script inside the app, with the interpreter the native apps use, and returns
   * its log; only an in-process session has it, and the runner then uses it instead of `run`.
   */
  runScript?(script: string): Promise<string>;

  /** The document's text as the text pane shows it. */
  text(): Promise<string>;

  /** The last message the status bar showed, or an empty string. */
  status(): Promise<string>;

  close(): Promise<void>;
}

/** A way to run scenarios in one kind of app. */
export interface Adapter {
  /** `web`, `web-in-process`, `tauri-in-process`, … */
  readonly platform: string;
  /** The commands this adapter can perform; a scenario using another is not run yet. */
  readonly commands: ReadonlySet<string>;
  /** Starts the app on a document, as a fresh user would (no settings, no drafts). */
  open(document: string, scenario: string): Promise<Session>;

  /** Stops whatever `open` started that sessions share (a browser, a server). */
  close(): Promise<void>;
}
