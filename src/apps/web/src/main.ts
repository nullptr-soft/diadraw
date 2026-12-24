import { loadDiaDraw } from '@diadraw/wasm';
import logo from '../../icons/diadraw.svg';
import './app';

document.querySelector<HTMLLinkElement>('link[rel="icon"]')!.href = logo;

// The C++ core loads once; the app starts when it is ready.
const app = document.querySelector('dd-app')!;
loadDiaDraw()
  .then(async (dd) => {
    await app.start(dd);
    // The test build (`vite build --mode e2e`) runs the gesture scripts in the page, for the
    // end-to-end runner's in-process mode (src/apps/e2e). Other builds leave this out.
    if (import.meta.env.MODE === 'e2e') {
      const { runScript } = await import('./script-shell');
      (window as unknown as { diadrawRunScript?: unknown }).diadrawRunScript = (script: string) =>
        runScript(dd, script);
    }
  })
  .catch((error: unknown) => {
    app.textContent = `DiaDraw could not start: ${error instanceof Error ? error.message : String(error)}`;
  });
