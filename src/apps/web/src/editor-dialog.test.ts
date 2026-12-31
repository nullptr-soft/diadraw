// @vitest-environment happy-dom
import { html } from 'lit';
import { afterEach, describe, expect, it, vi } from 'vitest';
import { EditorDialog } from './editor-dialog';

afterEach(() => {
  document.body.replaceChildren();
  vi.restoreAllMocks();
});

describe('Keyboard shortcuts dialog', () => {
  it('shows an arrow key as the menus do and stores it by the name the browser gives it', () => {
    const dialog = new EditorDialog();
    document.body.append(dialog);
    const keys: Record<string, string> = { 'move-up': 'Alt+ArrowUp', save: 'Ctrl+S' };
    const changed = vi.fn();
    dialog.editKeys(keys, changed);
    const field = dialog.querySelector<HTMLInputElement>('[name=key]')!;
    expect(dialog.querySelector('option')!.textContent).toBe('move up · Alt+↑');
    expect(field.value).toBe('Alt+↑');
    const press = new KeyboardEvent('keydown', { key: 'ArrowDown', altKey: true, shiftKey: true });
    press.getModifierState = () => false; // happy-dom has none
    field.dispatchEvent(press);
    expect(field.value).toBe('Alt+Shift+↓');
    dialog.querySelector<HTMLButtonElement>('button[type=submit]')!.click();
    expect(keys['move-up']).toBe('Alt+Shift+ArrowDown');
    expect(changed).toHaveBeenCalledOnce();
  });
});

describe('Share link dialog', () => {
  it('keeps the original named snapshot selectable on clipboard failure', async () => {
    const dialog = new EditorDialog();
    document.body.append(dialog);
    vi.spyOn(navigator.clipboard, 'writeText').mockRejectedValue(new Error('denied'));
    const url = 'https://example.org/app/#v1:AwA';
    await dialog.share('Draft.draw', Promise.resolve(url), () => true, vi.fn());
    dialog.querySelector<HTMLButtonElement>('button[type=submit]')!.click();
    await vi.waitFor(() => expect(dialog.textContent).toContain('Copy the link manually'));
    expect(dialog.textContent).toContain('Draft.draw');
    expect(dialog.querySelector('input')!.value).toBe(url);
  });

  it('does not replace a newer dialog if a clipboard request fails later', async () => {
    const dialog = new EditorDialog();
    document.body.append(dialog);
    let fail!: () => void;
    const write = vi.spyOn(navigator.clipboard, 'writeText').mockImplementation(
      () =>
        new Promise<void>((_, reject) => {
          fail = () => reject(new Error('denied'));
        }),
    );
    await dialog.share('Old.draw', Promise.resolve('old'), () => true, vi.fn());
    dialog.querySelector<HTMLButtonElement>('button[type=submit]')!.click();
    expect(write).toHaveBeenCalledWith('old');
    dialog.show('Export diagram', html`New`, 'Export', vi.fn());
    fail();
    await new Promise((resolve) => setTimeout(resolve, 0));
    expect(dialog.querySelector('h2')!.textContent).toBe('Export diagram');
  });

  it('ignores a link that finishes after the document changed', async () => {
    const dialog = new EditorDialog();
    document.body.append(dialog);
    await dialog.share('Old.draw', Promise.resolve('old'), () => false, vi.fn());
    expect(dialog.querySelector('dialog[open]')).toBeNull();
  });
});
