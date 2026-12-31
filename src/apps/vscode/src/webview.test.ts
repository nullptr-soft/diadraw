// @vitest-environment happy-dom
import { pathToFileURL } from 'node:url';
import { createRequire } from 'node:module';
import { afterAll, beforeAll, expect, it, vi } from 'vitest';
import { readFileSync } from 'node:fs';
import { loadDiaDraw } from '@diadraw/wasm';
import type { DiagramCanvas } from '@diadraw/web/canvas';
import type { StepsPanel } from '@diadraw/web/steps-panel';
import { renderState } from './diagram';
import { previewHtml } from './preview';

const postMessage = vi.fn();
const setState = vi.fn();
const show = (data: object) => window.dispatchEvent(new MessageEvent('message', { data }));
const get = (id: string) => document.getElementById(id)!;
const state = {
  type: 'render',
  view: 'Two',
  views: ['One', 'Two'],
  file: 'shop.draw',
  drawing: {
    view: 'Two',
    viewBox: '0 0 300 200',
    nodes: { a: { x: 10, y: 15, width: 100, height: 40 } },
    edges: {},
    holders: [],
    closedToDrops: [],
    unturnable: [],
    containers: [],
    listed: [],
    rotations: {},
    ports: {},
    attached: [],
    interfaceSides: {},
    ends: {},
    elements: ['a'],
    relationships: [],
    outlines: {},
    placedEnds: {},
    rowTables: {},
    lanes: {},
    groups: [],
    decorations: [],
    sequence: null,
    content: '<g class="dd-node" data-id="a"></g>',
    turns: {},
    parents: {},
  },
  names: { a: 'First' },
  busy: false,
  open: false,
  revision: 1,
};

beforeAll(async () => {
  vi.stubGlobal('acquireVsCodeApi', () => ({ postMessage, getState: () => undefined, setState }));
  const moduleUrl = pathToFileURL(createRequire(import.meta.url).resolve('@diadraw/wasm'));
  const wasm = new URL('./core/diadraw.wasm', moduleUrl).href;
  document.body.innerHTML = previewHtml('test', 'test:', 'test:', wasm)
    .split('<body>')[1]!
    .split('<script')[0]!;
  // The headless DOM has no SVG viewport transform.
  Object.defineProperty(SVGElement.prototype, 'getScreenCTM', {
    configurable: true,
    value: () => null,
  });
  await import('./webview');
});

afterAll(() => vi.unstubAllGlobals());

it('shows source errors as text and disables export', () => {
  expect(postMessage).toHaveBeenCalledWith({ type: 'ready' });
  show({ ...state, drawing: undefined, error: 'line 1: <bad>', views: ['<bad>'] });
  expect(get('error').textContent).toBe('line 1: <bad>');
  expect(document.querySelector('bad')).toBeNull();
  expect((get('export') as HTMLButtonElement).disabled).toBe(true);
});

it('pages independently of the current view and ignores stale replies', () => {
  show(state);
  get('export').click();
  expect(document.querySelector('dialog')!.open).toBe(true);
  expect(get('target').textContent).toBe('shop-Two.svg');
  get('all').click();
  expect(get('save').textContent).toContain('Choose Folder');
  get('prev').click();
  expect(postMessage).toHaveBeenLastCalledWith({ type: 'page', view: 'One', revision: 1 });
  show({ type: 'page', view: 'One', revision: 0, svg: 'stale' });
  expect(get('proof').hidden).toBe(true);
  show({ type: 'page', view: 'One', revision: 1, svg: '<svg/>' });
  expect(get('proof').hidden).toBe(false);
  expect(get('view-name').textContent).toBe('Two');
  get('cancel').click();
  expect(document.querySelector('dialog')!.open).toBe(false);
});

it('opens from the command, retries after errors or cancellation, and closes on success', () => {
  show({ ...state, open: true });
  document.querySelector<HTMLButtonElement>('[data-format=pdf]')!.click();
  get('all').click();
  expect(get('summary').textContent).toBe('2 pages in one PDF');
  get('save').click();
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'export',
    format: 'pdf',
    all: true,
    revision: 1,
  });
  expect((get('save') as HTMLButtonElement).disabled).toBe(true);
  show({ type: 'done', error: 'Failed' });
  expect(get('problem').textContent).toBe('Failed');
  get('save').click();
  show({ type: 'done', saved: false });
  expect(document.querySelector('dialog')!.open).toBe(true);
  get('one').click();
  expect(get('target').textContent).toBe('shop-Two.pdf');
  get('save').click();
  show({ type: 'done', saved: true });
  expect(document.querySelector('dialog')!.open).toBe(false);
});

it('renders accessible nodes and sends gestures against the current revision', () => {
  show({ ...state, revision: 4 });
  const canvas = get('canvas');
  expect(canvas.shadowRoot!.querySelector('[role=treeitem]')?.getAttribute('aria-label')).toBe(
    'First',
  );
  const detail = { id: 'a', name: 'Renamed' };
  canvas.dispatchEvent(new CustomEvent('dd-rename', { detail }));
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'edit',
    revision: 4,
    action: 'rename',
    detail,
  });
  get('grid').click();
  expect(setState).toHaveBeenCalledWith({ grid: true, spacing: 10 });
  get('plus').click();
  expect(get('actual').textContent).toBe('125%');
  get('actual').click();
  expect(get('actual').textContent).toBe('100%');
  get('source').click();
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'source',
    revision: 4,
    selection: expect.any(Object),
  });
});

it('routes redo after focus returns and leaves input shortcuts to the browser', () => {
  show({ ...state, revision: 5 });
  const redo = () =>
    new KeyboardEvent('keydown', {
      key: 'z',
      shiftKey: true,
      metaKey: true,
      cancelable: true,
      bubbles: true,
    });
  const field = document.createElement('textarea');
  document.body.append(field);
  expect(field.dispatchEvent(redo())).toBe(true);
  field.remove();
  expect(document.body.dispatchEvent(redo())).toBe(false);
  expect(postMessage).toHaveBeenLastCalledWith({ type: 'redo', revision: 5 });
  get('export').click();
  expect(document.body.dispatchEvent(redo())).toBe(true);
  get('cancel').click();
});

it('routes shape shortcuts and VS Code commands to this canvas revision only', () => {
  show({ ...state, revision: 5, selection: { elements: ['a'], relationships: [] } });
  const canvas = get('canvas');
  const label = document.createElement('textarea');
  canvas.shadowRoot!.append(label);
  const key = (key: string, meta = false) =>
    new KeyboardEvent('keydown', {
      key,
      ctrlKey: !meta,
      metaKey: meta,
      bubbles: true,
      composed: true,
      cancelable: true,
    });
  for (const [letter, action] of [
    ['c', 'copyShapes'],
    ['x', 'cutShapes'],
    ['v', 'pasteShapes'],
    ['d', 'duplicateShapes'],
  ] as const) {
    expect(canvas.dispatchEvent(key(letter, true))).toBe(false);
    expect(postMessage).toHaveBeenLastCalledWith({
      type: 'clipboard',
      revision: 5,
      action,
      elements: ['a'],
    });
    expect(canvas.dispatchEvent(key(letter))).toBe(false);
    const count = postMessage.mock.calls.length;
    expect(label.dispatchEvent(key(letter))).toBe(true);
    show({ type: 'shapeCommand', revision: 4, action });
    expect(postMessage).toHaveBeenCalledTimes(count);
    show({ type: 'shapeCommand', revision: 5, action });
    expect(postMessage).toHaveBeenCalledTimes(count + 1);
  }
  label.remove();
  get('export').click();
  expect(canvas.dispatchEvent(key('v'))).toBe(true);
  get('cancel').click();
});

it('handles native clipboard events only while the canvas itself has focus', () => {
  show({ ...state, revision: 5, selection: { elements: ['a'], relationships: [] } });
  const canvas = get('canvas');
  const label = document.createElement('textarea');
  canvas.shadowRoot!.append(label);
  for (const type of ['copy', 'cut', 'paste']) {
    const event = () => new Event(type, { bubbles: true, cancelable: true, composed: true });
    canvas.focus();
    expect(canvas.dispatchEvent(event())).toBe(false);
    expect(postMessage).toHaveBeenLastCalledWith({
      type: 'clipboard',
      revision: 5,
      action: `${type}Shapes`,
      elements: ['a'],
    });
    label.focus();
    expect(canvas.dataset.vscodeContext).toBeUndefined();
    expect(label.dispatchEvent(event())).toBe(true);
    get('properties').focus();
    expect(canvas.dataset.vscodeContext).toContain('diadrawCanvas');
    expect(get('properties').dispatchEvent(event())).toBe(true);
  }
  label.remove();
});

it('returns from a native picker to the canvas without stealing focus from Export', async () => {
  show(state);
  get('properties').focus();
  show({ type: 'focusCanvas' });
  await new Promise(requestAnimationFrame);
  expect(document.activeElement).toBe(get('canvas'));
  get('export').click();
  show({ type: 'focusCanvas' });
  await new Promise(requestAnimationFrame);
  expect(document.activeElement).not.toBe(get('canvas'));
  get('cancel').click();
});

it('targets a secondary click without starting a drag or narrowing the selection', () => {
  const multiple = { elements: ['a', 'b'], relationships: [] };
  const drawing = {
    ...state.drawing,
    nodes: { ...state.drawing.nodes, b: state.drawing.nodes.a },
    elements: ['a', 'b'],
    content:
      state.drawing.content +
      '<g class="dd-node" data-id="b"></g><g class="dd-edge" data-id="ab"></g>',
  };
  show({ ...state, revision: 6, drawing, selection: multiple });
  const canvas = get('canvas') as DiagramCanvas;
  const click = (selector: string) => {
    canvas.shadowRoot!.querySelector(selector)!.dispatchEvent(
      new PointerEvent('pointerdown', {
        button: 2,
        bubbles: true,
        composed: true,
      }),
    );
    return JSON.parse(canvas.dataset.vscodeContext!).diadrawSelection;
  };
  const run = (action: string, revision = 6) => show({ type: 'shapeCommand', revision, action });
  expect(click('.dd-node')).toBe('elements');
  expect(canvas.selection).toEqual(multiple);
  run('layer');
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'layer',
    revision: 6,
    ids: canvas.selection.elements,
  });
  run('sizeToFit');
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'edit',
    revision: 6,
    action: 'fit',
    detail: { ids: ['a', 'b'] },
  });
  run('removeFromView');
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'edit',
    revision: 6,
    action: 'remove-from-view',
    detail: { selection: canvas.selection },
  });
  expect(JSON.parse(canvas.dataset.vscodeContext!).diadrawShapes).toBe(true);
  expect(click('.dd-edge')).toBe('relationship');
  expect(JSON.parse(canvas.dataset.vscodeContext!).diadrawShapes).toBe(false);
  run('reverseConnection');
  expect(postMessage).toHaveBeenLastCalledWith({ type: 'reverse', revision: 6, id: 'ab' });
  expect(click('.dd-node')).toBe('element');
  run('connectShapes');
  expect(postMessage).toHaveBeenLastCalledWith({ type: 'connectTo', revision: 6, id: 'a' });
  const count = postMessage.mock.calls.length;
  run('deleteSelection', 5);
  run('removeFromView', 5);
  run('reverseConnection');
  expect(postMessage).toHaveBeenCalledTimes(count);
  expect(click('svg')).toBe('blank');
  run('selectAll');
  expect(canvas.selection.elements).toEqual(['a', 'b']);
  show(state);
});

it('groups shapes from the menu, and names and dissolves the group', () => {
  const frame = { x: 0, y: 0, width: 200, height: 100 };
  const drawing = {
    ...state.drawing,
    nodes: { ...state.drawing.nodes, 'group:G': frame },
    groups: [
      {
        id: 'G',
        name: 'Backend',
        node: 'group:G',
        parent: null,
        elements: ['a'],
        members: ['a'],
      },
    ],
    content: '<g class="dd-group" data-id="G"></g>' + state.drawing.content,
  };
  const canvas = get('canvas') as DiagramCanvas;
  const root = canvas.shadowRoot!;
  Object.defineProperty(root.querySelector('svg')!, 'getScreenCTM', {
    value: () => new DOMMatrix(),
    configurable: true,
  });
  const context = () => JSON.parse(canvas.dataset.vscodeContext!);
  const run = (action: string) => show({ type: 'shapeCommand', revision: 6, action });
  const only = { elements: [], relationships: [], groups: ['G'] };

  show({ ...state, revision: 6, selection: { elements: ['a'], relationships: [] } });
  expect(context()).toMatchObject({ diadrawShapes: true, diadrawGroups: false });
  run('groupSelection');
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'edit',
    revision: 6,
    action: 'group',
    detail: { selection: canvas.selection },
  });

  // The answer opens the title of the new group.
  show({ ...state, revision: 6, drawing, selection: only, editLabel: true });
  const title = root.querySelector<HTMLTextAreaElement>('.inline-edit')!;
  expect(title.value).toBe('Backend');
  title.value = 'Stores';
  title.dispatchEvent(new KeyboardEvent('keydown', { key: 'Enter', bubbles: true }));
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'edit',
    revision: 6,
    action: 'rename-group',
    detail: { id: 'G', name: 'Stores' },
  });

  // A secondary click on the frame selects the group; F2 edits its title too.
  canvas.selection = { elements: [], relationships: [] };
  root.querySelector('svg')!.dispatchEvent(
    new PointerEvent('pointerdown', {
      button: 2,
      clientX: 150,
      clientY: 80,
      bubbles: true,
      composed: true,
    }),
  );
  expect(canvas.selection).toEqual(only);
  expect(context()).toMatchObject({ diadrawSelection: 'group', diadrawGroups: true });
  canvas.dispatchEvent(new CustomEvent('dd-rename-element'));
  expect(root.querySelector<HTMLTextAreaElement>('.inline-edit')?.value).toBe('Backend');
  root
    .querySelector('.inline-edit')!
    .dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }));
  run('ungroup');
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'edit',
    revision: 6,
    action: 'ungroup',
    detail: { selection: only },
  });
  show(state);
});

it('moves the selected element in the text from the menu, with a table row’s own commands', () => {
  const one = { elements: ['a'], relationships: [] };
  const canvas = get('canvas') as DiagramCanvas;
  const context = () => JSON.parse(canvas.dataset.vscodeContext!);
  const run = (action: string) => show({ type: 'shapeCommand', revision: 6, action });
  show({ ...state, revision: 6, selection: one });
  expect(context()).toMatchObject({ diadrawRow: false, diadrawInnerRow: false });
  run('moveUp');
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'edit',
    revision: 6,
    action: 'reorder',
    detail: { id: 'a', way: 'up' },
  });
  const drawing = { ...state.drawing, rowTables: { a: 't' }, parents: { a: 't' } };
  show({ ...state, revision: 6, drawing, selection: one });
  expect(context()).toMatchObject({ diadrawRow: true, diadrawInnerRow: false });
  const inner = { ...drawing, rowTables: { a: 't', r: 't' }, parents: { a: 'r', r: 't' } };
  show({ ...state, revision: 6, drawing: inner, selection: one });
  expect(context()).toMatchObject({ diadrawRow: true, diadrawInnerRow: true });
  const count = postMessage.mock.calls.length;
  show({ ...state, revision: 6, selection: { elements: [], relationships: [] } });
  run('moveOut');
  expect(postMessage).toHaveBeenCalledTimes(count); // nothing is selected
  show(state);
});

it('starts no drag at a secondary click on the room around the drawing', () => {
  const one = { elements: ['a'], relationships: [] };
  show({ ...state, revision: 6, selection: one });
  const canvas = get('canvas') as DiagramCanvas;
  const svg = canvas.shadowRoot!.querySelector('svg')!;
  // The headless DOM lays nothing out, and has no pointer capture.
  const capture = vi.fn();
  Object.defineProperty(svg, 'setPointerCapture', { value: capture, configurable: true });
  Object.defineProperty(svg, 'getScreenCTM', { value: () => new DOMMatrix(), configurable: true });
  // The room is the canvas element itself: the press's target, with nothing of the drawing in it.
  const press = (init: PointerEventInit) =>
    canvas.dispatchEvent(
      new PointerEvent('pointerdown', {
        pointerType: 'mouse',
        clientX: -200,
        clientY: -100,
        bubbles: true,
        composed: true,
        ...init,
      }),
    );
  const context = () => JSON.parse(canvas.dataset.vscodeContext!).diadrawSelection;
  const platform = vi.spyOn(navigator, 'platform', 'get');
  for (const [name, init] of [
    ['Win32', { button: 2 }],
    ['MacIntel', { button: 2 }],
    // On a Mac, Ctrl and the primary button open the menu as well.
    ['MacIntel', { button: 0, ctrlKey: true }],
  ] as const) {
    platform.mockReturnValue(name);
    canvas.selection = one;
    press(init);
    expect(context()).toBe('blank');
    expect(canvas.selection.elements).toEqual([]);
    expect(capture).not.toHaveBeenCalled();
  }
  // A plain press there is the canvas's own, and may become a band.
  platform.mockReturnValue('MacIntel');
  canvas.selection = one;
  press({ button: 0 });
  expect(canvas.selection.elements).toEqual([]);
  expect(capture).toHaveBeenCalledTimes(1);
  svg.dispatchEvent(new PointerEvent('pointerup', { clientX: -200, clientY: -100, bubbles: true }));
  platform.mockRestore();
  show(state);
});

it('offers the right line tools after an interface or connector edit', async () => {
  // A statement starts at the column of the one before it: a `view` indented under `model`
  // would go on with it.
  const session = (await loadDiaDraw()).createSession(`model {
  a = component "API"
  b = component "Cart"
  a -> b
}
view main {
  include *
}
`);
  try {
    const canvas = get('canvas');
    const render = (elements: string[], relationships: string[]) => {
      show({
        ...state,
        ...renderState(session, 'main', true),
        revision: 8,
        selection: { elements, relationships },
      });
      return JSON.parse(canvas.dataset.vscodeContext!);
    };
    render(['a'], []);
    show({ type: 'shapeCommand', revision: 8, action: 'addPort' });
    expect(postMessage).toHaveBeenLastCalledWith({
      type: 'connection',
      revision: 8,
      kind: 'element',
      id: 'a',
      action: 'addPort',
    });
    expect(render([], ['a->b']).diadrawInterfaceLine).toBe(false);
    const link = 'a->' + session.addInterface('a', true).id;
    expect(render([], [link]).diadrawInterfaceLine).toBe(true);
    show({ type: 'shapeCommand', revision: 8, action: 'switchInterface' });
    expect(postMessage).toHaveBeenLastCalledWith({
      type: 'connection',
      revision: 8,
      kind: 'relationship',
      id: link,
      action: 'switchInterface',
    });
    session.drawAsConnectors('main', 'a->b', 'A');
    expect(render([], ['a->b']).diadrawConnectors).toBe(true);
    session.drawAsLine('main', 'a->b');
    expect(render([], ['a->b']).diadrawConnectors).toBe(false);
  } finally {
    session.dispose();
    show(state);
  }
});

it('opens Shapes from the toolbar and Shift+A without hijacking label input', () => {
  show({ ...state, revision: 6 });
  get('add').click();
  expect(postMessage).toHaveBeenLastCalledWith({ type: 'shapes', revision: 6 });
  const shortcut = () =>
    new KeyboardEvent('keydown', {
      key: 'A',
      shiftKey: true,
      cancelable: true,
      bubbles: true,
      composed: true,
    });
  const canvas = get('canvas');
  expect(canvas.dispatchEvent(shortcut())).toBe(false);
  const label = document.createElement('textarea');
  canvas.shadowRoot!.append(label);
  expect(label.dispatchEvent(shortcut())).toBe(true);
  label.remove();
});

it('inspects just the current selection and commits text fields to its revision', async () => {
  show({ ...state, revision: 9, selection: { elements: ['a'], relationships: [] } });
  get('properties').click();
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'inspect',
    kind: 'element',
    id: 'a',
    revision: 9,
  });
  const inspector = document.querySelector(
    'dd-inspector',
  ) as import('@diadraw/web/inspector').ElementInspector;
  const reply = {
    type: 'properties',
    kind: 'element',
    id: 'a',
    revision: 9,
    properties: { element: { id: 'a', kind: 'process', name: 'First', tags: [], properties: {} } },
  };
  show({ ...reply, revision: 8 });
  expect(get('inside').hidden).toBe(true);
  expect(inspector.element).toBeUndefined();
  show({ ...reply, properties: { ...reply.properties, interior: { view: 'a', exists: false } } });
  expect(get('inside').title).toBe('New Interior View');
  get('inside').click();
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'inside',
    revision: 9,
    id: 'a',
    create: true,
  });
  show({
    ...reply,
    properties: { ...reply.properties, interior: { view: 'details', exists: true } },
  });
  expect(get('inside').title).toBe('Open Inside');
  get('inside').click();
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'inside',
    revision: 9,
    id: 'a',
    create: false,
  });
  await inspector.updateComplete;
  const label = inspector.querySelector<HTMLInputElement>('[data-field=name]')!;
  expect(label.value).toBe('First');
  label.value = 'Second';
  label.dispatchEvent(new Event('change', { bubbles: true }));
  expect(postMessage).toHaveBeenLastCalledWith(
    expect.objectContaining({
      type: 'property',
      action: 'fields',
      id: 'a',
      revision: 9,
      value: expect.objectContaining({ name: 'Second' }),
    }),
  );
  // A container's own direction; the next reply without one takes the control away.
  const direction = () => inspector.querySelector<HTMLSelectElement>('[id="element.direction"]');
  expect(direction()).toBeNull();
  show({ ...reply, properties: { ...reply.properties, flow: { around: 'down', read: true } } });
  await inspector.updateComplete;
  direction()!.value = 'right';
  direction()!.dispatchEvent(new Event('change', { bubbles: true }));
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'property',
    action: 'direction',
    kind: 'element',
    id: 'a',
    revision: 9,
    value: 'right',
  });
  show(reply);
  await inspector.updateComplete;
  expect(direction()).toBeNull();
  get('pin').click();
  show({ ...state, revision: 10, selection: { elements: [], relationships: [] } });
  expect(get('inside').hidden).toBe(true);
  expect(get('panel').hidden).toBe(false);
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'inspect',
    kind: 'document',
    id: 'Two',
    revision: 10,
  });
  get('hide').click();
  expect(get('panel').hidden).toBe(true);
});

it('opens diagram settings for the current view and ignores replies for other views', async () => {
  show({ ...state, revision: 11, selection: { elements: ['a'], relationships: [] } });
  show({ type: 'showProperties', diagram: true });
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'inspect',
    kind: 'document',
    id: 'Two',
    revision: 11,
  });
  const diagram = {
    fields: {
      title: 'Shop',
      description: '',
      theme: 'forest',
      viewTheme: '',
      viewNotation: '',
      styles: '',
      declared: '',
      themeName: '',
      declaredIn: '',
      extends: '',
      themeKeys: '',
      themeRules: '',
    },
    layout: {
      view: 'Two',
      options: { algorithm: 'layered', direction: 'down' },
      scenario: false,
    },
    contents: {
      view: 'Two',
      of: '',
      subjects: [{ value: 'shop', label: 'Shop', group: 'Elements' }],
      shows: 'all',
      ways: [{ value: 'all', label: 'Everything', about: '' }],
      include: '*',
      exclude: '',
      suggestions: [],
    },
    selectors: [],
  };
  const reply = { type: 'properties', kind: 'document', id: 'Two', diagram, revision: 11 };
  const styles = document.querySelector(
    'dd-style-panel',
  ) as import('@diadraw/web/style-panel').StylePanel;
  show({ ...reply, id: 'One' });
  show({ ...reply, revision: 10 });
  expect(styles.fields).toBeUndefined();
  show(reply);
  await styles.updateComplete;
  expect(styles.diagram).toBe('shop.draw');
  expect(styles.querySelector('[data-action=rename-diagram]')).toBeNull();
  const title = styles.querySelector<HTMLInputElement>('[data-field=title]')!;
  expect(title.value).toBe('Shop');
  styles.querySelector<HTMLButtonElement>('[aria-label="Choose Theme"]')!.click();
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'pickDiagramField',
    field: 'theme',
    kind: 'document',
    id: 'Two',
    revision: 11,
  });
  title.value = 'Market';
  title.dispatchEvent(new Event('change', { bubbles: true }));
  expect(postMessage).toHaveBeenLastCalledWith(
    expect.objectContaining({
      type: 'property',
      kind: 'document',
      id: 'Two',
      revision: 11,
      action: 'fields',
      value: expect.objectContaining({ title: 'Market', theme: 'forest' }),
    }),
  );
  const layout = styles.querySelector<HTMLSelectElement>('[data-layout=algorithm]')!;
  expect(layout.value).toBe('layered');
  layout.value = 'tree';
  layout.dispatchEvent(new Event('change', { bubbles: true }));
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'property',
    kind: 'document',
    id: 'Two',
    revision: 11,
    action: 'layout',
    value: { field: 'algorithm', value: 'tree' },
  });
  const of = styles.querySelector<HTMLSelectElement>('[data-contents=of]')!;
  expect(of.value).toBe('');
  of.value = 'shop';
  of.dispatchEvent(new Event('change', { bubbles: true }));
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'property',
    kind: 'document',
    id: 'Two',
    revision: 11,
    action: 'contents',
    value: { field: 'of', value: 'shop' },
  });
  show({
    ...reply,
    diagram: { ...diagram, fields: { ...diagram.fields, declared: 'house', themeName: 'house' } },
  });
  await styles.updateComplete;
  styles.querySelector<HTMLButtonElement>('[data-action=remove-theme]')!.click();
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'property',
    kind: 'document',
    id: 'Two',
    revision: 11,
    action: 'removeTheme',
    value: 'house',
  });
  const edit = { name: 'phase', fields: undefined };
  styles.dispatchEvent(new CustomEvent('dd-kind-update', { detail: edit }));
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'property',
    kind: 'document',
    id: 'Two',
    revision: 11,
    action: 'kind',
    value: edit,
  });
  const added = { type: 'add', name: 'uml' };
  styles.dispatchEvent(new CustomEvent('dd-import-update', { detail: added }));
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'property',
    kind: 'document',
    id: 'Two',
    revision: 11,
    action: 'import',
    value: added,
  });
  show({ ...state, revision: 12, view: 'One', drawing: { ...state.drawing, view: 'One' } });
  expect(styles.fields).toBeUndefined();
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'inspect',
    kind: 'document',
    id: 'One',
    revision: 12,
  });
  get('hide').click();
});

it('keeps canvas appearance local to the preview and reuses the export dialog', async () => {
  show({ ...state, revision: 13, selection: { elements: [], relationships: [] } });
  get('properties').click();
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'inspect',
    kind: 'document',
    id: 'Two',
    revision: 13,
  });
  show({
    type: 'properties',
    kind: 'document',
    id: 'Two',
    revision: 13,
    diagram: {
      fields: {
        title: '',
        description: '',
        theme: '',
        viewTheme: '',
        viewNotation: '',
        styles: '',
        declared: '',
        themeName: '',
        declaredIn: '',
        extends: '',
        themeKeys: '',
        themeRules: '',
      },
      selectors: [],
    },
  });
  const styles = document.querySelector(
    'dd-style-panel',
  ) as import('@diadraw/web/style-panel').StylePanel;
  await styles.updateComplete;
  const tone = styles.querySelector<HTMLSelectElement>('[name=backdrop]')!;
  const calls = postMessage.mock.calls.length;
  tone.value = 'Dark';
  tone.dispatchEvent(new Event('change', { bubbles: true }));
  expect(get('canvas').classList.contains('night')).toBe(true);
  expect(setState).toHaveBeenLastCalledWith(expect.objectContaining({ backdrop: 'Dark' }));
  expect(postMessage).toHaveBeenCalledTimes(calls);
  styles.querySelector<HTMLButtonElement>('[data-action=export]')!.click();
  expect(document.querySelector('dialog')!.open).toBe(true);
  get('cancel').click();
  get('hide').click();
});

async function dragScene(revision: number) {
  const drawing = {
    ...state.drawing,
    elements: ['a', 'b'],
    nodes: { ...state.drawing.nodes, b: { x: 207, y: 150, width: 100, height: 40 } },
    content: state.drawing.content + '<g class="dd-node" data-id="b"></g>',
  };
  show({ ...state, revision, drawing, selection: { elements: [], relationships: [] } });
  const canvas = get('canvas');
  const svg = canvas.shadowRoot!.querySelector('svg')!;
  Object.defineProperty(svg, 'getScreenCTM', { configurable: true, value: () => new DOMMatrix() });
  const guides = get('guides') as HTMLButtonElement;
  await vi.waitFor(() => expect(guides.disabled).toBe(false));
  if (guides.getAttribute('aria-pressed') !== 'true') {
    guides.click();
  }
  if (get('grid').getAttribute('aria-pressed') === 'true') {
    get('grid').click();
  }
  const send = (type: string, x: number, y: number, keys: PointerEventInit = {}) => {
    const target = type === 'pointerdown' ? svg.querySelector('[data-id="a"]')! : svg;
    target.dispatchEvent(
      new PointerEvent(type, { bubbles: true, clientX: x, clientY: y, ...keys }),
    );
  };
  const hints = () =>
    postMessage.mock.calls
      .map(([m]) => m)
      .filter((m) => m.type === 'dropHint' && m.revision === revision);
  const edits = () =>
    postMessage.mock.calls
      .map(([m]) => m)
      .filter((m) => m.type === 'edit' && m.revision === revision);
  send('pointerdown', 35, 30);
  return { svg, send, hints, edits };
}

it('uses the core index for live guide lines and snaps the final drop ahead of the grid', async () => {
  const { svg, send, hints, edits } = await dragScene(14);
  get('grid').click();
  send('pointermove', 235, 88);
  expect(svg.querySelectorAll('.guide')).toHaveLength(3);
  const [query] = hints();
  expect(query.detail.box).toMatchObject({ x: 207, y: 70 });
  show({
    type: 'dropHint',
    revision: 14,
    request: query.request,
    hint: { kind: 'pinAt', element: 'a', x: 207, y: 70 },
  });
  expect(svg.querySelector('.hint-label')?.textContent).toBe('at 207, 70');
  send('pointerup', 235, 88);
  expect(edits()).toHaveLength(1);
  expect(edits()[0]).toMatchObject({ action: 'drop', detail: query.detail });
  expect(svg.querySelector('.guide, .hint-label')).toBeNull();
});

it('keeps only the latest hint while moving and drops stale replies on cancel', async () => {
  const { svg, send, hints, edits } = await dragScene(15);
  send('pointermove', 112, 65, { altKey: true });
  send('pointermove', 139, 75, { altKey: true });
  send('pointermove', 144, 85, { altKey: true });
  expect(hints()).toHaveLength(1);
  const reply = {
    type: 'dropHint',
    revision: 15,
    request: hints()[0].request,
    hint: { kind: 'pin', reference: 'a', placement: 'below' },
  };
  show({ ...reply, revision: 14 });
  expect(hints()).toHaveLength(1);
  show(reply);
  expect(svg.querySelector('.hint-label')).toBeNull();
  expect(hints()).toHaveLength(2);
  expect(hints()[1].detail).toMatchObject({ box: { x: 119, y: 70 }, freeform: false });
  show({ ...reply, request: hints()[1].request });
  expect(svg.querySelector('.hint-label')?.textContent).toBe('below First');
  send('pointermove', 235, 88);
  expect(svg.querySelector('.guide')).not.toBeNull();
  send('pointercancel', 235, 88);
  show({ ...reply, request: hints()[2].request });
  send('pointerup', 235, 88);
  expect(svg.querySelector('.guide, .hint-label')).toBeNull();
  expect(edits()).toHaveLength(0);
});

it('allows Command or Control to bypass both guides and grid for a move', async () => {
  const { svg, send, edits } = await dragScene(16);
  get('grid').click();
  send('pointermove', 235, 88);
  expect(svg.querySelector('.guide')).not.toBeNull();
  send('pointermove', 235, 88, { metaKey: true });
  expect(svg.querySelector('.guide')).toBeNull();
  send('pointerup', 235, 88, { ctrlKey: true });
  expect(edits()[0].detail.box).toMatchObject({ x: 210, y: 73 });
});

it('turns guides off independently and cancels an active drag when the drawing changes', async () => {
  const { svg, send, hints, edits } = await dragScene(17);
  get('guides').click();
  expect(setState).toHaveBeenLastCalledWith(
    expect.objectContaining({ guides: false, grid: false }),
  );
  send('pointermove', 235, 88);
  expect(svg.querySelector('.guide')).toBeNull();
  expect(hints()[0].detail.box).toMatchObject({ x: 210, y: 73 });
  show({ ...state, revision: 18 });
  show({
    type: 'dropHint',
    request: hints()[0].request,
    revision: 17,
    hint: { kind: 'pinAt', x: 210, y: 73 },
  });
  send('pointerup', 235, 88);
  expect(svg.querySelector('.guide, .hint-label')).toBeNull();
  expect(edits()).toHaveLength(0);
  expect(postMessage).not.toHaveBeenCalledWith(
    expect.objectContaining({ revision: 18, type: 'edit' }),
  );
});

it('synchronizes the steps sidebar and canvas, retaining rejected input until Escape', async () => {
  show({ ...state, revision: 19 });
  expect(get('steps').hidden).toBe(true);
  const session = (await loadDiaDraw()).createSession(
    readFileSync('../shell-tests/steps.draw', 'utf8'),
  );
  const scene = { ...state, ...renderState(session, 'login', true) };
  session.dispose();
  show({ ...scene, revision: 20 });
  expect(get('steps').hidden).toBe(false);
  const outline = document.querySelector('dd-steps') as StepsPanel;
  await outline.updateComplete;
  show({ type: 'showProperties' });
  show({ type: 'showSteps' });
  expect(get('panel').hidden).toBe(true);
  expect(get('steps-panel').hidden).toBe(false);
  const canvas = get('canvas') as DiagramCanvas;
  const inputs = outline.querySelectorAll('input');
  expect(inputs[2]!.parentElement!.getAttribute('aria-level')).toBe('2');
  const frame = inputs[1]!;
  frame.focus();
  expect(canvas.selectedStep).toBe(1);
  frame.value = 'wrong step';
  frame.dispatchEvent(new KeyboardEvent('keydown', { key: 'Enter' }));
  expect(postMessage).toHaveBeenCalledWith({
    type: 'stepEdit',
    action: 'replace',
    row: 1,
    text: 'wrong step',
    revision: 20,
  });
  show({ ...scene, revision: 21, stepResult: { replaceRow: 1, error: 'Invalid frame' } });
  await outline.updateComplete;
  expect(frame.getAttribute('aria-invalid')).toBe('true');
  expect(frame.value).toBe('wrong step');
  frame.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape' }));
  expect(frame.value).toBe('alt "ok"');
  canvas.selectedStep = 3;
  canvas.dispatchEvent(new CustomEvent('dd-step-select', { detail: { row: 3 } }));
  await outline.updateComplete;
  expect(outline.selected).toBe(3);
  expect(outline.querySelector<HTMLButtonElement>('[data-steps=up]')!.disabled).toBe(true);
  outline.querySelector<HTMLButtonElement>('[data-steps=add]')!.click();
  expect(postMessage).toHaveBeenCalledWith({ type: 'pickStep', revision: 21, row: 3 });
  show({ ...scene, revision: 22, row: 2 });
  expect(outline.selected).toBe(2);
  expect(canvas.selectedStep).toBe(2);
  const message = inputs[2]!;
  message.focus();
  message.value = 'web -> api "verify"';
  message.dispatchEvent(new Event('change'));
  inputs[3]!.focus();
  inputs[3]!.value = 'else "still typing"';
  const rows = outline.rows.map((row, i) => (i === 2 ? { ...row, text: message.value } : row));
  show({
    ...scene,
    steps: { id: 'login', name: 'Log in', rows },
    revision: 23,
    row: 2,
    stepResult: { replaceRow: 2 },
  });
  await outline.updateComplete;
  expect(outline.selected).toBe(3);
  expect(canvas.selectedStep).toBe(3);
  expect(inputs[3]!.value).toBe('else "still typing"');
  const title = outline.querySelector<HTMLTextAreaElement>('#scenario-title')!;
  expect(title.value).toBe('Log in');
  title.value = 'Sign in';
  title.dispatchEvent(new Event('change', { bubbles: true }));
  expect(postMessage).toHaveBeenCalledWith({
    type: 'scenarioTitle',
    id: 'login',
    title: 'Sign in',
    revision: 23,
  });
  show({ ...state, revision: 24 });
  expect(get('steps-panel').hidden).toBe(true);
  expect(get('steps').hidden).toBe(true);
  expect(outline.selected).toBeUndefined();
});

it('opens view management even for the only view and shows the name as text', () => {
  const name = '<b>single</b>';
  show({ ...state, view: name, views: [name], revision: 25 });
  expect(get('view-name').textContent).toBe(name);
  expect(get('view-name').children).toHaveLength(0);
  get('view').click();
  expect(postMessage).toHaveBeenCalledWith({ type: 'views', revision: 25 });
  show({ ...state, drawing: undefined, views: ['Two'], error: 'bad source', revision: 26 });
  expect((get('view') as HTMLButtonElement).disabled).toBe(true);
});

it('starts an empty drawing and opens an example without touching the old source', () => {
  show({ ...state, drawing: { ...state.drawing, elements: [], nodes: {}, content: '' } });
  expect(get('start-diagram').hidden).toBe(false);
  get('first-shape').click();
  expect(postMessage).toHaveBeenLastCalledWith({ type: 'shapes', revision: 1 });
  get('browse-examples').click();
  expect(postMessage).toHaveBeenLastCalledWith({ type: 'examples', revision: 1 });
  const groups = [
    { label: 'C4', entries: [{ name: 'c4-01-shop-checkout', title: 'Shop checkout' }] },
  ];
  const dialog = get('examples') as HTMLDialogElement;
  show({ type: 'examples', groups });
  expect(dialog.open).toBe(true);
  dialog.querySelector('button')!.click();
  expect(dialog.open).toBe(false);
  show({ type: 'examples', groups });
  expect(dialog.querySelectorAll('section button')).toHaveLength(1);
  dialog.querySelector<HTMLButtonElement>('section button')!.click();
  expect(postMessage).toHaveBeenLastCalledWith({
    type: 'example',
    name: 'c4-01-shop-checkout',
    revision: 1,
  });
  expect(dialog.open).toBe(false);
  show(state);
  expect(get('start-diagram').hidden).toBe(true);
});

it('opens one mouse and keyboard dialog and hands off to the native shortcut editor', () => {
  show({ ...state, revision: 100 });
  show({ type: 'showGuide' });
  const dialog = get('guide-dialog') as HTMLDialogElement;
  expect(dialog.open).toBe(true);
  expect(dialog.textContent).toContain('Drag the dot');
  expect(dialog.textContent).toContain('Shift+A');
  show({ type: 'showGuide' });
  expect(dialog.querySelectorAll('h3')).toHaveLength(5);
  dialog.querySelector<HTMLButtonElement>('.shortcuts')!.click();
  expect(dialog.open).toBe(false);
  expect(postMessage).toHaveBeenLastCalledWith({ type: 'shortcuts', revision: 100 });
  show({ type: 'showGuide' });
  dialog.querySelector<HTMLButtonElement>('.close')!.click();
  expect(dialog.open).toBe(false);
});

it('shows a selectable share snapshot and keeps the link available if clipboard access fails', () => {
  show(state);
  const link = 'https://example.org/#v1:AwA';
  show({ type: 'share', id: 10, file: '<unsafe>.draw', link });
  const dialog = get('share-dialog') as HTMLDialogElement;
  expect(dialog.open).toBe(true);
  expect(dialog.querySelector('.share-body strong')!.textContent).toBe('<unsafe>.draw');
  expect(dialog.querySelector('unsafe')).toBeNull();
  const field = dialog.querySelector('input')!;
  expect(field.readOnly).toBe(true);
  expect(field.value).toBe(link);
  expect(dialog.textContent).toContain('comments and unsaved edits');
  const copy = dialog.querySelector<HTMLButtonElement>('.copy-link')!;
  copy.click();
  expect(postMessage).toHaveBeenLastCalledWith({ type: 'copyShare', id: 10, revision: 1 });
  show({ type: 'shared', id: 9, failed: false });
  expect(dialog.open).toBe(true);
  show({ type: 'shared', id: 10, failed: true });
  expect(field.selectionStart).toBe(0);
  expect(field.selectionEnd).toBe(link.length);
  expect(dialog.textContent).toContain('manually');
  copy.click();
  show({ type: 'shared', id: 10, failed: false });
  expect(dialog.open).toBe(false);
  expect(field.value).toBe('');
});

it('links the cursor without selecting, then reveals and returns the current selection', () => {
  const canvas = get('canvas') as DiagramCanvas;
  const selection = { elements: ['a'], relationships: [] };
  const empty = { elements: [], relationships: [] };
  show({ ...state, revision: 101, selection: empty });
  show({ type: 'linked', id: 'a', revision: 101 });
  expect(canvas.linked).toEqual(['a']);
  expect(canvas.selection).toEqual(empty);
  const scroll = vi.spyOn(canvas, 'scrollToItem').mockImplementation(() => {});
  show({ type: 'reveal', id: 'a', selection, revision: 100 });
  expect(scroll).not.toHaveBeenCalled();
  show({ type: 'reveal', id: 'a', selection, revision: 101 });
  expect(scroll).toHaveBeenCalledWith('a');
  expect(canvas.selection).toEqual(selection);
  expect(postMessage).toHaveBeenCalledWith({
    type: 'selected',
    selection,
    element: 'a',
    revision: 101,
  });
  show({ type: 'shapeCommand', action: 'revealInSource', revision: 101 });
  expect(postMessage).toHaveBeenLastCalledWith({ type: 'source', revision: 101, selection });
  scroll.mockRestore();
});
