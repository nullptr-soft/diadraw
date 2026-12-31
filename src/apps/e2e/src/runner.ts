/**
 * Runs a scenario through an adapter and writes the same log as the native shells' interpreters:
 * `ok   <line>` or `FAIL <line>` per step (after what an observing step saw), then the text and
 * the status. A scenario passes when its log is the `.expected` one, byte for byte.
 */
import type { Adapter } from './adapter.ts';
import { lineDiff } from './diff.ts';
import { commandOf, parseScript, type Scenario } from './script.ts';

/**
 * How a scenario ended. `fail` is a log that differs from the expected one; `error` is a run that
 * broke.
 */
export type Outcome = 'pass' | 'fail' | 'not-runnable' | 'error';

/** The result of one scenario on one platform. */
export interface ScenarioResult {
  readonly name: string;
  readonly outcome: Outcome;
  /** The log written; empty when the scenario was not run. */
  readonly log: string;
  /** Where the log differs from the expected one (a unified-style diff), when it does. */
  readonly diff: string;
  /** The commands the adapter cannot perform yet, when the scenario was not run for them. */
  readonly missing: readonly string[];
  /** What went wrong when the run itself failed (the app did not start, a step threw). */
  readonly error?: string;
  readonly seconds: number;
}

/** The commands of `scenario` that `adapter` cannot perform, in the order they first appear. */
export function missingCommands(adapter: Adapter, scenario: Scenario): string[] {
  const missing = new Set<string>();
  for (const step of parseScript(scenario.script)) {
    const command = commandOf(step);
    if (!adapter.commands.has(command)) {
      missing.add(command);
    }
  }
  return [...missing];
}

/**
 * Runs a scenario on a freshly opened document and compares its log with the expected one. Never
 * throws: a broken run is a result too.
 */
export async function runScenario(adapter: Adapter, scenario: Scenario): Promise<ScenarioResult> {
  const started = performance.now();
  const seconds = () => Math.round((performance.now() - started) / 100) / 10;
  const missing = missingCommands(adapter, scenario);
  if (missing.length) {
    return { name: scenario.name, outcome: 'not-runnable', log: '', diff: '', missing, seconds: 0 };
  }
  let log = '';
  try {
    const session = await adapter.open(scenario.document, scenario.name);
    try {
      if (session.runScript) {
        log = await session.runScript(scenario.script);
      } else {
        for (const step of parseScript(scenario.script)) {
          const result = await session.run(step);
          log += (result.observed ?? '') + (result.ok ? 'ok   ' : 'FAIL ') + step.line + '\n';
        }
        log +=
          '--- text\n' + (await session.text()) + '--- status\n' + (await session.status()) + '\n';
      }
    } finally {
      await session.close();
    }
  } catch (error) {
    return {
      name: scenario.name,
      outcome: 'error',
      log,
      diff: '',
      missing,
      error: error instanceof Error ? (error.stack ?? error.message) : String(error),
      seconds: seconds(),
    };
  }
  const diff = log === scenario.expected ? '' : lineDiff(scenario.expected, log);
  return {
    name: scenario.name,
    outcome: diff ? 'fail' : 'pass',
    log,
    diff,
    missing,
    seconds: seconds(),
  };
}
