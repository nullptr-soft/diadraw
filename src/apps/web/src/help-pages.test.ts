import { existsSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { HELP_PAGES, MENU_HELP_PAGES, WEBSITE_URL, helpPageUrl } from './help-pages';
import { TUTORIALS } from './tutorial-list';

describe('Help pages', () => {
  it('opens each page under the website', () => {
    expect(helpPageUrl('language')).toBe(`${WEBSITE_URL}language/`);
    expect(helpPageUrl('nothing')).toBeUndefined();
    for (const page of HELP_PAGES) {
      expect(helpPageUrl(page.id)).toBe(WEBSITE_URL + page.path);
    }
  });

  it('opens a page of the guide by its name, and nothing for what is no such name', () => {
    expect(helpPageUrl('guide/what-a-view-shows')).toBe(`${WEBSITE_URL}guide/what-a-view-shows/`);
    for (const id of [
      'guide/',
      'guide/../tutorial',
      'guide/a/b',
      'guide/What',
      'guide/a b',
      'guide/-a',
      'guide/a-',
      'guide/a?b=1',
      'guide/https://example.com',
      'guides/what-a-view-shows',
    ]) {
      expect(helpPageUrl(id), id).toBeUndefined();
    }
  });

  it('opens the page each tutorial says goes deeper', () => {
    for (const { id, finish } of TUTORIALS) {
      if (finish.deeper) {
        expect(helpPageUrl(`guide/${finish.deeper.page}`), id).toBe(
          `${WEBSITE_URL}guide/${finish.deeper.page}/`,
        );
      }
    }
  });

  // The site's build checks HELP_PAGES (site/scripts/moved.mjs); a tutorial's page is checked here.
  it('names a chapter that the website has under guide/ as each tutorial’s deeper page', async () => {
    const repository = new URL('../../../../', import.meta.url);
    // The chapters that the website has in another section, at another address.
    const { placed } = (await import(new URL('site/scripts/sections.mjs', repository).href)) as {
      placed: ReadonlyMap<string, string>;
    };
    for (const { id, finish } of TUTORIALS) {
      if (finish.deeper) {
        const chapter = `docs/guide/${finish.deeper.page}.md`;
        expect(existsSync(new URL(chapter, repository)), `${id}: ${chapter}`).toBe(true);
        expect(placed.get(chapter), `${id}: ${chapter} moved`).toBeUndefined();
      }
    }
  });

  it('keeps the website’s Tutorial for VS Code and leaves it out of the app’s Help menu', () => {
    expect(HELP_PAGES.map((page) => page.id)).toContain('tutorial');
    expect(MENU_HELP_PAGES.map((page) => page.id)).toEqual([
      'concepts',
      'language',
      'guide',
      'libraries',
    ]);
  });
});
