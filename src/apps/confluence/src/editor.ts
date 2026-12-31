/**
 * The DiaDraw macro's editor, which Confluence opens when the macro is inserted and from its Edit
 * button: the DiaDraw text beside a live preview, pickers for the view and the theme, and import
 * from Mermaid, PlantUML and the other formats the core reads. Save stores the text with the
 * macro (`view.submit`); Cancel leaves the macro as it was.
 *
 * The text pane is the web app's (`<dd-text>`), so it edits as the web app does: syntax colours,
 * line numbers, the core's diagnostics in the text, folding, completion as you type, Find and
 * Format with its indent and wrap settings.
 */
import { view } from '@forge/bridge';
import { loadDiaDraw, type DiaDraw, type Session } from '@diadraw/wasm';
import type { TextPane } from '@diadraw/web/text-pane';
import '@diadraw/web/text-pane';
import {
  IMPORT_FORMATS,
  STARTER_SOURCE,
  draw,
  importFileName,
  importText,
  readConfig,
  withTheme,
  type ImportFormat,
  type MacroConfig,
} from './diagram.js';

/** The page's element with this id. */
function element<T extends HTMLElement>(id: string): T {
  return document.getElementById(id) as T;
}

const text = element<TextPane>('source');
const preview = element<HTMLDivElement>('preview');
const problems = element<HTMLUListElement>('problems');
const viewPicker = element<HTMLSelectElement>('view');
const themePicker = element<HTMLSelectElement>('theme');
const saveButton = element<HTMLButtonElement>('save');
const cancelButton = element<HTMLButtonElement>('cancel');
const importButton = element<HTMLButtonElement>('import');
const importDialog = element<HTMLDialogElement>('import-dialog');
const importFormat = element<HTMLSelectElement>('import-format');
const importFile = element<HTMLInputElement>('import-file');
const importSource = element<HTMLTextAreaElement>('import-source');
const importNotes = element<HTMLParagraphElement>('import-notes');
const importApply = element<HTMLButtonElement>('import-apply');
const status = element<HTMLParagraphElement>('status');

/** The view the user picked; kept while the text changes, even if a typo hides it for a while. */
let chosenView: string | undefined;

/** Gives a picker these options, replacing the ones it has only when they differ. */
function setOptions(select: HTMLSelectElement, values: readonly string[], selected: string): void {
  const current = [...select.options].map((o) => o.value);
  if (current.length !== values.length || current.some((v, i) => v !== values[i])) {
    select.replaceChildren(
      ...values.map((value) => {
        const option = document.createElement('option');
        option.value = option.textContent = value;
        return option;
      }),
    );
  }
  select.value = selected;
}

/** The configuration to save: the text, and the view if one was chosen. */
function config(): MacroConfig {
  return { source: text.text, ...(chosenView && { view: chosenView }) };
}

/** Draws the text and updates the pickers and the list of problems. */
function redraw(dd: DiaDraw): void {
  const drawing = draw(dd, config(), 'dd-');
  setOptions(
    viewPicker,
    drawing.views,
    drawing.result.ok ? drawing.result.view : (chosenView ?? ''),
  );
  viewPicker.disabled = drawing.views.length < 2;
  setOptions(themePicker, drawing.themes, drawing.theme);
  if (drawing.result.ok) {
    preview.innerHTML = drawing.result.svg;
    preview.classList.remove('stale');
  } else {
    // Keeps the last good drawing, dimmed, while the text has errors.
    preview.classList.add('stale');
  }
  problems.replaceChildren(
    ...drawing.diagnostics.map((d) => {
      const li = document.createElement('li');
      li.className = d.severity;
      li.textContent = `${d.line}:${d.column}: ${d.message}`;
      li.addEventListener('click', () => {
        text.select(d.from, d.to);
        text.focus();
      });
      return li;
    }),
  );
  if (!drawing.result.ok && !drawing.diagnostics.length) {
    const li = document.createElement('li');
    li.className = 'error';
    li.textContent = drawing.result.message;
    problems.append(li);
  }
}

/** Replaces the whole text as one undoable edit, so Ctrl+Z brings the old text back. */
function replaceText(source: string): void {
  text.replace(source);
  text.select(0, 0);
  text.focus();
}

/**
 * Wires the text pane to the core: Format, folding, diagnostics, and completion through a session
 * that follows the text (it knows the libraries an `import` names, as the web app's does).
 */
function connectText(dd: DiaDraw, session: Session): void {
  let synced = '';
  const sync = (source: string) => {
    if (source === synced) {
      return;
    }
    synced = source;
    session.setSource(source);
  };
  text.formatter = (source, options) => dd.formatSource(source, options);
  text.folds = (source) => dd.foldRanges(source);
  text.diagnostics = (source) => {
    sync(source);
    return dd.parse(source).diagnostics;
  };
  // The pane reports a change before its completion hears of the key, as in the web app, so the
  // session completes in the text as typed.
  text.addEventListener('dd-change', (event) =>
    sync((event as CustomEvent<{ text: string }>).detail.text),
  );
  text.completion = () => ({
    typed: (inserted, caret) => session.completionTyped(inserted, caret),
    invoke: (caret) => session.completionInvoke(caret),
    caret: (caret) => session.completionCaret(caret),
    close: () => session.completionClose(),
    list: () => session.completionList(),
  });
}

/**
 * Draws the text pane dark while the page is: view.theme.enable() marks the frame's root with
 * Atlassian's `data-color-mode`, and changes it when the reader switches themes.
 */
function followColourMode(): void {
  const root = document.documentElement;
  const follow = () => {
    text.dark = root.getAttribute('data-color-mode') === 'dark';
  };
  follow();
  new MutationObserver(follow).observe(root, { attributeFilter: ['data-color-mode'] });
}

/**
 * Starts the editor on the macro's saved configuration, or on the starter diagram when it has no
 * text.
 */
async function main(): Promise<void> {
  await view.theme.enable().catch(() => undefined);
  const context = await view.getContext();
  const saved = readConfig(context.extension?.config);
  const initial = saved.source || STARTER_SOURCE;
  chosenView = saved.view;

  const dd = await loadDiaDraw();
  const session = dd.createSession(initial);
  connectText(dd, session);
  followColourMode();
  text.load(initial);
  let pending: ReturnType<typeof setTimeout> | undefined;
  const schedule = () => {
    clearTimeout(pending);
    pending = setTimeout(() => redraw(dd), 120);
  };
  redraw(dd);
  document.body.classList.remove('loading');
  text.focus();

  text.addEventListener('dd-change', schedule);
  text.addEventListener('keydown', (event) => {
    if (event.key === 's' && (event.ctrlKey || event.metaKey)) {
      event.preventDefault();
      saveButton.click();
    }
  });
  viewPicker.addEventListener('change', () => {
    chosenView = viewPicker.value;
    redraw(dd);
  });
  themePicker.addEventListener('change', () => {
    try {
      replaceText(withTheme(dd, text.text, chosenView ?? viewPicker.value, themePicker.value));
    } catch (error) {
      status.textContent = `Could not set the theme: ${String(error)}`;
    }
    redraw(dd);
  });

  saveButton.addEventListener('click', () => {
    saveButton.disabled = true;
    status.textContent = 'Saving…';
    view.submit({ config: config() }).catch((error: unknown) => {
      saveButton.disabled = false;
      status.textContent = `Could not save: ${String(error)}`;
    });
  });
  cancelButton.addEventListener('click', () => {
    void view.close();
  });

  for (const format of IMPORT_FORMATS) {
    const option = document.createElement('option');
    option.value = format.id;
    option.textContent = format.label;
    importFormat.append(option);
  }
  importButton.addEventListener('click', () => {
    importNotes.textContent = '';
    importDialog.showModal();
    importSource.focus();
  });
  importFile.addEventListener('change', async () => {
    const file = importFile.files?.[0];
    if (!file) {
      return;
    }
    importSource.value = await file.text();
    const guess = IMPORT_FORMATS.find((f) =>
      file.name.toLowerCase().endsWith(f.fileName.slice(f.fileName.lastIndexOf('.'))),
    );
    if (guess) {
      importFormat.value = guess.id;
    } else if (/\.(plantuml|pu|iuml)$/i.test(file.name)) {
      importFormat.value = 'plantuml';
    } else if (/\.(mermaid)$/i.test(file.name)) {
      importFormat.value = 'mermaid';
    } else if (/\.(xml)$/i.test(file.name)) {
      importFormat.value = 'drawio';
    }
    importFile.value = '';
  });
  importApply.addEventListener('click', (event) => {
    event.preventDefault();
    const outcome = importText(
      dd,
      importSource.value,
      importFileName(importFormat.value as ImportFormat),
    );
    if (!outcome.ok) {
      importNotes.textContent = `Could not import: ${outcome.message}`;
      return;
    }
    importDialog.close();
    chosenView = undefined;
    replaceText(outcome.source);
    redraw(dd);
    status.textContent = outcome.notes.length
      ? `Imported. Not carried over: ${outcome.notes.join('; ')}`
      : 'Imported.';
  });
}

main().catch((error: unknown) => {
  console.error('DiaDraw:', error);
  status.textContent = `DiaDraw could not start: ${error instanceof Error ? error.message : String(error)}`;
});
