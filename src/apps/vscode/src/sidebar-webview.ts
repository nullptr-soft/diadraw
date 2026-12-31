import type { ShapePage } from './shapes';

/** What the gallery is filtered by, kept while the sidebar is hidden. */
interface Filter {
  query: string;
  library: string;
}
declare function acquireVsCodeApi(): {
  postMessage(message: object): void;

  getState(): Filter | undefined;

  setState(value: Filter): void;
};

const host = acquireVsCodeApi();
/** The page's element with this id. */
const get = <T extends HTMLElement = HTMLElement>(id: string) => document.getElementById(id) as T;
const query = get<HTMLInputElement>('query');
const library = get<HTMLSelectElement>('library');
const results = get('results');
const more = get<HTMLButtonElement>('more');
const saved = host.getState();
let revision: number | undefined;
let request = 0;
let count = 0;
let ready = false;
let group: string | undefined;
let timer: ReturnType<typeof setTimeout> | undefined;

let pendingKey: string | undefined;
let focusNext = false;
/**
 * Asks the extension for matching shapes: the first ones, or with `append` those after the ones
 * shown. `key` is the keyboard key, Enter or the down arrow, to apply to the first shape when they
 * arrive.
 */
function search(append = false, key?: string) {
  pendingKey = key;
  clearTimeout(timer);
  if (!ready) {
    return;
  }
  if (!append) {
    results.inert = true;
    get('gallery').scrollTop = 0;
    count = 0;
    group = undefined;
    results.replaceChildren();
    more.hidden = true;
  }
  focusNext = append && document.activeElement === more;
  more.disabled = true;
  const filter = { query: query.value, library: library.value };
  host.setState(filter);
  host.postMessage({ type: 'search', request: ++request, offset: count, ...filter });
}

/** Adds the shapes that arrived to the gallery, under a heading for each group. */
function show({ tiles, total }: ShapePage) {
  const previous = count;
  for (const tile of tiles) {
    if (tile.group !== group) {
      group = tile.group;
      const title = document.createElement('h3');
      title.textContent = group;
      results.append(title, document.createElement('section'));
    }
    const button = document.createElement('button');
    button.title = tile.title;
    button.disabled = revision === undefined;
    const icon = document.createElement('span');
    icon.setAttribute('aria-hidden', 'true');
    if (tile.icon) {
      const image = document.createElement('img');
      image.alt = '';
      image.src = 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(tile.icon);
      icon.append(image);
    } else {
      icon.textContent = tile.fragment ? '{ }' : '□';
    }
    const label = document.createElement('span');
    label.textContent = tile.label;
    button.append(icon, label);
    button.onclick = () => host.postMessage({ type: 'insert', key: tile.key, revision });
    results.lastElementChild!.append(button);
    count++;
  }
  if (previous && focusNext && document.activeElement === document.body) {
    results.querySelectorAll('button')[previous]?.focus();
  }
  more.disabled = false;
  more.hidden = count >= total;
  get('status').textContent = !total
    ? 'No shapes found'
    : count === total
      ? total === 1
        ? '1 shape'
        : `${total} shapes`
      : `${count} of ${total} shapes`;
}

get('open').onclick = () => host.postMessage({ type: 'open' });
query.oninput = () => {
  // Invalidate the previous result immediately so Enter can't add a stale match.
  pendingKey = undefined;
  request++;
  clearTimeout(timer);
  results.inert = true;
  more.disabled = true;
  timer = setTimeout(() => search(), 90);
};
library.onchange = () => {
  query.value = '';
  search();
};
more.onclick = () => search(true);
query.onkeydown = (e) => {
  if (e.key === 'Escape') {
    e.preventDefault();
    query.value = '';
    search();
  } else if (e.key === 'Enter' || e.key === 'ArrowDown') {
    e.preventDefault();
    if (results.inert) {
      search(false, e.key);
    } else {
      first(e.key);
    }
  }
};
/** Acts on the first shape: Enter adds it, the down arrow gives it the focus. */
function first(key: string) {
  const button = results.querySelector('button');
  if (key === 'Enter') {
    button?.click();
  } else {
    button?.focus();
  }
}

window.addEventListener('message', ({ data }) => {
  switch (data.type) {
    case 'focus':
      get<HTMLDetailsElement>('shapes').open = true;
      query.focus();
      query.select();
      host.postMessage({ type: 'focused' });
      break;
    case 'target':
      if (revision !== data.revision) {
        pendingKey = undefined;
      }
      revision = data.revision;
      get('views').replaceChildren(
        ...(data.views ?? []).map((view: string) => {
          const button = document.createElement('button');
          button.textContent = view;
          button.title = data.file;
          button.setAttribute('aria-current', String(view === data.view));
          button.onclick = () => host.postMessage({ type: 'switch', view, revision });
          return button;
        }),
      );
      get('empty').hidden = revision !== undefined || data.source;
      get('open').hidden = revision !== undefined || !data.source;
      for (const tile of results.querySelectorAll('button')) {
        tile.disabled = revision === undefined;
      }
      break;
    case 'libraries':
      library.replaceChildren(
        ...data.names.map((name: string) =>
          Object.assign(document.createElement('option'), { textContent: name, value: name }),
        ),
      );
      if (saved && data.names.includes(saved.library)) {
        library.value = saved.library;
      }
      if (saved && !query.value) {
        query.value = saved.query;
      }
      ready = true;
      search();
      break;
    case 'results':
      if (data.request === request) {
        results.inert = false;
        show(data);
        if (pendingKey) {
          first(pendingKey);
        }
        pendingKey = undefined;
      }
      break;
  }
});
host.postMessage({ type: 'ready' });
