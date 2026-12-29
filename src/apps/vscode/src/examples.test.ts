import { readdirSync, readFileSync } from 'node:fs';
import { expect, it } from 'vitest';
import { loadDiaDraw } from '@diadraw/wasm';
import { EMPTY_DIAGRAM } from '@diadraw/web/clear-canvas';
import { catalog, choices } from './examples';

const root = new URL('../../../../corpus/', import.meta.url);
const files = Object.fromEntries(
  readdirSync(root)
    .filter((name) => name.endsWith('.draw'))
    .map((name) => [name, readFileSync(new URL(name, root), 'utf8')]),
);
const checkout = readFileSync(new URL('../../web/src/checkout.draw', import.meta.url), 'utf8');
const groups = catalog(files, checkout);

it('offers the full web catalog, including the two-view checkout walkthrough', async () => {
  const dd = await loadDiaDraw();
  expect(choices(groups)[0]!.entries[0]).not.toHaveProperty('source');
  expect(groups.map((g) => g.label)).toEqual(['BPMN', 'C4', 'ER', 'Flowchart', 'UML']);
  const entries = groups.flatMap((group) => group.entries);
  expect(entries.map((x) => x.name + '.draw').sort()).toEqual(Object.keys(files).sort());
  expect(entries.find((x) => x.title === 'CI pipeline')).toBeDefined();
  const shop = entries.find((x) => x.title === 'Shop checkout')!;
  expect(shop.source).toBe(checkout);
  for (const source of [EMPTY_DIAGRAM, ...entries.map((x) => x.source)]) {
    const session = dd.createSession(source);
    try {
      const { views, diagnostics } = session.state();
      expect(diagnostics.filter((d) => d.severity === 'error')).toEqual([]);
      expect(views.length).toBeGreaterThan(0);
      if (source === checkout) {
        expect(views.map((v) => v.id)).toEqual(['Overview', 'Components']);
      }
      expect(session.render(views[0]!.id).view).toBe(views[0]!.id);
    } finally {
      session.dispose();
    }
  }
});
