/**
 * The shared gesture scripts (src/apps/shell-tests): one command per line, words split on white
 * space, blank lines and lines starting with `#` skipped, as the apps' in-process interpreter
 * reads them (`run_script` in src/canvas/src/script.cpp; the macOS and WinUI apps still have their
 * own, `runScript:` in DDDocument+Scripts.mm and `run_script` in the WinUI window).
 */
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';

/** One command of a script. */
export interface Step {
  /** The line as written, which the log repeats after `ok   ` or `FAIL `. */
  readonly line: string;
  /** The line's words: the command, then its arguments. */
  readonly words: readonly string[];
}

/** The steps of a script, in order. */
export function parseScript(text: string): Step[] {
  const steps: Step[] = [];
  for (const line of text.split('\n')) {
    const words = line.split(/\s+/).filter((w) => w !== '');
    if (words.length === 0 || words[0]!.startsWith('#')) {
      continue;
    }
    steps.push({ line, words });
  }
  return steps;
}

/** The step's command (`select`, `drag`, …). */
export function commandOf(step: Step): string {
  return step.words[0]!;
}

/** The words from `from` on, joined by single spaces, as the native interpreters' `rest`. */
export function restOf(step: Step, from: number): string {
  return step.words.slice(from).join(' ');
}

/** What a script field value means: `\n` is a new line. */
export function fieldValue(step: Step, from: number): string {
  return restOf(step, from).replaceAll('\\n', '\n');
}

/** A scenario: a script, the document it starts from, and the log every app must write. */
export interface Scenario {
  readonly name: string;
  readonly script: string;
  readonly document: string;
  readonly expected: string;
}

/** The scenarios in `dir`, by name; `only` keeps the ones named. */
export function loadScenarios(dir: string, only: readonly string[] = []): Scenario[] {
  const names = readdirSync(dir)
    .filter((f) => f.endsWith('.script'))
    .map((f) => f.slice(0, -'.script'.length))
    .sort();
  const unknown = only.filter((n) => !names.includes(n));
  if (unknown.length) {
    throw new Error(`no such scenario: ${unknown.join(', ')}`);
  }
  return names
    .filter((n) => only.length === 0 || only.includes(n))
    .map((name) => {
      // A script's own <name>.draw when it has one, else the shared gestures.draw (as run.sh).
      const own = join(dir, `${name}.draw`);
      return {
        name,
        script: readFileSync(join(dir, `${name}.script`), 'utf8'),
        document: readFileSync(existsSync(own) ? own : join(dir, 'gestures.draw'), 'utf8'),
        expected: readFileSync(join(dir, `${name}.expected`), 'utf8'),
      };
    });
}
