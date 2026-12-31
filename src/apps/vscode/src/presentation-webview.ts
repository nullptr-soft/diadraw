import type { Slide } from './presentation';

declare function acquireVsCodeApi(): { postMessage(message: object): void };

const host = acquireVsCodeApi();
const image = document.querySelector('img')!;
const back = document.querySelector<HTMLButtonElement>('#back')!;
const forward = document.querySelector<HTMLButtonElement>('#forward')!;
const exit = document.querySelector<HTMLButtonElement>('#exit')!;
/** Asks the extension for the next or previous view, unless there is only one. */
function step(direction: 1 | -1) {
  if (!forward.disabled) {
    host.postMessage({ type: 'step', direction });
  }
}
back.onclick = () => step(-1);
forward.onclick = () => step(1);
exit.onclick = () => host.postMessage({ type: 'exit' });

window.addEventListener('keydown', (event) => {
  if (event.ctrlKey || event.metaKey || event.altKey || event.defaultPrevented) {
    return;
  }
  switch (event.key) {
    case 'Escape':
      exit.click();
      break;
    case 'ArrowRight':
    case 'PageDown':
    case ' ':
      step(1);
      break;
    case 'ArrowLeft':
    case 'PageUp':
      step(-1);
      break;
    default:
      return;
  }
  event.preventDefault();
});

window.addEventListener('message', ({ data }: MessageEvent<Slide>) => {
  document.querySelector('strong')!.textContent = data.view ?? '';
  document.querySelector('small')!.textContent =
    data.count > 1 ? `${data.index} / ${data.count}` : '';
  back.disabled = forward.disabled = data.count < 2;
  document.querySelector('p')!.textContent = data.error ?? '';
  image.hidden = !data.svg;
  image.alt = data.view ?? '';
  if (data.svg) {
    // Use an image, never document markup, for user-authored diagrams.
    image.src = 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(data.svg);
  } else {
    image.removeAttribute('src');
  }
});
exit.focus();
host.postMessage({ type: 'ready' });
