import { describe, expect, it } from 'vitest';
import type { Command } from './commands';
import {
  commandEnabled,
  commandMenus,
  commandsWithout,
  menusOf,
  parseCommands,
  sentenceCase,
  shortcutText,
} from './commands';

const SAMPLE =
  '// a comment\n' +
  'skipped\tdo\tBefore Any Menu\t-\talways\tall\t-\n' +
  '\n' +
  '# File\n' +
  'open\tdo\tOpen…\tPrimary+O\talways\tall\t-\n' +
  '---\n' +
  '---\n' +
  '  save \t do \t Save \t Primary+S \t always \t mac, web \t Save it \r\n' +
  '# Edit\n' +
  "grid\tswitch\tShow Grid\tPrimary+'\talways\tall\tThe grid\n" +
  'help\tdo\tHelp\tF1 | mac Primary+? | windows Shift+F1\tone-element\tgtk\t-\n' +
  '# Empty\n' +
  '---\n';

const ALL = ['mac', 'gtk', 'windows', 'web'] as const;

const command = (o: Partial<Command> & Pick<Command, 'id'>): Command => ({
  kind: 'run',
  label: 'X',
  shortcut: '',
  macShortcut: '',
  windowsShortcut: '',
  when: 'always',
  apps: ALL,
  tip: '',
  ...o,
});

describe('parseCommands', () => {
  it('reads menus, groups and commands', () => {
    expect(parseCommands(SAMPLE)).toEqual([
      {
        title: 'File',
        groups: [
          [command({ id: 'open', label: 'Open…', shortcut: 'Primary+O' })],
          [
            command({
              id: 'save',
              label: 'Save',
              shortcut: 'Primary+S',
              apps: ['mac', 'web'],
              tip: 'Save it',
            }),
          ],
        ],
      },
      {
        title: 'Edit',
        groups: [
          [
            command({
              id: 'grid',
              kind: 'toggle',
              label: 'Show Grid',
              shortcut: "Primary+'",
              tip: 'The grid',
            }),
            command({
              id: 'help',
              label: 'Help',
              shortcut: 'F1',
              macShortcut: 'Primary+?',
              windowsShortcut: 'Shift+F1',
              when: 'one-element',
              apps: ['gtk'],
            }),
          ],
        ],
      },
    ]);
  });

  it('skips malformed lines and duplicate ids', () => {
    const bad =
      '# File\n' +
      'a\tdo\tA\t-\talways\tall\n' + // six fields
      'b\tdo\tB\t-\talways\tall\t-\textra\n' + // eight fields
      'c\tpress\tC\t-\talways\tall\t-\n' + // unknown kind
      'c2\ttoString\tC\t-\talways\tall\t-\n' + // not a kind, though every object has it
      'd\tdo\tD\t-\tsometimes\tall\t-\n' + // unknown condition
      'e\tdo\tE\t-\talways\tlinux\t-\n' + // unknown app
      'f\tdo\tF\tPrimary+Space\talways\tall\t-\n' + // unknown key
      'g\tdo\tG\tMeta+G\talways\tall\t-\n' + // unknown modifier
      'h\tdo\tH\tPrimary+\talways\tall\t-\n' + // no key
      'i\tdo\tI\tF13\talways\tall\t-\n' + // past F12
      'l\tdo\tL\tF01\talways\tall\t-\n' + // a leading 0
      'j\tdo\tJ\t- | mac -\talways\tall\t-\n' + // a Mac shortcut of none
      'm\tdo\tM\tF3 | mac F4 | mac F5\talways\tall\t-\n' + // the Mac's twice
      'n\tdo\tN\tF3 | linux F4\talways\tall\t-\n' + // an app with no shortcut of its own
      'o\tdo\tO\tF3 | windows\talways\tall\t-\n' + // no keys after the app
      'p\tdo\tP\t- | windows -\talways\tall\t-\n' + // none where there is none anyway
      '\tdo\tNo Id\t-\talways\tall\t-\n' + // no id: trimmed, it has six fields
      'k\tdo\t\t-\talways\tall\t-\n' + // no label
      'ok\tdo\tOK\tF12\talways\tall\t-\n' +
      'ok\tdo\tAgain\t-\talways\tall\t-\n'; // the same id again
    const menus = parseCommands(bad);
    expect(menus.map((m) => m.groups.map((g) => g.map((c) => c.label)))).toEqual([[['OK']]]);
  });
});

describe('shortcutText', () => {
  const with_ = (shortcut: string, macShortcut = '') => command({ id: 'x', shortcut, macShortcut });
  it('writes shortcuts as a Mac and a PC show them', () => {
    expect(shortcutText(with_('Primary+Shift+Z'), 'mac')).toBe('⇧⌘Z');
    expect(shortcutText(with_('Primary+Shift+Z'), 'pc')).toBe('Ctrl+Shift+Z');
    expect(shortcutText(with_('Primary+Alt+='), 'mac')).toBe('⌥⌘=');
    expect(shortcutText(with_('Shift+Alt+F'), 'pc')).toBe('Shift+Alt+F');
    expect(shortcutText(with_('Primary+Plus'), 'pc')).toBe('Ctrl++');
    expect(shortcutText(with_('Primary+Minus'), 'mac')).toBe('⌘−');
    expect(shortcutText(with_('Ctrl+Alt+P'), 'mac')).toBe('⌃⌥P');
    expect(shortcutText(with_('F1', 'Primary+?'), 'mac')).toBe('⌘?');
    expect(shortcutText(with_('Alt+Up'), 'mac')).toBe('⌥↑');
    expect(shortcutText(with_('Alt+Down'), 'pc')).toBe('Alt+↓');
    expect(shortcutText(with_('F1', 'Primary+?'), 'pc')).toBe('F1');
    expect(shortcutText(with_(''), 'mac')).toBe('');
    expect(shortcutText(with_('Primary+Alt+=', '-'), 'mac')).toBe('');
    expect(shortcutText(with_('Primary+Alt+=', '-'), 'pc')).toBe('Ctrl+Alt+=');
  });
});

describe('sentenceCase', () => {
  it('lowers the Title Case words after the first', () => {
    expect(sentenceCase('Size to Fit Content')).toBe('Size to fit content');
    expect(sentenceCase('Import Without draw.io Properties…')).toBe(
      'Import without draw.io properties…',
    );
    expect(sentenceCase('About DiaDraw')).toBe('About DiaDraw');
    expect(sentenceCase('Export SVG')).toBe('Export SVG');
    expect(sentenceCase('Report a Bug…')).toBe('Report a bug…');
    expect(sentenceCase('Undo')).toBe('Undo');
    expect(sentenceCase('')).toBe('');
  });
});

describe('commandEnabled', () => {
  it('enables by the selection', () => {
    const none = { elements: 0, lines: 0 };
    expect(commandEnabled('always', none)).toBe(true);
    expect(commandEnabled('one-element', { ...none, elements: 1 })).toBe(true);
    expect(commandEnabled('one-element', { ...none, elements: 2 })).toBe(false);
    expect(commandEnabled('one-element', { elements: 1, lines: 1 })).toBe(false);
    expect(commandEnabled('one-element', { ...none, elementAtCursor: true })).toBe(true);
    expect(commandEnabled('one-element', { elements: 2, lines: 0, elementAtCursor: true })).toBe(
      false,
    );
    expect(commandEnabled('elements', { elements: 3, lines: 1 })).toBe(true);
    expect(commandEnabled('elements', { elements: 0, lines: 1 })).toBe(false);
    expect(commandEnabled('shapes', { ...none, elements: 1 })).toBe(true);
    expect(commandEnabled('shapes', { ...none, groups: 1 })).toBe(true);
    expect(commandEnabled('shapes', { elements: 0, lines: 1 })).toBe(false);
    expect(commandEnabled('groups', { ...none, groups: 2 })).toBe(true);
    expect(commandEnabled('groups', { elements: 1, lines: 1 })).toBe(false);
    expect(commandEnabled('one-line', { elements: 0, lines: 1 })).toBe(true);
    expect(commandEnabled('one-line', { elements: 1, lines: 1 })).toBe(false);
    expect(commandEnabled('views', none)).toBe(false);
    expect(commandEnabled('views', { ...none, views: 2 })).toBe(true);
  });
});

describe('the built-in table', () => {
  it('reads whole', () => {
    expect(commandMenus.map((m) => m.title)).toEqual(['File', 'Edit', 'View', 'Help']);
    expect(commandMenus.flatMap((m) => m.groups.flat().map((c) => c.id))).toEqual([
      'new',
      'open',
      'import',
      'import-without-drawio-properties',
      'examples',
      'save',
      'save-as',
      'cloud',
      'export',
      'share',
      'undo',
      'redo',
      'add-shape',
      'rename-element',
      'add-port',
      'add-provided-interface',
      'add-required-interface',
      'switch-interface',
      'fit',
      'layer',
      'place-by-layout',
      'remove-from-view',
      'group',
      'ungroup',
      'move-up',
      'move-down',
      'move-in',
      'move-out',
      'draw-connectors',
      'draw-line',
      'remove-import-properties',
      'clear-canvas',
      'format',
      'indent-size',
      'wrap-properties',
      'check-notation',
      'group-statements',
      'text-pane',
      'properties-panel',
      'pin',
      'grid',
      'grid-size',
      'guides',
      'zoom-in',
      'zoom-out',
      'zoom-actual',
      'zoom-fit',
      'new-view',
      'new-scenario',
      'rename-view',
      'remove-view',
      'open-inside',
      'present',
      'tutorials',
      'help-pages',
      'help',
      'report-bug',
      'send-feedback',
      'about',
    ]);
  });

  it('gives the web app only its own commands, and names the ones it has no action for', () => {
    const web = menusOf('web').flatMap((m) => m.groups.flat().map((c) => c.id));
    expect(web).toContain('share');
    expect(web).not.toContain('save-as');
    expect(commandsWithout('web', (id) => id !== 'undo' && id !== 'export')).toEqual(['undo']);
  });
});
