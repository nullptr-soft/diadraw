// @vitest-environment happy-dom
import { describe, it, expect } from 'vitest';
import { render } from 'lit';
import { menuBar, type MenuBarState, menuModel, presentationBar } from './menu-bar';
import { bindings } from './shortcuts';
import { exampleList, exportOptions } from './editor-dialog';

const TUTORIALS: MenuBarState['tutorials'] = [
  { id: 'tour', title: 'Take the tour', about: 'Text and canvas edit one model', done: true },
  { id: 'views', title: 'One model, many views', about: 'Adding a view', done: false },
];

/** The state of the menus with nothing selected, and `changes` over it. */
const state = (changes: Partial<MenuBarState> = {}): MenuBarState => ({
  version: '0.0.23',
  fileLabel: 'Store',
  fileTitle: 'Store',
  dirty: false,
  status: '',
  selection: { elements: 0, relationships: 0, groups: 0, decorations: 0 },
  grid: { show: true, size: 20 },
  guides: true,
  zoom: 1,
  panes: { properties: false },
  views: ['Overview'],
  writtenViews: ['Overview'],
  current: 'Overview',
  mode: 'Split',
  theme: 'System',
  pinned: false,
  history: { undo: false, redo: false },
  source: false,
  fix: false,
  paste: false,
  keys: bindings,
  tutorials: TUTORIALS,
  ...changes,
});

function header(changes: Partial<MenuBarState> = {}) {
  const root = document.createElement('div');
  render(menuBar(state(changes)), root);
  return root;
}

describe('Editor menus', () => {
  it('offers the same five menus on desktop and compact layouts', () => {
    const root = header();
    for (const selector of ['.menus button', '[data-menu-for=main] button']) {
      expect(
        [...root.querySelectorAll<HTMLButtonElement>(selector)].map((b) => b.dataset.menu),
      ).toEqual(['file', 'edit', 'view', 'diagram', 'help']);
    }
    expect(
      [...root.querySelectorAll<HTMLButtonElement>('.quick button')].map((b) => b.dataset.action),
    ).toEqual(['present', 'share', 'export']);
    expect(root.querySelector('[aria-label="Unsaved changes"]')).toBeNull();
    expect(
      header({ dirty: true }).querySelector('[aria-label="Unsaved changes"]')?.textContent,
    ).toBe('*');
  });

  it('marks the active workspace, theme and view and protects the last view', () => {
    const root = header();
    for (const value of ['System', 'Split', 'Overview']) {
      expect(root.querySelector(`[data-value="${value}"][aria-checked=true]`)).not.toBeNull();
    }
    for (const [menu, value] of Object.entries({
      workspace: 'Split',
      theme: 'System',
      'diagram-views': 'Overview',
      'grid-size': '20 px',
    })) {
      expect(root.querySelector(`[data-menu="${menu}"] .submenu-value`)?.textContent).toBe(value);
    }
    expect(root.querySelector('[data-value=remove]:disabled')).not.toBeNull();
    expect(root.querySelector('[data-action=quick-fix]:disabled')).not.toBeNull();
    expect(
      header({ source: true, fix: true }).querySelector('[data-action=quick-fix]:disabled'),
    ).toBeNull();
  });

  it('groups the Diagram menu by what each command acts on, with every view command under Views', () => {
    const root = header();
    const groups = (menu: string) => {
      const out: string[][] = [[]];
      for (const child of root.querySelector(`[data-menu-for="${menu}"]`)!.children) {
        if (child.tagName === 'HR') {
          out.push([]);
        } else {
          const b = child as HTMLButtonElement;
          out
            .at(-1)!
            .push(
              b.dataset.menu ??
                `${b.dataset.action}${b.dataset.value ? `:${b.dataset.value}` : ''}`,
            );
        }
      }
      return out;
    };
    expect(groups('diagram')).toEqual([
      ['add-shape', 'add-port', 'add-provided-interface', 'add-required-interface'],
      ['connect', 'draw-connectors', 'reverse', 'style', 'switch-interface'],
      ['fit', 'layer', 'place-by-layout', 'open-inside'],
      ['diagram-views'],
      ['rename-diagram', 'diagram-properties', 'remove-import-properties', 'clear-canvas'],
    ]);
    expect(groups('diagram-views')).toEqual([
      ['view:Overview'],
      ['view-action:new', 'view-action:scenario'],
      ['view-action:rename', 'view-action:up', 'view-action:down', 'view-action:remove'],
    ]);
  });

  it('enables Switch interface only on a provided or required connection', () => {
    const disabled = (changes: Partial<MenuBarState>) =>
      header(changes).querySelector<HTMLButtonElement>('[data-action=switch-interface]')!.disabled;
    const selection = { elements: 0, relationships: 1, groups: 0, decorations: 0 };
    expect(
      disabled({ selection: { elements: 1, relationships: 0, groups: 0, decorations: 0 } }),
    ).toBe(true);
    expect(disabled({ selection })).toBe(true);
    expect(disabled({ selection, interfaceLine: true })).toBe(false);
  });

  it('enables Size to fit with shapes selected, or a note', () => {
    const disabled = (changes: Partial<MenuBarState>) =>
      header(changes).querySelector<HTMLButtonElement>('[data-menu-for=diagram] [data-action=fit]')!
        .disabled;
    const selection = { elements: 0, relationships: 0, groups: 0, decorations: 0 };
    expect(disabled({ selection })).toBe(true);
    expect(disabled({ selection, fittable: true })).toBe(false);
    expect(
      disabled({ selection: { elements: 2, relationships: 0, groups: 0, decorations: 0 } }),
    ).toBe(false);
  });

  it('lists the layer commands for the selection, then for each tag it shares', () => {
    const items = (layers: MenuBarState['layers']) =>
      [
        ...header({ layers: layers! }).querySelectorAll<HTMLButtonElement>(
          '[data-menu-for=layer] button',
        ),
      ].map((b) => [
        b.dataset.value,
        b.disabled ? b.title : b.getAttribute('aria-checked') === 'true' ? 'on' : 'off',
      ]);
    expect(items([])).toEqual([
      ['first', 'Select a shape first'],
      ['last', 'Select a shape first'],
      ['same', 'Select a shape first'],
    ]);
    const layers = [
      { command: 'first', on: false },
      { command: 'last', on: true },
      { command: 'same', on: false, problem: 'Select two' },
      { command: 'release', on: false },
      { command: 'last', tag: 'a b', on: true },
    ] as const;
    expect(items(layers)).toEqual([
      ['first', 'off'],
      ['last', 'on'],
      ['same', 'Select two'],
      ['last a b', 'on'],
    ]);
    const release = (changes: Partial<MenuBarState>) =>
      header(changes).querySelector<HTMLButtonElement>('[data-action=place-by-layout]')!;
    expect(release({ layers }).disabled).toBe(false);
    expect(release({}).disabled).toBe(true);
  });

  it('enables what goes with the shapes, the lines and the groups selected', () => {
    const enabled = (
      elements: number,
      relationships: number,
      groups: number,
      decorations = 0,
      source = false,
    ) => {
      const root = header({ selection: { elements, relationships, groups, decorations }, source });
      return ['delete', 'remove-from-view', 'group', 'ungroup', 'rename', 'edit-label'].filter(
        (id) =>
          !root.querySelector<HTMLButtonElement>(`[data-menu-for=edit] [data-action=${id}]`)!
            .disabled,
      );
    };
    expect(enabled(0, 0, 0)).toEqual([]);
    expect(enabled(0, 1, 0)).toEqual(['delete', 'edit-label']);
    expect(enabled(1, 0, 0)).toEqual([
      'delete',
      'remove-from-view',
      'group',
      'rename',
      'edit-label',
    ]);
    expect(enabled(2, 1, 0)).toEqual(['delete', 'remove-from-view', 'group']);
    expect(enabled(0, 0, 1)).toEqual([
      'delete',
      'remove-from-view',
      'group',
      'ungroup',
      'rename',
      'edit-label',
    ]);
    expect(enabled(1, 0, 1)).toEqual(['delete', 'remove-from-view', 'group', 'ungroup']);
    // A note beside it: there is no one title to edit.
    expect(enabled(0, 0, 1, 1)).toEqual(['delete', 'remove-from-view', 'group', 'ungroup']);
    // Beside an element or a line it leaves that the one to edit.
    expect(enabled(1, 0, 0, 1)).toContain('rename');
    expect(enabled(0, 1, 0, 1)).toContain('edit-label');
    // In the text, their keys and the menu are not for what the canvas has selected.
    const inText = enabled(1, 0, 1, 0, true);
    expect(inText).not.toContain('group');
    expect(inText).not.toContain('ungroup');
  });

  it('enables in Edit › Order the ways the element can move, and shows their keys', () => {
    const order = (changes: Partial<MenuBarState>) => [
      ...header({ keys: bindings, ...changes }).querySelectorAll<HTMLButtonElement>(
        '[data-menu-for=order] [data-action]',
      ),
    ];
    const enabled = (changes: Partial<MenuBarState>) =>
      order(changes)
        .filter((b) => !b.disabled)
        .map((b) => b.dataset.action);
    expect(enabled({})).toEqual([]);
    expect(enabled({ reorders: ['up', 'in'] })).toEqual(['move-up', 'move-in']);
    expect(enabled({ reorders: ['down', 'out'] })).toEqual(['move-down', 'move-out']);
    // In the text, Alt+↑ and Alt+↓ move its lines.
    expect(enabled({ reorders: ['up', 'down'], source: true })).toEqual([]);
    expect(order({}).map((b) => b.querySelector('.key')?.textContent)).toEqual([
      'Alt+↑',
      'Alt+↓',
      undefined,
      undefined,
    ]);
  });

  it('lists the tutorials under Help, ticks the finished ones, and links no website tutorial', () => {
    const root = header();
    const help = [...root.querySelectorAll<HTMLElement>('[data-menu-for=help] > *')].map((entry) =>
      entry.tagName === 'HR' ? '-' : (entry.querySelector('.text')?.textContent ?? ''),
    );
    expect(help).toEqual([
      'Tutorials',
      '-',
      'Concepts',
      'Language',
      'Guide',
      'Libraries',
      'Mouse and keyboard',
      '-',
      'Report a bug…',
      'Give feedback…',
      '-',
      'About DiaDraw',
    ]);
    const opener = root.querySelector<HTMLButtonElement>('[data-menu-for=help] [data-menu]')!;
    expect(opener.dataset.menu).toBe('tutorials');
    expect(opener.getAttribute('aria-haspopup')).toBe('menu');
    const items = [...root.querySelectorAll<HTMLButtonElement>('[data-menu-for=tutorials] button')];
    expect(
      items.map((b) => [b.id, b.dataset.action, b.dataset.value, b.textContent?.trim(), b.title]),
    ).toEqual([
      [
        'action.tutorial-tour',
        'take-tutorial',
        'tour',
        'Take the tour',
        'Text and canvas edit one model. Finished.',
      ],
      ['action.tutorial-views', 'take-tutorial', 'views', 'One model, many views', 'Adding a view'],
    ]);
    // The tick is a mark beside a command, not a switch: the items stay plain menu items.
    expect(items.map((b) => b.getAttribute('role'))).toEqual(['menuitem', 'menuitem']);
    expect(items.map((b) => b.querySelector('.check')?.childElementCount)).toEqual([1, 0]);
  });

  it('moves the view shown past the one beside it, where the text writes both', () => {
    const views = ['Login', 'Overview', 'People'];
    /** Which of the two commands Diagram › Views offers with `current` shown. */
    const ways = (current: string) =>
      ['up', 'down'].filter((way) => {
        const root = header({ views, writtenViews: ['Overview', 'People'], current });
        return !root.querySelector<HTMLButtonElement>(
          `[data-menu-for="diagram-views"] [data-action="view-action"][data-value="${way}"]`,
        )!.disabled;
      });
    expect(ways('Overview')).toEqual(['down']);
    expect(ways('People')).toEqual(['up']);
    // The text does not write the view of a scenario.
    expect(ways('Login')).toEqual([]);
  });

  it('removes the scenario that the view shown draws, and views that the text writes', () => {
    /** The commands of Diagram › Views that remove something, for what is shown. */
    const removals = (changes: Partial<MenuBarState>) =>
      [
        ...header(changes).querySelectorAll<HTMLButtonElement>(
          '[data-menu-for="diagram-views"] [data-value^="remove"]',
        ),
      ].map((b) => `${b.dataset.value}${b.disabled ? ' off' : ''}`);
    const views = ['Login', 'Overview', 'People'];
    const writtenViews = ['Overview', 'People'];
    expect(removals({ views, writtenViews, current: 'People' })).toEqual(['remove']);
    expect(removals({ views, writtenViews, current: 'Login', scenario: 'Login' })).toEqual([
      'remove off',
      'remove-scenario',
    ]);
    expect(removals({ views: ['Login', 'Overview'], current: 'Overview' })).toEqual(['remove off']);
  });

  it('gives the desktop app the same list, as a submenu of Help', () => {
    const models = menuModel(state());
    const help = models.find((m) => m.name === 'help')!;
    expect(help.entries[0]).toMatchObject({
      kind: 'submenu',
      name: 'tutorials',
      label: 'Tutorials',
    });
    expect(help.entries.some((e) => e.kind === 'item' && e.action === 'tour')).toBe(false);
    expect(
      help.entries.flatMap((e) => (e.kind === 'item' && e.action === 'help-page' ? [e.label] : [])),
    ).toEqual(['Concepts', 'Language', 'Guide', 'Libraries']);
    expect(models.find((m) => m.name === 'tutorials')?.entries).toEqual([
      {
        kind: 'item',
        action: 'take-tutorial',
        label: 'Take the tour',
        options: {
          value: 'tour',
          id: 'tutorial-tour',
          title: 'Text and canvas edit one model. Finished.',
          done: true,
        },
      },
      {
        kind: 'item',
        action: 'take-tutorial',
        label: 'One model, many views',
        options: { value: 'views', id: 'tutorial-views', title: 'Adding a view', done: false },
      },
    ]);
  });

  it('ticks Snap to guides in the View menu while the guides are on', () => {
    const entry = (guides: boolean) =>
      header({ guides }).querySelector<HTMLButtonElement>(
        '[data-menu-for=view] [data-action=guides]',
      )!;
    expect(entry(true).getAttribute('aria-checked')).toBe('true');
    expect(entry(false).getAttribute('aria-checked')).toBe('false');
    expect(entry(true).querySelector('.text')?.textContent).toBe('Snap to guides');
  });

  it('keeps presentation arrows disabled for a single view', () => {
    const root = document.createElement('div');
    render(presentationBar(['Overview'], 'Overview'), root);
    expect(root.querySelectorAll('[data-action=present-step]:disabled')).toHaveLength(2);
  });

  it('shows the presentation zoom and whether it fits the view', () => {
    const root = document.createElement('div');
    const zoom = (level: number, fitted: boolean) => {
      render(presentationBar(['Overview'], 'Overview', level, fitted), root);
      const buttons = [...root.querySelectorAll<HTMLButtonElement>('[data-action=present-zoom]')];
      return buttons.map((b) => [b.dataset.value, b.textContent!.trim(), b.disabled]);
    };
    expect(zoom(0.5, true)).toEqual([
      ['out', '', false],
      ['fit', '50%', false],
      ['in', '', false],
    ]);
    expect(root.querySelector('.zoom-level')!.getAttribute('aria-pressed')).toBe('true');
    expect(zoom(8, false)[2]).toEqual(['in', '', true]);
    expect(root.querySelector('.zoom-level')!.getAttribute('aria-pressed')).toBe('false');
    expect(zoom(0.1, false)[0]).toEqual(['out', '', true]);
  });
});

describe('File dialogs', () => {
  it('offers the complete example library and export formats', () => {
    const root = document.createElement('div');
    render(exampleList(), root);
    expect(root.querySelectorAll('section')).toHaveLength(5);
    expect(root.querySelectorAll('button')).toHaveLength(17);
    render(exportOptions('<svg/>', 'Store'), root);
    expect(root.querySelector<HTMLInputElement>('[name=name]')!.value).toBe('Store');
    expect(root.querySelectorAll('[name=format] option')).toHaveLength(5);
    expect(root.querySelectorAll('[name=include] option')).toHaveLength(2);
  });
});
