// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import { closeMenu, currentMenu, wireMenus } from './menus';

function page() {
  document.body.innerHTML = `<div id="root">
    <nav class="menus"><button data-menu="help">Help</button></nav>
    <div class="menu" data-menu-for="help" hidden>
      <button data-menu="examples">Examples</button>
      <button data-menu="more">More</button>
    </div>
    <div class="menu" data-menu-for="examples" hidden><button data-action="example">c4</button></div>
    <div class="menu" data-menu-for="more" hidden><button data-action="other">x</button></div>
  </div>`;
  const root = document.getElementById('root')!;
  wireMenus(root);
  const menu = (name: string) => root.querySelector<HTMLElement>(`[data-menu-for="${name}"]`)!;
  const opener = (name: string) => root.querySelector<HTMLElement>(`[data-menu="${name}"]`)!;
  return { menu, opener };
}

afterEach(() => {
  closeMenu();
  document.body.replaceChildren();
});

describe('submenus', () => {
  it('keep the menu they open from open', () => {
    const { menu, opener } = page();
    opener('help').click();
    opener('examples').click();
    expect(menu('help').hidden).toBe(false);
    expect(menu('examples').hidden).toBe(false);
    expect(currentMenu()).toBe(menu('examples'));
  });

  it('replace a sibling submenu, and close with their menu when an item is chosen', () => {
    const { menu, opener } = page();
    opener('help').click();
    opener('examples').click();
    opener('more').click();
    expect(menu('examples').hidden).toBe(true);
    expect(menu('more').hidden).toBe(false);
    expect(menu('help').hidden).toBe(false);
    menu('more').querySelector<HTMLElement>('[data-action]')!.click();
    expect(menu('more').hidden).toBe(true);
    expect(menu('help').hidden).toBe(true);
  });

  it('close one level at a time with Escape', () => {
    const { menu, opener } = page();
    opener('help').click();
    opener('examples').click();
    document.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape' }));
    expect(menu('examples').hidden).toBe(true);
    expect(menu('help').hidden).toBe(false);
    document.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape' }));
    expect(menu('help').hidden).toBe(true);
  });
});
