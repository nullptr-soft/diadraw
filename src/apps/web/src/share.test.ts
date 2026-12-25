import { describe, expect, it } from 'vitest';
import { decodeSource, encodeSource, MAX_SHARED_SOURCE_BYTES, shareUrl } from './share';

describe('share links', () => {
  it('uses the public editor for desktop snapshots and preserves browser deployments', async () => {
    const source = '// Draft ✓\nmodel {\n  a = process "Café"\n';
    for (const origin of [
      'tauri://localhost/',
      'http://tauri.localhost/',
      'http://localhost:5173/',
    ]) {
      const url = new URL(await shareUrl(source, origin, true));
      expect(url.href.split('#')[0]).toBe('https://nullptr-soft.github.io/diadraw/app/');
      expect(await decodeSource(url.hash.slice(1))).toBe(source);
    }
    const base = 'https://example.org/custom/path/?locale=pl';
    const browser = new URL(await shareUrl(source, base + '#old', false));
    expect(browser.href.split('#')[0]).toBe(base);
    expect(await decodeSource(browser.hash.slice(1))).toBe(source);
  });

  it('measures the share limit in UTF-8 bytes before creating a URL', async () => {
    const source = 'é'.repeat(MAX_SHARED_SOURCE_BYTES / 2);
    const url = new URL(await shareUrl(source, 'tauri://localhost/', true));
    expect(await decodeSource(url.hash.slice(1))).toBe(source);
    await expect(shareUrl(source + 'x', 'tauri://localhost/', true)).rejects.toThrow('8 MiB');
  });

  it('opens native Share Link snapshots, including an empty editor', async () => {
    // Produced by host::share_link with the inputs from src/host/tests/share_test.cpp.
    const draft = 'v1:ASsA1P8vLyBEcmFmdCDinJMKbW9kZWwgewogIGEgPSBwcm9jZXNzICJDYWbDqSIK';
    expect(await decodeSource(draft)).toBe('// Draft ✓\nmodel {\n  a = process "Café"\n');
    expect(await decodeSource('v1:AwA')).toBe('');
  });

  it('round-trips source through a URL-safe token', async () => {
    const source = 'model {\n  a = process "Ünïcode ✓"\n}\n'.repeat(20);
    const token = await encodeSource(source);
    expect(token).toMatch(/^v1:[A-Za-z0-9_-]+$/);
    expect(token.length).toBeLessThan(source.length);
    expect(await decodeSource(token)).toBe(source);
  });

  it('refuses a token that decompresses past the limit', async () => {
    const source = 'x'.repeat(100_000);
    const token = await encodeSource(source);
    expect(token.length).toBeLessThan(1_000);
    expect(await decodeSource(token, source.length)).toBe(source);
    expect(await decodeSource(token, source.length - 1)).toBeUndefined();
  });

  it('refuses a small token that would decompress to more than 8 MiB', async () => {
    const token = await encodeSource('\0'.repeat(MAX_SHARED_SOURCE_BYTES + 1));
    expect(token.length).toBeLessThan(20_000);
    expect(await decodeSource(token)).toBeUndefined();
  });

  it('rejects malformed tokens', async () => {
    expect(await decodeSource('nope')).toBeUndefined();
    expect(await decodeSource('v1:!!!')).toBeUndefined();
  });
});
