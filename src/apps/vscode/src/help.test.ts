import { readFileSync } from 'node:fs';
import { expect, it, vi } from 'vitest';
import { interactionGuide } from './interaction-guide';

it('keeps canvas gestures and replaces workbench shortcuts for Mac and PC', () => {
  for (const [platform, duplicate] of [
    ['MacIntel', '⌘D'],
    ['win32', 'Ctrl+D'],
    ['linux', 'Ctrl+D'],
  ] as const) {
    const keys = interactionGuide(platform).flatMap((section) =>
      section.entries.map((entry) => entry.keys),
    );
    expect(keys).toEqual(
      expect.arrayContaining([duplicate, 'Shift+A', 'F2', 'Properties', 'Drag the dot']),
    );
    expect(keys).not.toContain('Ctrl+B');
    expect(keys).not.toContain('⌘B');
  }
});

it('packages a usable media file and command for every walkthrough step', () => {
  const { contributes } = JSON.parse(
    readFileSync(new URL('../package.json', import.meta.url), 'utf8'),
  );
  expect(
    contributes.menus['view/title'].map(({ command }: { command: string }) => command),
  ).toEqual(['diadraw.newDiagram', 'diadraw.openDiagram', 'diadraw.openExample', 'diadraw.help']);
  const commands = contributes.commands.map(({ command }: { command: string }) => command);
  for (const step of contributes.walkthroughs[0].steps) {
    const id = /\(command:([\w.]+)\)/.exec(step.description)?.[1];
    expect(commands).toContain(id);
    expect(step.completionEvents).toContain('onCommand:' + id);
    expect(readFileSync(new URL('../' + step.media.markdown, import.meta.url), 'utf8')).toContain(
      '## ',
    );
  }
});

it('opens only the selected GitHub form and keeps About local until a choice is made', async () => {
  const commands = new Map<string, () => Promise<void>>();
  const openExternal = vi.fn().mockResolvedValue(true);
  const showInformationMessage = vi.fn().mockResolvedValue(undefined);
  vi.doMock('vscode', () => ({
    commands: { registerCommand: (id: string, run: () => Promise<void>) => commands.set(id, run) },
    env: { openExternal },
    version: '1.120.0',
    Uri: { parse: (link: string) => new URL(link) },
    window: { showInformationMessage },
  }));
  const { registerHelp } = await import('./help');
  registerHelp(
    {
      extension: { packageJSON: { version: '0.0.1' } },
      subscriptions: [],
    } as unknown as import('vscode').ExtensionContext,
    () => false,
  );
  await commands.get('diadraw.about')!();
  expect(showInformationMessage).toHaveBeenCalledWith(
    'DiaDraw for VS Code',
    expect.objectContaining({ modal: true, detail: expect.stringContaining('0.0.1') }),
    'Extension Details',
    'Credits',
  );
  expect(openExternal).not.toHaveBeenCalled();
  for (const [command, file] of [
    ['reportBug', 'bug_report.yml'],
    ['feedback', 'feedback.yml'],
  ]) {
    await commands.get('diadraw.' + command)!();
    const url = openExternal.mock.lastCall![0] as URL;
    expect(url.host).toBe('github.com');
    expect(Object.fromEntries(url.searchParams)).toEqual({
      template: file,
      app: 'VS Code',
      version: '0.0.1',
      os: expect.stringContaining('1.120.0'),
    });
  }
  vi.doUnmock('vscode');
});
