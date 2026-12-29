import { describe, expect, it } from 'vitest';
import { HELP_PAGES, WEBSITE_URL, helpPageUrl } from './help-pages';

describe('Help pages', () => {
  it('opens each page under the website', () => {
    expect(helpPageUrl('language')).toBe(`${WEBSITE_URL}reference/dsl/`);
    expect(helpPageUrl('nothing')).toBeUndefined();
    for (const page of HELP_PAGES) {
      expect(helpPageUrl(page.id)).toBe(WEBSITE_URL + page.path);
    }
  });
});
