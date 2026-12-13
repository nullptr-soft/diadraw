import { describe, expect, it } from 'vitest';
import type { Adapter, Session, StepResult } from '../src/adapter.ts';
import { runScenario } from '../src/runner.ts';
import type { Scenario, Step } from '../src/script.ts';

/** An app that does nothing but say which steps it was asked to perform. */
function fakeAdapter(
  commands: string[],
  perform: (step: Step) => StepResult,
): Adapter & { performed: string[] } {
  const performed: string[] = [];
  return {
    platform: 'fake',
    commands: new Set(commands),
    performed,
    async open(document: string): Promise<Session> {
      return {
        async run(step) {
          performed.push(step.line);
          return perform(step);
        },
        text: async () => document,
        status: async () => '',
        close: async () => {},
      };
    },
    close: async () => {},
  };
}

const scenario = (script: string, expected: string): Scenario => ({
  name: 'test',
  script,
  document: 'model {}\n',
  expected,
});

describe('runScenario', () => {
  it('writes the native shells log: observations before each step, then the text and status', async () => {
    const adapter = fakeAdapter(['select', 'selection'], (step) =>
      step.words[0] === 'selection'
        ? { ok: true, observed: 'selected: shop\n' }
        : { ok: step.words[1] === 'shop' },
    );
    const expected =
      'ok   select shop\nFAIL select nowhere\nselected: shop\nok   selection\n--- text\nmodel {}\n--- status\n\n';
    const result = await runScenario(
      adapter,
      scenario('select shop\nselect nowhere\nselection\n', expected),
    );
    expect(result.log).toBe(expected);
    expect(result.outcome).toBe('pass');
    expect(result.diff).toBe('');
  });

  it('fails with the difference when the log is not the expected one', async () => {
    const adapter = fakeAdapter(['select'], () => ({ ok: false }));
    const result = await runScenario(
      adapter,
      scenario('select shop\n', 'ok   select shop\n--- text\nmodel {}\n--- status\n\n'),
    );
    expect(result.outcome).toBe('fail');
    expect(result.diff).toContain('-ok   select shop\n+FAIL select shop');
  });

  it('takes the whole log from a session that runs scripts in process', async () => {
    const log = 'ok   select shop\n--- text\nmodel {}\n--- status\n\n';
    const ran: string[] = [];
    const adapter: Adapter = {
      platform: 'fake-in-process',
      commands: new Set(['select']),
      async open() {
        return {
          run: () => Promise.reject(new Error('runs whole scripts')),
          async runScript(script: string) {
            ran.push(script);
            return log;
          },
          text: async () => '',
          status: async () => '',
          close: async () => {},
        };
      },
      close: async () => {},
    };
    const result = await runScenario(adapter, scenario('select shop\n', log));
    expect(ran).toEqual(['select shop\n']);
    expect(result.outcome).toBe('pass');
  });

  it('does not run a scenario with a command the adapter cannot perform yet', async () => {
    const adapter = fakeAdapter(['select'], () => ({ ok: true }));
    const result = await runScenario(adapter, scenario('select shop\nfold 2\nfolds\n', ''));
    expect(result.outcome).toBe('not-runnable');
    expect(result.missing).toEqual(['fold', 'folds']);
    expect(adapter.performed).toEqual([]);
  });

  it('reports a run that threw', async () => {
    const adapter = fakeAdapter(['select'], () => {
      throw new Error('the page threw: boom');
    });
    const result = await runScenario(adapter, scenario('select shop\n', ''));
    expect(result.outcome).toBe('error');
    expect(result.error).toContain('boom');
  });
});
