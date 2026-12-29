// @vitest-environment happy-dom
import { afterAll, beforeAll, expect, it, vi } from 'vitest';
import { sidebarHtml } from './sidebar-html';

const postMessage = vi.fn();
const show = (data: object) => window.dispatchEvent(new MessageEvent('message', { data }));
const get = (id: string) => document.getElementById(id)!;
const type = (text: string, key: string) => {
  const input = get('query') as HTMLInputElement;
  input.value = text;
  input.dispatchEvent(new Event('input'));
  input.dispatchEvent(new KeyboardEvent('keydown', { key }));
  return postMessage.mock.lastCall![0].request;
};
const tiles = [{ group: 'Common shapes', label: 'database', key: 8, icon: '<svg/>' }];

beforeAll(async () => {
  vi.stubGlobal('acquireVsCodeApi', () => ({
    postMessage,
    getState: () => undefined,
    setState: vi.fn(),
  }));
  document.body.innerHTML = sidebarHtml('nonce', 'vscode-resource:', 'vscode-resource:/test')
    .split('<body>')[1]!
    .split('<script')[0]!;
  await import('./sidebar-webview');
  show({ type: 'libraries', names: ['Common shapes', 'AWS'] });
});

afterAll(() => vi.unstubAllGlobals());

it('selects a diagram view by name without rendering document markup', () => {
  show({ type: 'target', revision: 14, views: ['One', '<two>'], view: 'One' });
  const views = get('views').querySelectorAll('button');
  expect(views[0]!.getAttribute('aria-current')).toBe('true');
  expect(views[1]!.textContent).toBe('<two>');
  expect(get('views').querySelector('two')).toBeNull();
  views[1]!.click();
  expect(postMessage).toHaveBeenLastCalledWith({ type: 'switch', revision: 14, view: '<two>' });
});

it('waits for the latest search before Enter adds the first match', () => {
  show({ type: 'target', revision: 23, views: ['One'], view: 'One' });
  show({ type: 'focus' });
  expect(document.activeElement).toBe(get('query'));
  const stale = type('aws', 'Enter');
  const current = type('database', 'Enter');
  show({ type: 'results', request: stale, tiles, total: 1 });
  expect(get('results').querySelector('button')).toBeNull();
  show({ type: 'results', request: current, tiles, total: 1 });
  expect(postMessage).toHaveBeenLastCalledWith({ type: 'insert', revision: 23, key: 8 });
});

it('cancels a pending insertion when the document changes and disables inactive tiles', () => {
  show({ type: 'target', revision: 24, views: ['One'], view: 'One' });
  const request = type('database', 'Enter');
  show({ type: 'target', revision: 25, views: ['Two'], view: 'Two' });
  show({ type: 'results', request, tiles, total: 1 });
  expect(postMessage.mock.lastCall![0].type).toBe('search');
  show({ type: 'target', source: true });
  expect(get('results').querySelector('button')!.disabled).toBe(true);
  expect(get('open').hidden).toBe(false);
});

it('switches libraries, appends pages, and clears a search on Escape', () => {
  show({ type: 'target', revision: 26, views: ['One'], view: 'One' });
  const library = get('library') as HTMLSelectElement;
  library.value = 'AWS';
  library.dispatchEvent(new Event('change'));
  const request = postMessage.mock.lastCall![0].request;
  expect(postMessage.mock.lastCall![0]).toMatchObject({
    type: 'search',
    library: 'AWS',
    query: '',
    offset: 0,
  });
  show({ type: 'results', request, tiles, total: 2 });
  get('more').click();
  expect(postMessage.mock.lastCall![0].offset).toBe(1);
  show({ type: 'results', request: postMessage.mock.lastCall![0].request, tiles, total: 2 });
  expect(get('results').querySelectorAll('button')).toHaveLength(2);
  expect(get('more').hidden).toBe(true);
  type('something', 'Escape');
  expect(postMessage.mock.lastCall![0]).toMatchObject({ query: '', offset: 0 });
});
