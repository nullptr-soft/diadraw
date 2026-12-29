// @vitest-environment happy-dom
import { beforeAll, afterAll, it, expect, vi } from 'vitest';
import { presentationHtml } from './presentation';

const postMessage = vi.fn();
const show = (data: object) => window.dispatchEvent(new MessageEvent('message', { data }));
const key = (key: string, ctrlKey = false) =>
  window.dispatchEvent(new KeyboardEvent('keydown', { key, ctrlKey, cancelable: true }));
beforeAll(async () => {
  vi.stubGlobal('acquireVsCodeApi', () => ({ postMessage }));
  const html = presentationHtml('nonce', 'vscode-resource:', 'test:');
  document.body.innerHTML = html.split('<body>')[1]!.split('<script')[0]!;
  await import('./presentation-webview');
});

afterAll(() => vi.unstubAllGlobals());

it('shows a fitted image with text-only labels and clears stale slides on errors', () => {
  expect(postMessage).toHaveBeenCalledWith({ type: 'ready' });
  const svg = '<svg><text>Draft</text></svg>';
  show({ view: '<b>Overview</b>', svg, index: 1, count: 2 });
  expect(document.querySelector('strong')!.textContent).toBe('<b>Overview</b>');
  expect(document.querySelector('small')!.textContent).toBe('1 / 2');
  expect(document.querySelector('img')!.src).toBe(
    'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(svg),
  );
  expect(document.querySelector('svg,b')).toBeNull();
  show({ error: '<bad>', count: 0, index: 0 });
  expect(document.querySelector('p')!.textContent).toBe('<bad>');
  expect(document.querySelector('img')!.hasAttribute('src')).toBe(false);
});

it('supports the web navigation keys, single-view controls and Escape', () => {
  show({ view: 'A', svg: '<svg/>', index: 1, count: 2 });
  postMessage.mockClear();
  expect(key('ArrowRight', true)).toBe(true);
  expect(postMessage).not.toHaveBeenCalled();
  for (const name of ['ArrowRight', 'PageDown', ' ', 'ArrowLeft', 'PageUp']) {
    expect(key(name)).toBe(false);
    expect(postMessage).toHaveBeenLastCalledWith({
      type: 'step',
      direction: ['ArrowLeft', 'PageUp'].includes(name) ? -1 : 1,
    });
  }
  show({ view: 'Only', svg: '<svg/>', index: 1, count: 1 });
  expect(document.querySelector<HTMLButtonElement>('#forward')!.disabled).toBe(true);
  expect(document.querySelector('small')!.textContent).toBe('');
  key('ArrowLeft');
  expect(postMessage).toHaveBeenCalledTimes(5);
  key('Escape');
  expect(postMessage).toHaveBeenLastCalledWith({ type: 'exit' });
});
