import { describe, expect, it } from 'vitest';
import { decodeSource } from '../../web/src/share.ts';
import { shareHash } from '../src/web/adapter.ts';

describe('shareHash', () => {
  it('writes the link the web app reads (share.ts)', async () => {
    const text = 'model {\n  shop = system "Shop — ünïcode"\n}\n';
    expect(await decodeSource(shareHash(text))).toBe(text);
  });
});
