// @vitest-environment happy-dom
import { describe, it, expect } from 'vitest';
import { render } from 'lit';
import { menuBar, type MenuBarState, presentationBar } from './menu-bar';
import { bindings } from './shortcuts';
import { exampleList, exportOptions } from './editor-dialog';

function header(changes: Partial<MenuBarState> = {}) {
  const root = document.createElement('div');
  render(
    menuBar({
      version: '0.0.23',
      fileLabel: 'Store',
      fileTitle: 'Store',
      dirty: false,
      status: '',
      selection: { elements: 0, relationships: 0 },
      grid: { show: true, size: 20 },
      zoom: 1,
      panes: { properties: false },
      views: ['Overview'],
      current: 'Overview',
      mode: 'Split',
      theme: 'System',
      pinned: false,
      history: { undo: false, redo: false },
      source: false,
      fix: false,
      paste: false,
      keys: bindings,
      ...changes,
    }),
    root,
  );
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
      ['fit', 'open-inside'],
      ['diagram-views'],
      ['rename-diagram', 'diagram-properties', 'clear-canvas'],
    ]);
    expect(groups('diagram-views')).toEqual([
      ['view:Overview'],
      ['view-action:new', 'view-action:scenario'],
      ['view-action:rename', 'view-action:remove'],
    ]);
  });

  it('enables Switch interface only on a provided or required connection', () => {
    const disabled = (changes: Partial<MenuBarState>) =>
      header(changes).querySelector<HTMLButtonElement>('[data-action=switch-interface]')!.disabled;
    const selection = { elements: 0, relationships: 1 };
    expect(disabled({ selection: { elements: 1, relationships: 0 } })).toBe(true);
    expect(disabled({ selection })).toBe(true);
    expect(disabled({ selection, interfaceLine: true })).toBe(false);
  });

  it('enables Remove from this view only with a shape selected', () => {
    const disabled = (elements: number, relationships: number) =>
      header({ selection: { elements, relationships } }).querySelector<HTMLButtonElement>(
        '[data-action=remove-from-view]',
      )!.disabled;
    expect(disabled(0, 0)).toBe(true);
    expect(disabled(0, 1)).toBe(true);
    expect(disabled(2, 1)).toBe(false);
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
    render(exportOptions('<svg/>'), root);
    expect(root.querySelectorAll('[name=format] option')).toHaveLength(5);
    expect(root.querySelectorAll('[name=include] option')).toHaveLength(2);
  });
});
