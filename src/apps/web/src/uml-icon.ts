import { html, svg } from 'lit';

// Compact UML symbols for the gallery. At this size the full classifier names
// and stereotypes in the canvas drawings are too small to read.
const paths: Record<string, string> = {
  class: 'M5 3h26v22H5zM5 10h26M5 18h26M14 6.5h8',
  object: 'M4 5h28v18H4zM4 13h28M11 9h14M11 11h14',
  interface: 'M3 14h12M31 14a8 8 0 1 1-16 0 8 8 0 1 1 16 0',
  datatype: 'M5 3h26v22H5zM5 13h26M12 6l-2 2 2 2m12-4 2 2-2 2M15 8h6M10 17h15M10 21h11',
  enumeration: 'M6 3h24v22H6zM6 10h24M14 6h8M11 14h2m3 0h8M11 18h2m3 0h8M11 22h2m3 0h8',
  signal: 'M3 5h21l9 9-9 9H3zM8 14h13',
  component: 'M8 3h23v22H8v-5m0-4v-4m0-4V3M4 8h9v4H4zM4 16h9v4H4z',
  part: 'M4 4h28v20H4zM10 10h16v8H10z',
  association: 'M18 2l13 12-13 12L5 14z',
  actor: 'M22 6a4 4 0 1 1-8 0 4 4 0 1 1 8 0M18 10v8l-7 8M18 18l7 8M9 13h18',
  terminate: 'M9 5l18 18M9 23 27 5',
  fork: 'M3 14h30M3 16h30',
  package: 'M3 9h30v15H3zM3 9V4h12v5',
  comment: 'M6 3h17l7 7v15H6zM23 3v7h7',
  artifact: 'M7 3h15l7 7v15H7zM22 3v7h7',
  node: 'M4 8h22v17H4zM4 8l6-5h22v17l-6 5M26 8l6-5',
  action: 'M10 5h16q6 0 6 6v6q0 6-6 6H10q-6 0-6-6v-6q0-6 6-6Z',
};

const aliases: Record<string, string> = {
  join: 'fork',
  decision: 'association',
  merge: 'association',
  profile: 'package',
  model: 'package',
  stereotype: 'class',
  device: 'node',
  executionenvironment: 'node',
  deploymentspec: 'artifact',
  inputpin: 'part',
  outputpin: 'part',
  objectnode: 'object',
  sendsignal: 'signal',
  state: 'action',
  region: 'action',
  constraint: 'action',
  generalizationset: 'action',
  activity: 'action',
  callbehavior: 'action',
  acceptevent: 'action',
  accepttime: 'action',
  parameternode: 'action',
  partition: 'action',
  interruptible: 'action',
  structured: 'action',
  expansionregion: 'action',
  expansionnode: 'action',
};

/** The drawing of a UML kind; undefined for one without a symbol. */
function symbol(id: string) {
  switch (id) {
    case 'collaboration':
    case 'collaborationuse':
    case 'usecase':
      return svg`<ellipse cx="18" cy="14" rx="15" ry="9" stroke-dasharray=${id === 'usecase' ? 'none' : '3 2'} />`;
    case 'initial':
    case 'junction':
      return svg`<circle cx="18" cy="14" r="10" fill="currentColor" />`;
    case 'final':
      return svg`<circle cx="18" cy="14" r="10" /><circle cx="18" cy="14" r="6" fill="currentColor" />`;
    case 'entrypoint':
      return svg`<circle cx="18" cy="14" r="10" />`;
    case 'exitpoint':
    case 'flowfinal':
      return svg`<circle cx="18" cy="14" r="10" /><path d="M11 7l14 14m0-14L11 21" />`;
    case 'deephistory':
    case 'shallowhistory':
      return svg`<circle cx="18" cy="14" r="10" /><path d="M14 9v10m8-10v10M14 14h8" />${id === 'deephistory' ? svg`<path d="M24 3v6M21 6h6" />` : null}`;
    default:
      return paths[id] ? svg`<path d=${paths[id]} />` : undefined;
  }
}

/** Fall back to the library picture for kinds without a compact symbol. */
export function umlIcon(id: string) {
  const shape = symbol(aliases[id] ?? id);
  return (
    shape &&
    html`<svg
      class="palette-icon"
      viewBox="0 0 36 28"
      aria-hidden="true"
      fill="none"
      stroke="currentColor"
      stroke-width="1.55"
      stroke-linejoin="round"
      stroke-linecap="round"
    >
      ${shape}
    </svg>`
  );
}
