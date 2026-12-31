import type { FieldProblems } from '@diadraw/wasm';
import type { DiagramCanvas } from '@diadraw/web/canvas';
import '@diadraw/web/inspector';
import type { ElementInspector } from '@diadraw/web/inspector';
import '@diadraw/web/style-panel';
import type { StylePanel } from '@diadraw/web/style-panel';
import type { DiagramProperties, Properties, Inspection } from './properties';

/**
 * Connects the web app's inspector and style panel to the extension, which holds the model: asks
 * for the properties of what is selected, shows the problems of the text typed, and sends the
 * edits. `beforeOpen` closes what else uses the panel's place.
 */
export function mountProperties(
  send: (type: string, data?: object) => void,
  saved: boolean,
  remember: (pinned: boolean) => void,
  beforeOpen: () => void,
) {
  const get = (id: string) => document.getElementById(id)!;
  const canvas = get('canvas') as DiagramCanvas;
  const inspector = document.querySelector('dd-inspector') as ElementInspector;
  const styles = document.querySelector('dd-style-panel') as StylePanel;
  const toggle = get('properties');
  const panel = get('panel');
  const pin = get('pin');
  const prompt = get('prompt');
  const problems = get('problems');
  const reverse = get('reverse');
  const inside = get('inside');
  let pinned = saved;
  let subject: Inspection | undefined;
  let loaded = false;
  let errors: FieldProblems = {};
  let timer: ReturnType<typeof setTimeout> | undefined;
  let request = 0;

  // The host runs the same core checks as the browser editor. Only show the
  // answer for the latest input on the current subject and document revision.
  inspector.checkElement = () => errors;
  inspector.checkRelationship = () => errors;
  function showErrors(next: FieldProblems) {
    errors = next;
    problems.textContent = Object.values(errors).join('\n');
    inspector.requestUpdate();
  }

  function display(open: boolean) {
    panel.hidden = !open;
    toggle.setAttribute('aria-expanded', String(open));
    pin.setAttribute('aria-pressed', String(pinned));
  }

  function refresh(file?: string) {
    if (file !== undefined) {
      styles.diagram = file;
    }
    clearTimeout(timer);
    request++;
    inside.hidden = true;
    toggle.toggleAttribute('disabled', !canvas.view);
    const { elements, relationships } = canvas.selection;
    const empty = !elements.length && !relationships.length;
    const next: Inspection | undefined =
      elements.length === 1 && !relationships.length
        ? { kind: 'element', id: elements[0]! }
        : relationships.length === 1 && !elements.length
          ? { kind: 'relationship', id: relationships[0]! }
          : empty && canvas.view
            ? { kind: 'document', id: canvas.view.view }
            : undefined;
    if (!canvas.view || (empty && subject && subject.kind !== 'document' && !pinned)) {
      display(false);
    }
    if (!canvas.view || panel.hidden || !next) {
      if (subject) {
        send('inspect');
      }
      subject = undefined;
      loaded = false;
      inspector.element = undefined;
      styles.fields = undefined;
      showErrors({});
      prompt.hidden = false;
      reverse.hidden = true;
      get('panel-title').textContent = 'Properties';
      return;
    }
    const same = subject?.id === next.id && subject?.kind === next.kind;
    subject = next;
    loaded = false;
    if (!same) {
      inspector.element = undefined;
      styles.fields = undefined;
      styles.scrollTop = 0;
      inspector.scrollTop = 0;
      showErrors({});
    }
    prompt.hidden = true;
    reverse.hidden = next.kind !== 'relationship';
    get('panel-title').textContent =
      next.kind === 'document' ? 'Diagram' : reverse.hidden ? 'Properties' : 'Connection';
    send('inspect', next);
  }

  function open(diagram = false) {
    beforeOpen();
    if (diagram) {
      canvas.selection = { elements: [], relationships: [] };
      canvas.selectedStep = undefined;
      send('selected', { element: undefined });
      subject = undefined;
    }
    display(true);
    refresh();
  }
  function close() {
    pinned = false;
    remember(false);
    display(false);
    refresh();
    canvas.focus();
  }

  if (pinned) {
    display(true);
  }
  toggle.onclick = () => (panel.hidden ? open() : close());
  get('hide').onclick = close;
  pin.onclick = () => {
    pinned = !pinned;
    remember(pinned);
    display(true);
  };
  // A new drawing can prune the old id before the edit selects the renamed or
  // reversed item. Inspect only the selection left at the end of that render.
  canvas.addEventListener('dd-select', () => {
    const current = request;
    queueMicrotask(() => {
      if (current === request) {
        refresh();
      }
    });
  });

  function fields() {
    const form = inspector.querySelector('[data-panel="' + subject!.kind + '"]')!;
    return Object.fromEntries(
      [...form.querySelectorAll<HTMLElement & { value: string }>('[data-field]')].map((field) => [
        field.dataset.field!,
        field.value,
      ]),
    );
  }
  inspector.addEventListener('input', () => {
    clearTimeout(timer);
    const serial = ++request;
    timer = setTimeout(() => {
      if (loaded && subject) {
        send('validate', { ...subject, request: serial, value: fields() });
      }
    }, 120);
  });
  inspector.addEventListener('keydown', (event) => {
    if (
      event.key === 'Escape' &&
      event.target instanceof HTMLElement &&
      event.target.dataset.field
    ) {
      clearTimeout(timer);
      request++;
      showErrors({});
    }
  });
  function commit(action: string, value?: unknown) {
    if (!subject || !loaded) {
      return;
    }
    clearTimeout(timer);
    request++;
    send('property', { ...subject, action, value });
  }
  styles.externalFile = true;
  styles.pick = (field) => {
    if (loaded && subject?.kind === 'document') {
      send('pickDiagramField', { ...subject, field });
    }
  };
  styles.addEventListener('dd-document-update', (event) => {
    if (subject?.kind === 'document') {
      commit('fields', (event as CustomEvent).detail.fields);
    }
  });
  styles.addEventListener('dd-theme-remove', (event) => {
    if (subject?.kind === 'document') {
      commit('removeTheme', (event as CustomEvent).detail.name);
    }
  });
  styles.addEventListener('dd-kind-update', (event) => {
    if (subject?.kind === 'document') {
      commit('kind', (event as CustomEvent).detail);
    }
  });
  styles.addEventListener('dd-import-update', (event) => {
    if (subject?.kind === 'document') {
      commit('import', (event as CustomEvent).detail);
    }
  });
  styles.addEventListener('dd-contents-update', (event) => {
    if (subject?.kind === 'document') {
      commit('contents', (event as CustomEvent).detail);
    }
  });
  styles.addEventListener('dd-layout-update', (event) => {
    if (subject?.kind === 'document') {
      commit('layout', (event as CustomEvent).detail);
    }
  });
  styles.addEventListener('click', (event) => {
    if (event.target instanceof Element && event.target.closest('[data-action="export"]')) {
      get('export').click();
    }
  });
  reverse.onclick = () => commit('reverse');
  inspector.addEventListener('dd-update', () => commit('fields', fields()));
  inspector.addEventListener('dd-update-relationship', () => commit('fields', fields()));
  inspector.addEventListener('dd-style-tag', (e) => commit('tag', (e as CustomEvent).detail.tag));
  inspector.addEventListener('dd-flow-update', (e) =>
    commit('direction', (e as CustomEvent).detail.direction),
  );

  function receive(
    data: Inspection & {
      type: string;
      properties?: Properties;
      diagram?: DiagramProperties;
      request?: number;
      problems?: FieldProblems;
      message?: string;
    },
  ) {
    if (
      !subject ||
      subject.id !== data.id ||
      subject.kind !== data.kind ||
      (data.request !== undefined && data.request !== request)
    ) {
      return;
    }
    if (data.type === 'validation') {
      showErrors(data.problems ?? {});
    } else if (data.type === 'propertyError') {
      problems.textContent = data.message ?? '';
    } else if (data.diagram && subject.kind === 'document') {
      Object.assign(styles, data.diagram);
      loaded = true;
      showErrors({});
    } else if (data.properties && subject.kind !== 'document') {
      const { element, relationship, interior, ...options } = data.properties;
      if (element && interior) {
        inside.hidden = false;
        inside.title = interior.exists ? 'Open Inside' : 'New Interior View';
        inside.setAttribute('aria-label', inside.title);
        inside.onclick = () => send('inside', { id: data.id, create: !interior.exists });
      }
      // The message leaves out what is undefined: no direction to set must clear the last one.
      Object.assign(inspector, { flow: undefined }, options);
      inspector.drawn = canvas.drawnStyle(subject.id);
      if (element) {
        inspector.element = element;
      } else {
        inspector.relationship = relationship;
      }
      loaded = true;
      showErrors({});
    } else {
      prompt.hidden = false;
      inspector.element = undefined;
      loaded = false;
    }
  }
  function suspend(active: boolean) {
    display(!active && pinned);
    refresh();
  }

  return { open, refresh, receive, suspend };
}
