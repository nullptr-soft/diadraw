// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import { AboutDialog } from './about';
import { CREDITS_URL, LICENSE_URL, creditsFor } from './credits';

describe('<dd-about>', () => {
  afterEach(() => document.body.replaceChildren());

  it.each(['web', 'desktop'])(
    'lists the shipped %s credits with their versions and licences',
    async (app) => {
      const about = new AboutDialog();
      document.body.append(about);
      await about.updateComplete;
      about.show('1.2.3', app);
      await about.updateComplete;

      expect(about.querySelector('.about-version')?.textContent).toBe('Version 1.2.3');
      expect(about.querySelector('.about-license')?.getAttribute('href')).toBe(LICENSE_URL);
      expect(about.querySelector('.about-all')?.getAttribute('href')).toBe(CREDITS_URL);
      const rows = [...about.querySelectorAll('tbody tr')].map((row) =>
        [...row.querySelectorAll('td')].map((cell) => cell.textContent),
      );
      expect(rows).toEqual(creditsFor(app).map((c) => [c.name, c.version, c.license]));
    },
  );
});
