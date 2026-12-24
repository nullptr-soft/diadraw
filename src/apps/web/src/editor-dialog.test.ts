// @vitest-environment happy-dom
import { html } from 'lit';
import { afterEach, describe, expect, it, vi } from 'vitest';
import { EditorDialog } from './editor-dialog';

afterEach(() => {
  document.body.replaceChildren();
  vi.restoreAllMocks();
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
