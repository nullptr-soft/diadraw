import { describe, expect, it } from 'vitest';
import { readFileSync } from 'node:fs';
import { CLOUD_HOSTS, contentSecurityPolicy } from './csp';

const directives = (policy: string) =>
  new Map(
    policy.split('; ').map((d) => {
      const [name, ...sources] = d.split(' ');
      return [name!, sources] as const;
    }),
  );

describe('contentSecurityPolicy', () => {
  it('runs only the app’s own scripts and the WebAssembly core', () => {
    const p = directives(contentSecurityPolicy());
    expect(p.get('script-src')).toEqual(["'self'", "'wasm-unsafe-eval'"]);
    expect(p.get('object-src')).toEqual(["'none'"]);
    expect(p.get('base-uri')).toEqual(["'self'"]);
    for (const sources of p.values()) {
      expect(sources).not.toContain("'unsafe-eval'");
      expect(sources).not.toContain('*');
    }
  });

  it('lets the Storage dialog reach Google Drive and OneDrive', () => {
    const connect = directives(contentSecurityPolicy()).get('connect-src')!;
    expect(connect).toEqual(["'self'", ...CLOUD_HOSTS]);
    expect(connect).not.toContain('ws:');
  });

  it('lets Vite’s development client connect to its server', () => {
    expect(directives(contentSecurityPolicy({ dev: true })).get('connect-src')).toContain('ws:');
  });
});

describe('the desktop app’s policy', () => {
  // Tauri ignores the page's <meta> policy and sends its own from tauri.conf.json; it must be the
  // web app's, or the desktop app cannot compile the WebAssembly core.
  const config = JSON.parse(
    readFileSync(new URL('../../desktop/src-tauri/tauri.conf.json', import.meta.url), 'utf8'),
  ) as { app: { security: { csp: string; devCsp: string } } };

  it('is the web app’s policy', () => {
    expect(config.app.security.csp).toBe(contentSecurityPolicy());
    expect(config.app.security.devCsp).toBe(contentSecurityPolicy({ dev: true }));
  });
});
