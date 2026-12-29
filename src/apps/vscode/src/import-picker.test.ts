// @vitest-environment happy-dom
import { afterEach, expect, it, vi } from 'vitest';
import { showImport } from './import-picker';

afterEach(() => document.body.replaceChildren());

it('selects one format and allows draw.io properties to be changed', () => {
  const choose = vi.fn();
  showImport(true, choose);
  const dialog = document.querySelector('dialog')!;
  const buttons = dialog.querySelectorAll<HTMLButtonElement>('.import-formats button');
  expect([...buttons].map((button) => button.firstChild?.textContent)).toEqual([
    'Mermaid',
    'PlantUML',
    'Structurizr',
    'draw.io',
    'BPMN',
    'DMN',
    'CMMN',
  ]);
  const submit = dialog.querySelector<HTMLButtonElement>('.choose')!;
  expect(submit.disabled).toBe(true);
  const options = dialog.querySelector<HTMLElement>('.import-options')!;
  buttons[3]!.click();
  expect(options.hidden).toBe(false);
  const keep = dialog.querySelector('input')!;
  expect(keep.checked).toBe(true);
  keep.click();
  buttons[1]!.click();
  expect(options.hidden).toBe(true);
  expect(buttons[3]!.getAttribute('aria-pressed')).toBe('false');
  buttons[3]!.click();
  submit.click();
  expect(choose).toHaveBeenCalledExactlyOnceWith('draw.io', false);
  expect(dialog.open).toBe(false);
});

it('cancels without opening a file and respects another modal', () => {
  const choose = vi.fn();
  showImport(false, choose);
  showImport(true, choose);
  expect(document.querySelectorAll('dialog')).toHaveLength(1);
  expect(document.querySelector('input')!.checked).toBe(false);
  document.querySelector<HTMLButtonElement>('.cancel')!.click();
  expect(choose).not.toHaveBeenCalled();
});
