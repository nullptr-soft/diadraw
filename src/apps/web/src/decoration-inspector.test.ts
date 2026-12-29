// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { Decoration } from '@diadraw/wasm';
import type { DecorationEditDetail } from './decoration-inspector';
import { editedDecoration } from './decoration-inspector';
import './decoration-inspector';

const NOTE: Decoration = { kind: 'note', text: 'Note', reference: 'a', placement: 'right-of' };

afterEach(() => document.body.replaceChildren());

describe('editedDecoration', () => {
  it('sets the text, and leaves a legend, which has none, as it is', () => {
    expect(editedDecoration(NOTE, 'text', 'Retries twice')).toEqual({
      ...NOTE,
      text: 'Retries twice',
    });
    const legend: Decoration = { kind: 'legend' };
    expect(editedDecoration(legend, 'text', 'x')).toBe(legend);
  });

  it('sets a key of the look, and an empty value takes it away with an empty look', () => {
    const filled = editedDecoration(NOTE, 'fill', ' #fee ');
    expect(filled.style).toEqual({ fill: '#fee' });
    const bold = editedDecoration(filled, 'bold', 'true');
    expect(bold.style).toEqual({ fill: '#fee', bold: 'true' });
    expect(editedDecoration(bold, 'bold', '').style).toEqual({ fill: '#fee' });
    expect(editedDecoration(filled, 'fill', '')).toEqual(NOTE);
  });

  it("drops a box's blank label, keeps a note's text, and gives a legend no bold", () => {
    const box: Decoration = { kind: 'box', text: 'Box', around: ['a', 'b'] };
    expect(editedDecoration(box, 'text', '  ')).toEqual({ kind: 'box', around: ['a', 'b'] });
    expect(editedDecoration(NOTE, 'text', '')).toBe(NOTE);
    const legend: Decoration = { kind: 'legend' };
    expect(editedDecoration(legend, 'bold', 'true')).toBe(legend);
    expect(editedDecoration(legend, 'italic', 'true').style).toEqual({ italic: 'true' });
  });
});

describe('<dd-decoration-inspector>', () => {
  it('says the decoration is of this view only, and fires its edit with its index', async () => {
    const el = document.createElement('dd-decoration-inspector');
    document.body.append(el);
    expect(el.hidden).toBe(true);
    el.decoration = { index: 2, view: 'overview', decoration: NOTE };
    await el.updateComplete;
    expect(el.hidden).toBe(false);
    expect(el.textContent).toContain('In this view only');
    expect(el.textContent).toContain('overview');
    const edits: DecorationEditDetail[] = [];
    el.addEventListener('dd-decoration-edit', (e) =>
      edits.push((e as CustomEvent<DecorationEditDetail>).detail),
    );
    const text = el.querySelector<HTMLTextAreaElement>('[data-decoration-field="text"]')!;
    text.value = 'Retries twice';
    text.dispatchEvent(new Event('change'));
    expect(edits).toEqual([{ index: 2, decoration: { ...NOTE, text: 'Retries twice' } }]);
    el.decoration = undefined;
    expect(el.hidden).toBe(true);
  });

  it('shows no text field for a legend', async () => {
    const el = document.createElement('dd-decoration-inspector');
    document.body.append(el);
    el.decoration = { index: 0, view: 'default', decoration: { kind: 'legend' } };
    await el.updateComplete;
    expect(el.querySelector('[data-decoration-field="text"]')).toBeNull();
    expect(el.querySelector('[data-decoration-field="fill"]')).not.toBeNull();
    expect(el.querySelector('[data-decoration-field="bold"]')).toBeNull();
    expect(el.querySelector('[data-decoration-field="italic"]')).not.toBeNull();
  });
});
