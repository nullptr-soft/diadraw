import { afterEach, expect, it, vi } from 'vitest';
import { decodeSource, encodeSource, MAX_SHARED_SOURCE_BYTES, shareUrl } from '@diadraw/web/share';
import { diagramLink, diagramUrl, readDiagramLink } from './share-link';

const signal = new AbortController().signal;
const source = '// Unsaved 🛒\nmodel {\n  a = process "Café"\n';
afterEach(() => vi.unstubAllGlobals());

it('round trips the whole draft through the public editor and opens desktop or custom web links offline', async () => {
  const fetch = vi.fn();
  vi.stubGlobal('fetch', fetch);
  const url = diagramUrl(await diagramLink(source));
  expect(url.href).toMatch(/^https:\/\/nullptr-soft\.github\.io\/diadraw\/app\/#v1:/);
  expect(await decodeSource(url.hash.slice(1))).toBe(source);
  const browser = await shareUrl(source, 'https://editor.example/custom/', false);
  expect(await readDiagramLink(diagramUrl(browser), signal)).toBe(source);
  expect(await readDiagramLink(new URL('https://example.org/#v1:AwA'), signal)).toBe('');
  expect(fetch).not.toHaveBeenCalled();
});

it('limits source bytes before compression and during decoding', async () => {
  const tooLarge = 'é'.repeat(MAX_SHARED_SOURCE_BYTES / 2 + 1);
  await expect(diagramLink(tooLarge)).rejects.toThrow('8 MiB');
  const url = new URL('https://example.org/#' + (await encodeSource(tooLarge)));
  await expect(readDiagramLink(url, signal)).rejects.toThrow('8 MiB');
});

it('rejects malformed links and credentials without requesting the address', async () => {
  const fetch = vi.fn();
  vi.stubGlobal('fetch', fetch);
  for (const input of [
    'file:///private/tmp/file.draw',
    'not an address',
    'https://user:pass@example.org',
  ]) {
    expect(() => diagramUrl(input)).toThrow();
  }
  for (const hash of ['v1:', 'v1:bad', 'v1:!', 'v2:AwA']) {
    await expect(
      readDiagramLink(diagramUrl('https://example.org/#' + hash), signal),
    ).rejects.toThrow();
  }
  expect(fetch).not.toHaveBeenCalled();
});

it('opens a direct source with no credentials, rejects HTML and handles HTTP errors', async () => {
  const fetch = vi
    .fn()
    .mockResolvedValueOnce(new Response(source))
    .mockResolvedValueOnce(
      new Response('<p>Login</p>', { headers: { 'content-type': 'text/html; charset=utf-8' } }),
    )
    .mockResolvedValueOnce(new Response('Missing', { status: 404 }));
  vi.stubGlobal('fetch', fetch);
  const url = diagramUrl(' https://example.org/shop.draw ');
  expect(await readDiagramLink(url, signal)).toBe(source);
  expect(fetch).toHaveBeenCalledWith(url, {
    credentials: 'omit',
    referrerPolicy: 'no-referrer',
    signal,
  });
  await expect(readDiagramLink(url, signal)).rejects.toThrow('Expected a diagram file');
  await expect(readDiagramLink(url, signal)).rejects.toThrow('404');
});

it('stops an oversized response while reading the stream', async () => {
  const cancel = vi.fn();
  const body = new ReadableStream({
    start(controller) {
      controller.enqueue(new Uint8Array(MAX_SHARED_SOURCE_BYTES + 1));
    },
    cancel,
  });
  vi.stubGlobal('fetch', vi.fn().mockResolvedValue(new Response(body)));
  await expect(
    readDiagramLink(diagramUrl('https://example.org/shop.draw'), signal),
  ).rejects.toThrow('larger');
  expect(cancel).toHaveBeenCalled();
});
