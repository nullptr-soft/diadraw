// @vitest-environment happy-dom
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { lastPassed, wireViewDrag } from './view-drag';

/** The height of an item of the test's menu. */
const HEIGHT = 20;

describe('lastPassed', () => {
  const middles = [10, 30, 50, 70];

  it('is the last item that the dragged one passes on its way to the pointer', () => {
    expect(lastPassed(1, middles, 55)).toBe(2);
    expect(lastPassed(1, middles, 500)).toBe(3);
    expect(lastPassed(2, middles, 25)).toBe(1);
    expect(lastPassed(2, middles, -5)).toBe(0);
  });

  it('is none until the pointer is past the middle of a neighbour', () => {
    expect(lastPassed(1, middles, 49)).toBeUndefined();
    expect(lastPassed(1, middles, 11)).toBeUndefined();
    expect(lastPassed(0, middles, -100)).toBeUndefined();
    expect(lastPassed(3, middles, 100)).toBeUndefined();
  });
});

describe('Dragging a view in a menu', () => {
  const move = vi.fn<(id: string, past: string) => void>();
  const chosen = vi.fn<(id: string) => void>();

  /** The buttons of the menu: four views, and the command after them. */
  type Items = Record<'login' | 'one' | 'two' | 'three' | 'command', HTMLButtonElement>;

  let items: Items;

  /** A pointer event at the height `y`, sent to the item that has the pointer. */
  const pointer = (type: string, item: HTMLElement, y: number, more: PointerEventInit = {}) =>
    item.dispatchEvent(
      new PointerEvent(type, {
        bubbles: true,
        isPrimary: true,
        button: 0,
        pointerType: 'mouse',
        clientY: y,
        ...more,
      }),
    );

  beforeEach(() => {
    move.mockReset();
    chosen.mockReset();
    const root = document.createElement('div');
    root.innerHTML = '<div class="menu"></div>';
    const menu = root.firstElementChild!;
    document.body.replaceChildren(root);
    /** Adds a button to the menu, a place below the last one; `one` is at the top of the window. */
    const button = (role: string, action: string, value: string) => {
      const item = document.createElement('button');
      item.setAttribute('role', role);
      Object.assign(item.dataset, { action, value });
      const top = (menu.childElementCount - 1) * HEIGHT;
      item.getBoundingClientRect = () => new DOMRect(0, top, 100, HEIGHT);
      item.getClientRects = () => [item.getBoundingClientRect()] as unknown as DOMRectList;
      item.setPointerCapture = vi.fn<(id: number) => void>();
      item.releasePointerCapture = vi.fn<(id: number) => void>();
      menu.append(item);
      return item;
    };
    items = {
      login: button('menuitemradio', 'view', 'login'),
      one: button('menuitemradio', 'view', 'one'),
      two: button('menuitemradio', 'view', 'two'),
      three: button('menuitemradio', 'view', 'three'),
      command: button('menuitem', 'view-action', 'new'),
    };
    root.addEventListener('click', (e) => chosen((e.target as HTMLElement).dataset.value!));
    // The first view, a scenario's, is not written in the text.
    wireViewDrag(root, () => ['one', 'two', 'three'], move);
  });

  // A click right after a drag is its own; later ones choose a view again.
  afterEach(() => new Promise((done) => setTimeout(done)));

  it('moves it past the last view that it passed, and does not choose it', () => {
    const { one, two, three } = items;
    pointer('pointerdown', one, 10);
    pointer('pointermove', one, 35);
    expect(one.dataset.dragged).toBe('');
    expect(two.dataset.drop).toBe('after');
    pointer('pointermove', one, 55);
    expect([two.dataset.drop, three.dataset.drop]).toEqual([undefined, 'after']);
    pointer('pointerup', one, 55);
    one.click();
    expect(move.mock.calls).toEqual([['one', 'three']]);
    expect(chosen).not.toHaveBeenCalled();
    expect([one.dataset.dragged, three.dataset.drop]).toEqual([undefined, undefined]);

    pointer('pointerdown', three, 50);
    pointer('pointermove', three, 5);
    expect(one.dataset.drop).toBe('before');
    pointer('pointerup', three, 5);
    expect(move.mock.lastCall).toEqual(['three', 'one']);
  });

  it('goes no further than the views that the text writes', () => {
    const { login, one, three } = items;
    pointer('pointerdown', three, 50);
    pointer('pointerup', three, -500);
    expect(move.mock.calls).toEqual([['three', 'one']]);
    pointer('pointerdown', login, -10);
    pointer('pointermove', login, 55);
    expect([login.dataset.dragged, one.dataset.drop]).toEqual([undefined, undefined]);
    pointer('pointerup', login, 55);
    expect(move).toHaveBeenCalledTimes(1);
  });

  it('leaves a click as it is, and a finger to scroll the menu', () => {
    const { one } = items;
    pointer('pointerdown', one, 10);
    pointer('pointermove', one, 13);
    pointer('pointerup', one, 13);
    one.click();
    expect(chosen).toHaveBeenCalledWith('one');
    pointer('pointerdown', one, 10, { pointerType: 'touch' });
    pointer('pointermove', one, 55, { pointerType: 'touch' });
    pointer('pointerup', one, 55, { pointerType: 'touch' });
    pointer('pointerdown', one, 10, { button: 2 });
    pointer('pointerup', one, 55, { button: 2 });
    expect(move).not.toHaveBeenCalled();
  });

  it('ends without a move when the pointer is taken away or the menu closes', () => {
    const { one, two } = items;
    pointer('pointerdown', one, 10);
    pointer('pointermove', one, 35);
    pointer('pointercancel', one, 35);
    expect([one.dataset.dragged, two.dataset.drop]).toEqual([undefined, undefined]);
    pointer('pointerup', one, 55);

    pointer('pointerdown', one, 10);
    pointer('pointermove', one, 35);
    one.getClientRects = () => [] as unknown as DOMRectList;
    pointer('pointermove', one, 45);
    expect(one.releasePointerCapture).toHaveBeenCalled();
    pointer('pointerup', one, 55);
    expect(two.dataset.drop).toBeUndefined();
    expect(move).not.toHaveBeenCalled();
  });

  it('chooses nothing when the menu closes under a press that did not move', () => {
    const { one } = items;
    pointer('pointerdown', one, 10);
    one.getClientRects = () => [] as unknown as DOMRectList;
    pointer('pointerup', one, 10);
    one.click();
    expect(chosen).not.toHaveBeenCalled();
    expect(move).not.toHaveBeenCalled();
  });
});
