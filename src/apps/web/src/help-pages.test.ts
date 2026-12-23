import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { HELP_PAGES, WEBSITE_URL, helpPageUrl } from './help-pages';

const root = new URL('../../../../', import.meta.url);
const read = (path: string): string => readFileSync(new URL(path, root), 'utf8');

describe('Help pages', () => {
  it('opens each page under the website', () => {
    expect(helpPageUrl('language')).toBe(`${WEBSITE_URL}reference/dsl/`);
    expect(helpPageUrl('nothing')).toBeUndefined();
    for (const page of HELP_PAGES) {
      expect(helpPageUrl(page.id)).toBe(WEBSITE_URL + page.path);
    }
  });

  it('lists the same pages, in the same order, as the native apps', () => {
    // Adjacent string literals joined, as the compiler joins them: clang-format splits long ones.
    const header = read('src/host/include/host/help_pages.hpp').replace(/"\s+"/g, '');
    const native = [...header.matchAll(/^\s*\{\s*"([a-z]+)",\s*"[^"]+",\s*"([^"]+)",/gm)].map(
      (m) => ({
        id: m[1],
        path: m[2],
      }),
    );
    expect(native).toEqual(HELP_PAGES.map(({ id, path }) => ({ id, path })));
    for (const page of HELP_PAGES) {
      expect(header).toContain(`"${page.about}"`);
    }
  });

  it('uses the website the native apps use', () => {
    const cmake = read('src/host/CMakeLists.txt');
    expect(cmake).toContain(`set(DIADRAW_WEBSITE_URL "${WEBSITE_URL}" CACHE STRING`);
  });
});
