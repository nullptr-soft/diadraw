import type { Selection } from '@diadraw/wasm';
import type { DiagramCanvas } from '@diadraw/web/canvas';
import { connectionCommands } from './connections';

export const menuCommands = [
  'revealInSource',
  'renameElement',
  'connectShapes',
  'editLabel',
  'sizeToFit',
  'reverseConnection',
  'deleteSelection',
  'removeFromView',
  'selectAll',
  'fitView',
  ...connectionCommands,
] as const;

export type MenuCommand = (typeof menuCommands)[number];

function selectionKind({ elements, relationships, groups, decorations }: Selection) {
  if (groups?.length || decorations?.length || (elements.length && relationships.length)) {
    return 'mixed';
  }
  if (elements.length) {
    return elements.length === 1 ? 'element' : 'elements';
  }
  return relationships.length === 1 ? 'relationship' : relationships.length ? 'mixed' : 'blank';
}

/** Whether a selection holds something a view can leave out: shapes, or groups of them. */
const holdsShapes = ({ elements, groups }: Selection) =>
  elements.length > 0 || (groups?.length ?? 0) > 0;

/** VS Code reads data-vscode-context when the native context menu opens. */
export function mountCanvasMenu(
  canvas: DiagramCanvas,
  send: (type: string, data?: object) => void,
) {
  let interfaces: readonly string[] = [];
  function refresh() {
    const line = canvas.selection.relationships[0];
    canvas.dataset.vscodeContext = JSON.stringify({
      webviewSection: 'diadrawCanvas',
      preventDefaultContextMenuItems: true,
      diadrawInterfaceLine: !!line && interfaces.includes(line),
      diadrawConnectors: !!line && !!canvas.view?.edges[`connector:source:${line}`],
      diadrawSelection: selectionKind(canvas.selection),
      diadrawShapes: holdsShapes(canvas.selection),
    });
  }
  // Leave the native editing menu in the inline label field.
  canvas.shadowRoot!.addEventListener('focusin', () => {
    delete canvas.dataset.vscodeContext;
  });
  canvas.shadowRoot!.addEventListener('focusout', refresh);
  canvas.addEventListener('dd-select', refresh);
  // A secondary click should never start a drag or narrow an existing selection.
  canvas.addEventListener(
    'pointerdown',
    (event) => {
      if (
        event.button !== 2 &&
        !(event.button === 0 && event.ctrlKey && /Mac/.test(navigator.platform))
      ) {
        return;
      }
      const hit = event.composedPath()[0];
      if (!(hit instanceof Element) || hit.matches('input,textarea')) {
        return;
      }
      event.stopPropagation();
      canvas.focus();
      const item = hit.closest('.dd-node[data-id], .dd-edge[data-id]');
      const id = item?.getAttribute('data-id');
      const line = item?.classList.contains('dd-edge');
      const selected = canvas.selection;
      if (id && (line ? selected.relationships : selected.elements).includes(id)) {
        return;
      }
      canvas.selectedStep = undefined;
      canvas.selection = {
        elements: id && !line ? [id] : [],
        relationships: id && line ? [id] : [],
      };
      canvas.dispatchEvent(
        new CustomEvent('dd-select', { detail: { selection: canvas.selection } }),
      );
    },
    true,
  );
  function run(action: MenuCommand) {
    const selection = canvas.selection;
    const kind = selectionKind(selection);
    const id = selection.elements[0];
    switch (action) {
      case 'revealInSource':
        send('source', { selection });
        break;
      case 'addPort':
      case 'addProvidedInterface':
      case 'addRequiredInterface':
      case 'switchInterface':
      case 'drawAsConnectors':
      case 'drawAsLine':
        send('connection', {
          action,
          kind,
          id: kind === 'element' ? id : selection.relationships[0],
        });
        break;
      case 'renameElement':
        if (kind === 'element') {
          send('identifier', { id });
        }
        break;
      case 'connectShapes':
        if (kind === 'element') {
          send('connectTo', { id });
        }
        break;
      case 'editLabel':
        if (kind === 'element' || kind === 'relationship') {
          canvas.editLabel();
        }
        break;
      case 'sizeToFit':
        if (kind === 'element' || kind === 'elements') {
          send('edit', { action: 'fit', detail: { ids: selection.elements } });
        }
        break;
      case 'deleteSelection':
        if (kind !== 'blank') {
          send('edit', { action: 'delete', detail: { selection } });
        }
        break;
      case 'removeFromView':
        if (holdsShapes(selection)) {
          send('edit', { action: 'remove-from-view', detail: { selection } });
        }
        break;
      case 'reverseConnection':
        if (kind === 'relationship') {
          send('reverse', { id: selection.relationships[0] });
        }
        break;
      case 'selectAll':
        canvas.selectAll();
        break;
      case 'fitView':
        document.getElementById('fit')!.click();
        break;
    }
  }
  return {
    draw(lines: readonly string[] = []) {
      interfaces = lines;
      refresh();
    },
    run,
  };
}
