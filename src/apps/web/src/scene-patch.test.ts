// @vitest-environment happy-dom
import { describe, expect, it } from 'vitest';
import { patchScene } from './scene-patch';

const NS = 'http://www.w3.org/2000/svg';

function drawn(content: string): SVGGElement {
  const g = document.createElementNS(NS, 'g');
  g.innerHTML = content;
  return g;
}

const node = (id: string, x = 0) =>
  `<g class="dd-node" data-id="${id}"><rect x="${x}" width="10"/><text>${id}</text></g>`;
const line = (id: string) => `<g class="dd-edge" data-id="${id}"><path d="M0,0 L1,1"/></g>`;

describe('patchScene', () => {
  it('replaces what differs and keeps the rest', () => {
    const scene = drawn(['<defs/>', node('a'), node('b'), line('l')].join('\n'));
    const [defs, a, b, l] = scene.children;
    patchScene(scene, drawn(['<defs/>', node('a'), node('b', 5), line('l')].join('\n')));
    expect([...scene.children]).toEqual([defs, a, scene.children[2], l]);
    expect(scene.children[0]).toBe(defs);
    expect(scene.children[1]).toBe(a);
    expect(scene.children[2]).not.toBe(b);
    expect(scene.children[3]).toBe(l);
    expect(scene.innerHTML).toBe(drawn(`<defs/>${node('a')}${node('b', 5)}${line('l')}`).innerHTML);
  });

  it('keeps an element through a new order, additions and removals', () => {
    const scene = drawn(node('a') + node('b') + node('c'));
    const [a, , c] = scene.children;
    patchScene(scene, drawn(node('c') + node('new') + node('a')));
    expect(scene.children).toHaveLength(3);
    expect(scene.children[0]).toBe(c);
    expect(scene.children[2]).toBe(a);
  });

  it('keeps one of several items alike for each there still is', () => {
    const part = '<path class="dd-lifeline" d="M0,0"/>';
    const scene = drawn(part + part + part);
    const [first, second] = scene.children;
    patchScene(scene, drawn(part + part));
    expect(scene.children).toHaveLength(2);
    expect(scene.children[0]).toBe(first);
    expect(scene.children[1]).toBe(second);
  });

  it('keeps the arrowheads that stay when another comes or goes', () => {
    const head = (id: string) => `<marker id="${id}"><path d="M0,0"/></marker>`;
    const scene = drawn(`<defs>${head('black')}</defs>${line('l')}`);
    const [defs, l] = scene.children;
    const black = defs!.firstElementChild;
    patchScene(scene, drawn(`<defs>${head('a')}${head('black')}${head('z')}</defs>${line('l')}`));
    expect(scene.firstElementChild).toBe(defs);
    expect([...defs!.children].map((m) => m.id)).toEqual(['a', 'black', 'z']);
    expect(defs!.children[1]).toBe(black);
    patchScene(scene, drawn(`<defs>${head('black')}</defs>${line('l')}`));
    expect([...defs!.children]).toEqual([black]);
    expect(scene.children[1]).toBe(l);
  });

  it('moves only what was brought to the front', () => {
    const scene = drawn(node('a') + node('b') + node('c') + node('d'));
    const [a] = scene.children;
    const moved: Node[] = [];
    const insert = scene.insertBefore.bind(scene);
    scene.insertBefore = <T extends Node>(item: T, before: Node | null): T => {
      moved.push(item);
      return insert(item, before);
    };
    patchScene(scene, drawn(node('b') + node('c') + node('d') + node('a')));
    expect(moved).toHaveLength(1);
    expect(moved[0]).toBe(a);
    expect(scene.lastElementChild).toBe(a);
  });

  it('ends as a new drawing would, whatever was drawn', () => {
    // A small generator, seeded so a failure repeats.
    let seed = 11;
    const random = (below: number) => {
      seed = (seed * 48271) % 2147483647;
      return seed % below;
    };
    const item = () => {
      const id = 'abcdef'[random(6)]!;
      const defs = `<defs><marker id="${id}"/><marker id="m"/></defs>`;
      return [node(id, random(2)), line(id), defs, `<text>${id}</text>`][random(4)]!;
    };
    const scene = drawn('');
    for (let i = 0; i < 300; i++) {
      const items = Array.from({ length: random(9) }, item).join('');
      patchScene(scene, drawn(items));
      expect(scene.innerHTML).toBe(drawn(items).innerHTML);
    }
  });
});
