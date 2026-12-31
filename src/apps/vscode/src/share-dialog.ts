/** A share link to show, and the number that identifies it to the extension. */
interface ShareRequest {
  id: number;
  file: string;
  link: string;
}

/**
 * Connects the share dialog. `show` opens it with a link, and `result` closes it once the link is
 * copied or says that copying failed.
 */
export function mountShareDialog(send: (type: string, data: object) => void) {
  const dialog = document.querySelector<HTMLDialogElement>('#share-dialog')!;
  const field = dialog.querySelector('input')!;
  const copy = dialog.querySelector<HTMLButtonElement>('.copy-link')!;
  const error = dialog.querySelector<HTMLElement>('[role=alert]')!;
  let current: number | undefined;

  dialog.querySelector<HTMLButtonElement>('.cancel')!.onclick = () => dialog.close();
  dialog.onclose = () => {
    send('dismissShare', { id: current });
    field.value = '';
    current = undefined;
  };
  copy.onclick = () => {
    copy.disabled = true;
    send('copyShare', { id: current });
  };
  field.onfocus = () => field.select();
  return {
    show({ id, file, link }: ShareRequest) {
      if (document.querySelector('dialog[open]')) {
        send('dismissShare', { id });
        return;
      }
      current = id;
      dialog.querySelector('.share-body strong')!.textContent = file;
      error.textContent = '';
      field.value = link;
      copy.disabled = false;
      dialog.showModal();
      field.focus();
      field.select();
    },

    result(id: number, failed: boolean) {
      if (id !== current || !dialog.open) {
        return;
      }
      if (failed) {
        error.textContent = 'Clipboard unavailable. Copy the selected link manually.';
        copy.disabled = false;
        field.focus();
        field.select();
      } else {
        dialog.close();
      }
    },
  };
}
