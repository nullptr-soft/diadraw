// @vitest-environment happy-dom
import { beforeEach, describe, expect, it } from 'vitest';
import {
  addRecent,
  clearRecent,
  MAX_RECENT,
  recentFiles,
  recentLabel,
  removeRecent,
} from './recent';

describe('recent files', () => {
  beforeEach(() => localStorage.clear());

  it('keeps the newest first, once each, up to the limit', () => {
    addRecent('/a/one.draw');
    addRecent('/b/two.draw');
    addRecent('/a/one.draw');
    expect(recentFiles()).toEqual(['/a/one.draw', '/b/two.draw']);
    for (let n = 0; n < MAX_RECENT + 3; n++) {
      addRecent(`/c/${n}.draw`);
    }
    expect(recentFiles()).toHaveLength(MAX_RECENT);
    expect(recentFiles()[0]).toBe(`/c/${MAX_RECENT + 2}.draw`);
  });

  it('forgets one or all, and survives a damaged entry', () => {
    addRecent('/a/one.draw');
    addRecent('/b/two.draw');
    removeRecent('/a/one.draw');
    expect(recentFiles()).toEqual(['/b/two.draw']);
    clearRecent();
    expect(recentFiles()).toEqual([]);
    localStorage.setItem('diadraw.recent', '{not json');
    expect(recentFiles()).toEqual([]);
  });

  it('names a file by its name and folder', () => {
    expect(recentLabel('/Users/me/Shop/checkout.draw')).toBe('checkout.draw — Shop');
    expect(recentLabel('C:\\Users\\me\\bank.draw')).toBe('bank.draw — me');
    expect(recentLabel('solo.draw')).toBe('solo.draw');
  });
});
