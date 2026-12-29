// Generates assets/builtin/bpmn: BPMN 2.0's element and relationship kinds, their facts, and the
// parts their notation is drawn from (original artwork).
// node tools/gen/bpmn_library.mjs, then node tools/gen/builtin_libraries.mjs
//
// One kind per BPMN element (bpmn:usertask, bpmn:boundary, …). What BPMN draws as a marker is a
// fact of the kind (`trigger timer`, `interrupting false`, `loop parallel`, `compensation true`),
// and a kind's `drawing` composes its look from the parts below by those facts: an event's ring by
// its kind and `interrupting`, its marker by `trigger`, a task's icon by its kind, the markers
// along an activity's bottom by `loop` and `compensation`.
import { mkdirSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { formatCode } from '../lib/format.mjs';

const root = fileURLToPath(new URL('../../assets/builtin/bpmn/', import.meta.url));
for (const dir of ['shapes', 'parts']) {
  rmSync(join(root, dir), { recursive: true, force: true });
}
mkdirSync(join(root, 'parts'), { recursive: true });

const INK = '#1f2937';
const PAPER = '#ffffff';
const parts = {};
const svg = (w, h, body) =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${w} ${h}">${body}</svg>\n`;
/** A part of a kind's drawing, in the view box of the kinds that use it. */
const part = (id, w, h, body) => {
  writeFileSync(join(root, 'parts', `${id}.svg`), svg(w, h, body));
  parts[id] = { svg: `parts/${id}.svg` };
};

// ------------------------------------------------------------------ events (40 × 40)

/** Event markers centred on (20, 20); `f` (filled) for throwing events. */
const MARKERS = {
  message: (f) =>
    `<rect x="11.5" y="14" width="17" height="12" fill="${f ? INK : PAPER}" stroke="${INK}" stroke-width="1.3"/><path d="M11.5 14 L20 20.5 L28.5 14" fill="none" stroke="${f ? PAPER : INK}" stroke-width="1.3"/>`,
  timer: () =>
    `<circle cx="20" cy="20" r="9.5" fill="${PAPER}" stroke="${INK}" stroke-width="1.3"/>` +
    [0, 30, 60, 90, 120, 150, 180, 210, 240, 270, 300, 330]
      .map((a) => {
        const r = (a * Math.PI) / 180;
        const p = (d) =>
          `${(20 + Math.sin(r) * d).toFixed(2)} ${(20 - Math.cos(r) * d).toFixed(2)}`;
        return `<path d="M${p(7.5)} L${p(9.5)}" stroke="${INK}" stroke-width="1"/>`;
      })
      .join('') +
    `<path d="M20 20 L20 13.5 M20 20 L24.5 22" stroke="${INK}" stroke-width="1.3" fill="none"/>`,
  error: (f) =>
    `<path d="M12.5 28 L16.5 14.5 L22 22 L27.5 11.5 L24.5 26 L18.5 18.5 Z" fill="${f ? INK : PAPER}" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/>`,
  escalation: (f) =>
    `<path d="M20 11 L27 28 L20 21.5 L13 28 Z" fill="${f ? INK : PAPER}" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/>`,
  cancel: (f) =>
    `<path d="M13 15.5 L15.5 13 L20 17.5 L24.5 13 L27 15.5 L22.5 20 L27 24.5 L24.5 27 L20 22.5 L15.5 27 L13 24.5 L17.5 20 Z" fill="${f ? INK : PAPER}" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/>`,
  compensation: (f) =>
    `<path d="M11 20 L19.5 14.5 V25.5 Z M19.5 20 L28 14.5 V25.5 Z" fill="${f ? INK : PAPER}" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/>`,
  conditional: () =>
    `<rect x="13.5" y="12" width="13" height="16" fill="${PAPER}" stroke="${INK}" stroke-width="1.3"/><path d="M15.5 15.5 H24.5 M15.5 19 H24.5 M15.5 22.5 H24.5 M15.5 26 H24.5" stroke="${INK}" stroke-width="1"/>`,
  link: (f) =>
    `<path d="M11.5 17 H21 V13 L29 20 L21 27 V23 H11.5 Z" fill="${f ? INK : PAPER}" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/>`,
  signal: (f) =>
    `<path d="M20 11 L29 27 H11 Z" fill="${f ? INK : PAPER}" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/>`,
  terminate: (_f) => `<circle cx="20" cy="20" r="10" fill="${INK}"/>`,
  multiple: (f) =>
    `<path d="M20 11 L28.6 17.2 L25.3 27.3 H14.7 L11.4 17.2 Z" fill="${f ? INK : PAPER}" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/>`,
  parallelmultiple: () =>
    `<path d="M17.5 11 H22.5 V17.5 H29 V22.5 H22.5 V29 H17.5 V22.5 H11 V17.5 H17.5 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/>`,
};
for (const [m, draw] of Object.entries(MARKERS)) {
  part(`marker_${m}`, 40, 40, draw(false));
  if (draw.length) {
    part(`marker_${m}_filled`, 40, 40, draw(true));
  }
}

const DASH = ' stroke-dasharray="4.5 3"';
part(
  'ring_start',
  40,
  40,
  `<circle cx="20" cy="20" r="18.5" fill="${PAPER}" stroke="${INK}" stroke-width="1.5"/>`,
);
part(
  'ring_start_dashed',
  40,
  40,
  `<circle cx="20" cy="20" r="18.5" fill="${PAPER}" stroke="${INK}" stroke-width="1.5"${DASH}/>`,
);
const double = (dash) =>
  `<circle cx="20" cy="20" r="18.5" fill="${PAPER}" stroke="${INK}" stroke-width="1.3"${dash}/>` +
  `<circle cx="20" cy="20" r="15.5" fill="none" stroke="${INK}" stroke-width="1.3"${dash}/>`;
part('ring_double', 40, 40, double(''));
part('ring_double_dashed', 40, 40, double(DASH));
part(
  'ring_end',
  40,
  40,
  `<circle cx="20" cy="20" r="17.5" fill="${PAPER}" stroke="${INK}" stroke-width="3.5"/>`,
);

// ------------------------------------------------------------------ activities (100 × 80)

const box = (opts = {}) =>
  `<rect x="1" y="1" width="98" height="78" rx="10" fill="${PAPER}" stroke="${INK}" stroke-width="${opts.width ?? 1.5}"${opts.dash ? ' stroke-dasharray="3 3"' : ''}/>` +
  (opts.double
    ? `<rect x="4.5" y="4.5" width="91" height="71" rx="8" fill="none" stroke="${INK}" stroke-width="1.2"/>`
    : '');
part('activity', 100, 80, box());
part('activity_call', 100, 80, box({ width: 3.5 }));
part('activity_event', 100, 80, box({ dash: true }));
part('activity_transaction', 100, 80, box({ double: true }));

/** Task type icons, in the top left corner. */
const ICONS = {
  usertask:
    `<circle cx="13" cy="10.5" r="3.6" fill="${PAPER}" stroke="${INK}" stroke-width="1.1"/>` +
    `<path d="M6 21 V18.5 C6 15.5 8.5 14 11 14 H15 C17.5 14 20 15.5 20 18.5 V21 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1.1"/>`,
  servicetask:
    [0, 45, 90, 135]
      .map(
        (a) =>
          `<rect x="11.6" y="5.5" width="2.8" height="15" fill="${INK}" transform="rotate(${a} 13 13)"/>`,
      )
      .join('') +
    `<circle cx="13" cy="13" r="5.2" fill="${INK}"/><circle cx="13" cy="13" r="2.2" fill="${PAPER}"/>`,
  sendtask: `<rect x="6" y="8" width="15" height="10" fill="${INK}"/><path d="M6 8 L13.5 13.5 L21 8" fill="none" stroke="${PAPER}" stroke-width="1.1"/>`,
  receivetask: `<rect x="6" y="8" width="15" height="10" fill="${PAPER}" stroke="${INK}" stroke-width="1.1"/><path d="M6 8 L13.5 13.5 L21 8" fill="none" stroke="${INK}" stroke-width="1.1"/>`,
  manualtask: `<path d="M6 12.5 C6 10.5 8 9.5 9.5 9.5 H18.5 C19.6 9.5 19.6 11.2 18.5 11.2 H13.5 H20.5 C21.6 11.2 21.6 13 20.5 13 H14 H20 C21.1 13 21.1 14.8 20 14.8 H14 H19 C20 14.8 20 16.5 19 16.5 H9.5 C7.5 16.5 6 15 6 12.5 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1" stroke-linejoin="round"/>`,
  businessruletask: `<rect x="6" y="7" width="16" height="12" fill="${PAPER}" stroke="${INK}" stroke-width="1.1"/><rect x="6" y="7" width="16" height="3.2" fill="${INK}"/><path d="M6 14.5 H22 M10.5 10.2 V19" stroke="${INK}" stroke-width="1"/>`,
  scripttask: `<path d="M9 6.5 H19 C16.5 9 16.5 11.5 19 14 C21.5 16.5 21.5 18 19 20.5 H9 C11.5 18 11.5 16.5 9 14 C6.5 11.5 6.5 9 9 6.5 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1.1"/><path d="M10.2 10 H16.4 M11.4 13.3 H17.4 M11.4 16.6 H17.6" stroke="${INK}" stroke-width="1"/>`,
};
for (const [t, body] of Object.entries(ICONS)) {
  part(`icon_${t}`, 100, 80, body);
}
// A receive task that starts its process: its envelope in a start event's thin circle.
part(
  'icon_receivetask_instantiate',
  100,
  80,
  `<circle cx="13.5" cy="13" r="10" fill="${PAPER}" stroke="${INK}" stroke-width="1.1"/>` +
    `<rect x="8" y="9.5" width="11" height="7.2" fill="${PAPER}" stroke="${INK}" stroke-width="1"/>` +
    `<path d="M8 9.5 L13.5 13.5 L19 9.5" fill="none" stroke="${INK}" stroke-width="1"/>`,
);

// The markers along an activity's bottom, each centred on (0, 0): a drawing places them in a row
// (its `row`), so that any of them can be combined.
const ROW_Y = 68.5;
const centred = (body) => `<g transform="translate(0 ${-ROW_Y})">${body}</g>`;
const ROW = {
  loop_standard: `<path d="M-4.5 70.5 A5.5 5.5 0 1 1 2.5 72.2" fill="none" stroke="${INK}" stroke-width="1.3"/><path d="M-7.2 69.2 L-4.5 71.6 L-2.4 68.6" fill="none" stroke="${INK}" stroke-width="1.3"/>`,
  loop_parallel: `<path d="M-4.5 63 V74 M0 63 V74 M4.5 63 V74" stroke="${INK}" stroke-width="1.8"/>`,
  loop_sequential: `<path d="M-5.5 64 H5.5 M-5.5 68.5 H5.5 M-5.5 73 H5.5" stroke="${INK}" stroke-width="1.8"/>`,
  compensation: `<path d="M-7 68.5 L0 64 V73 Z M0 68.5 L7 64 V73 Z" fill="none" stroke="${INK}" stroke-width="1.2" stroke-linejoin="round"/>`,
  collapsed: `<rect x="-6" y="62.5" width="12" height="12" fill="none" stroke="${INK}" stroke-width="1.2"/><path d="M0 65 V72 M-3.5 68.5 H3.5" stroke="${INK}" stroke-width="1.3"/>`,
  adhoc: `<path d="M-6 69.5 C-4 66 -2 66 0 68.5 C2 71 4 71 6 67.5" fill="none" stroke="${INK}" stroke-width="1.4"/>`,
};
for (const [id, body] of Object.entries(ROW)) {
  part(id, 100, 80, centred(body));
}

// ------------------------------------------------------------------ gateways (50 × 50)

const thick = (d) => `<path d="${d}" fill="none" stroke="${INK}" stroke-width="3.5"/>`;
const pentagon = `<path d="M25 18.5 L31.2 23 L28.8 30.3 H21.2 L18.8 23 Z" fill="none" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/>`;
part(
  'diamond',
  50,
  50,
  `<path d="M25 1 L49 25 L25 49 L1 25 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1.5" stroke-linejoin="round"/>`,
);
part('gateway_exclusive', 50, 50, thick('M18 18 L32 32 M32 18 L18 32'));
part(
  'gateway_inclusive',
  50,
  50,
  `<circle cx="25" cy="25" r="10" fill="none" stroke="${INK}" stroke-width="3"/>`,
);
part('gateway_parallel', 50, 50, thick('M25 14 V36 M14 25 H36'));
part(
  'gateway_complex',
  50,
  50,
  thick('M25 14 V36 M14 25 H36 M17.2 17.2 L32.8 32.8 M32.8 17.2 L17.2 32.8'),
);
part(
  'gateway_eventbased',
  50,
  50,
  `<circle cx="25" cy="25" r="12" fill="none" stroke="${INK}" stroke-width="1.2"/><circle cx="25" cy="25" r="9.5" fill="none" stroke="${INK}" stroke-width="1.2"/>${pentagon}`,
);
part(
  'gateway_eventbased_start',
  50,
  50,
  `<circle cx="25" cy="25" r="12" fill="none" stroke="${INK}" stroke-width="1.2"/>${pentagon}`,
);
part(
  'gateway_eventbased_parallel',
  50,
  50,
  `<circle cx="25" cy="25" r="12" fill="none" stroke="${INK}" stroke-width="1.2"/><path d="M23.3 17 H26.7 V23.3 H33 V26.7 H26.7 V33 H23.3 V26.7 H17 V23.3 H23.3 Z" fill="none" stroke="${INK}" stroke-width="1.1"/>`,
);

// ------------------------------------------------------------------ data, artifacts, conversations

part(
  'page',
  36,
  50,
  `<path d="M1 1 H25 L35 11 V49 H1 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/><path d="M25 1 V11 H35" fill="none" stroke="${INK}" stroke-width="1.3"/>`,
);
part(
  'collection',
  36,
  50,
  `<path d="M13.5 38 V47 M18 38 V47 M22.5 38 V47" stroke="${INK}" stroke-width="1.6"/>`,
);
const arrow = (f) =>
  `<path d="M4 7.5 H10 V4.5 L15.5 9.5 L10 14.5 V11.5 H4 Z" fill="${f ? INK : PAPER}" stroke="${INK}" stroke-width="1.1" stroke-linejoin="round"/>`;
part('data_input', 36, 50, arrow(false));
part('data_output', 36, 50, arrow(true));
part(
  'datastore',
  50,
  50,
  `<path d="M1 8 V42 C1 46 12 49 25 49 C38 49 49 46 49 42 V8" fill="${PAPER}" stroke="${INK}" stroke-width="1.3"/><ellipse cx="25" cy="8" rx="24" ry="7" fill="${PAPER}" stroke="${INK}" stroke-width="1.3"/><path d="M1 12 C1 16 12 19 25 19 C38 19 49 16 49 12 M1 16 C1 20 12 23 25 23 C38 23 49 20 49 16" fill="none" stroke="${INK}" stroke-width="1.3"/>`,
);
part(
  'envelope',
  36,
  24,
  `<rect x="1" y="1" width="34" height="22" fill="${PAPER}" stroke="${INK}" stroke-width="1.3"/><path d="M1 1 L18 13 L35 1" fill="none" stroke="${INK}" stroke-width="1.3"/>`,
);
part(
  'annotation',
  100,
  30,
  `<rect x="0" y="0" width="100" height="30" fill="none"/><path d="M12 1 H1.5 V29 H12" fill="none" stroke="${INK}" stroke-width="1.3"/>`,
);
part(
  'group',
  200,
  120,
  `<rect x="1" y="1" width="198" height="118" rx="8" fill="none" stroke="${INK}" stroke-width="1.3" stroke-dasharray="8 3 2 3"/>`,
);
const hexagon = (w) =>
  `<path d="M10.5 1 H29.5 L39 18 L29.5 35 H10.5 L1 18 Z" fill="${PAPER}" stroke="${INK}" stroke-width="${w}" stroke-linejoin="round"/>`;
part('hexagon', 40, 36, hexagon(1.5));
part('hexagon_call', 40, 36, hexagon(3.5));
part(
  'hexagon_collapsed',
  40,
  36,
  `<rect x="15" y="22" width="10" height="10" fill="none" stroke="${INK}" stroke-width="1.1"/><path d="M20 24 V30 M17 27 H23" stroke="${INK}" stroke-width="1.1"/>`,
);
// A choreography activity: a rounded box with a band for each participant at the top and bottom.
// The renderer writes the participants' names in the bands and shades the one that does not
// initiate.
const choreography = (w) =>
  `<rect x="1" y="1" width="98" height="78" rx="10" fill="${PAPER}" stroke="${INK}" stroke-width="${w}"/>` +
  `<path d="M1 18 H99 M1 62 H99" stroke="${INK}" stroke-width="1.2"/>`;
part('choreography', 100, 80, choreography(1.5));
part('choreography_call', 100, 80, choreography(3.5));

// ------------------------------------------------------------------ kinds

const bool = (description, dflt = false) => ({ type: 'bool', default: dflt, description });
const LOOP = {
  values: ['none', 'standard', 'parallel', 'sequential'],
  default: 'none',
  description:
    'How it repeats: a standard loop, or many instances at once (parallel) or one after another (sequential)',
};
const ACTIVITY_FACTS = {
  loop: LOOP,
  compensation: bool('Whether it compensates (undoes) other work'),
};
// Along an activity's bottom, left to right: its loop, compensation, the collapsed sub-process's
// plus, an ad hoc sub-process's tilde.
const ACTIVITY_ROW = { x: 50, y: ROW_Y, step: 16 };
const loopLayers = [
  { part: 'loop_{loop}', row: true },
  { part: 'compensation', if: { compensation: 'true' }, row: true },
];
const activity = (body, extra = [], tail = []) => ({
  width: 100,
  height: 80,
  labelPosition: 'inside',
  row: ACTIVITY_ROW,
  layers: [{ part: body }, ...extra, ...loopLayers, ...tail],
});

const ring = (kind, interrupts) => [
  ...(interrupts
    ? [
        { part: kind, if: { interrupting: 'true' } },
        { part: `${kind}_dashed`, if: { interrupting: 'false' } },
      ]
    : [{ part: kind }]),
];
const event = (ringPart, interrupts, filled) => ({
  width: 40,
  height: 40,
  layers: [
    ...ring(ringPart, interrupts),
    { part: filled ? 'marker_{trigger}_filled' : 'marker_{trigger}' },
  ],
});
const trigger = (values, description) => ({ values, default: values[0], description });
const interrupting = bool('Whether it interrupts the activity or process it happens in', true);

const gateway = (layers) => ({ width: 50, height: 50, layers: [{ part: 'diamond' }, ...layers] });
const data = (layers = []) => ({ width: 36, height: 50, layers: [{ part: 'page' }, ...layers] });
const collection = { part: 'collection', if: { collection: 'true' } };
const COLLECTION = bool('Whether it is a collection of items');
const STATE = { type: 'text', description: 'The state it is in, drawn under its name: "approved"' };

const kinds = {
  // Abstract kinds: what the kinds below are built on, so that `style bpmn:event { … }` reaches
  // every event. No element is one of these.
  event: {
    abstract: true,
    label: 'Event',
    description: 'Something that happens: a start, catch, throw, boundary or end event.',
    category: 'Events',
    base: 'ellipse',
  },
  gateway: {
    abstract: true,
    label: 'Gateway',
    description:
      'Where flows split or merge: an exclusive, inclusive, parallel, complex or event-based gateway.',
    category: 'Gateways',
    base: 'rhombus',
  },
  data: {
    abstract: true,
    label: 'Data',
    description: 'Data a process uses: a data object, input, output or store.',
    category: 'Data',
    base: 'document',
  },

  // Activities.
  task: {
    label: 'Task',
    description: 'An activity that is not broken down further: a rounded box.',
    category: 'Activities',
    base: 'rounded',
    facts: ACTIVITY_FACTS,
    drawing: activity('activity'),
  },
};
const TASKS = {
  usertask: ['User task', 'A task a person does with the help of software', 'usertask'],
  servicetask: ['Service task', 'A task a service or application does', 'servicetask'],
  sendtask: ['Send task', 'A task that sends a message', 'sendtask'],
  receivetask: ['Receive task', 'A task that waits for a message', 'receivetask'],
  manualtask: ['Manual task', 'A task done without software', 'manualtask'],
  businessruletask: [
    'Business rule task',
    'A task that applies business rules',
    'businessruletask',
  ],
  scripttask: ['Script task', 'A task a process engine runs as a script', 'scripttask'],
};
for (const [id, [label, what, icon]] of Object.entries(TASKS)) {
  kinds[id] = {
    kind: 'task',
    label,
    description: `${what}: a rounded box with its icon.`,
    category: 'Activities',
    base: 'rounded',
    drawing: activity('activity', [{ part: `icon_${icon}` }]),
  };
}
// A receive task may start its process, as an event-based gateway may.
kinds.receivetask.facts = {
  instantiate: bool(
    'Whether the message it receives starts a new process instance: its envelope in a circle',
  ),
};
kinds.receivetask.drawing = activity('activity', [
  { part: 'icon_receivetask', if: { instantiate: 'false' } },
  { part: 'icon_receivetask_instantiate', if: { instantiate: 'true' } },
]);
const collapsed = { part: 'collapsed', row: true };
Object.assign(kinds, {
  subprocess: {
    label: 'Sub-process',
    description:
      'An activity made of other activities: its children inside it, or a rounded box with a plus when they are hidden.',
    category: 'Sub-processes',
    base: 'rounded',
    facts: ACTIVITY_FACTS,
    drawing: activity('activity', [], [collapsed]),
  },
  transaction: {
    kind: 'subprocess',
    label: 'Transaction',
    description: 'A sub-process whose work is done together or undone together: a double border.',
    category: 'Sub-processes',
    base: 'rounded',
    drawing: activity('activity_transaction', [], [collapsed]),
  },
  adhocsubprocess: {
    kind: 'subprocess',
    label: 'Ad hoc sub-process',
    description: 'A sub-process whose activities run in any order: a tilde at the bottom.',
    category: 'Sub-processes',
    base: 'rounded',
    drawing: activity('activity', [], [collapsed, { part: 'adhoc', row: true }]),
  },
  eventsubprocess: {
    kind: 'subprocess',
    label: 'Event sub-process',
    description: 'A sub-process its start event starts, inside another: a dotted border.',
    category: 'Sub-processes',
    base: 'rounded',
    // Dotted as the collapsed drawing's border is: what an imported expanded one (its own box,
    // its children inside) and the draw.io export draw with.
    style: { dashed: '1', dashPattern: '3 3' },
    drawing: activity('activity_event', [], [collapsed]),
  },
  callactivity: {
    label: 'Call activity',
    description: 'Calls a process or a global task defined elsewhere: a thick border.',
    category: 'Activities',
    base: 'rounded',
    facts: {
      ...ACTIVITY_FACTS,
      calls: {
        values: ['process', 'task', 'usertask', 'manualtask', 'scripttask', 'businessruletask'],
        default: 'process',
        description: 'What it calls: a process (drawn with a plus) or a global task of that type',
      },
    },
    drawing: activity(
      'activity_call',
      [{ part: 'icon_{calls}' }],
      [{ part: 'collapsed', if: { calls: 'process' }, row: true }],
    ),
  },

  // Events.
  start: {
    kind: 'event',
    label: 'Start event',
    description: 'Where a process starts: a thin circle with the marker of what starts it.',
    category: 'Events',
    base: 'ellipse',
    facts: {
      trigger: trigger(
        [
          'none',
          'message',
          'timer',
          'conditional',
          'signal',
          'multiple',
          'parallelmultiple',
          'error',
          'escalation',
          'compensation',
        ],
        'What starts it; error, escalation and compensation only in an event sub-process',
      ),
      interrupting,
    },
    drawing: event('ring_start', true, false),
  },
  catch: {
    kind: 'event',
    label: 'Intermediate catch event',
    description: 'Waits in the flow for something to happen: a double circle.',
    category: 'Events',
    base: 'ellipse',
    facts: {
      trigger: trigger(
        ['message', 'timer', 'conditional', 'link', 'signal', 'multiple', 'parallelmultiple'],
        'What it waits for',
      ),
    },
    drawing: event('ring_double', false, false),
  },
  throw: {
    kind: 'event',
    label: 'Intermediate throw event',
    description: 'Sends something on in the flow: a double circle with a filled marker.',
    category: 'Events',
    base: 'ellipse',
    facts: {
      trigger: trigger(
        ['none', 'message', 'escalation', 'compensation', 'link', 'signal', 'multiple'],
        'What it sends',
      ),
    },
    drawing: event('ring_double', false, true),
  },
  boundary: {
    kind: 'event',
    label: 'Boundary event',
    description:
      'Catches something while the activity it is on runs: a double circle on its edge, dashed when it does not interrupt.',
    category: 'Events',
    base: 'ellipse',
    on: true,
    facts: {
      trigger: trigger(
        [
          'message',
          'timer',
          'escalation',
          'error',
          'cancel',
          'compensation',
          'conditional',
          'signal',
          'multiple',
          'parallelmultiple',
        ],
        'What it catches',
      ),
      interrupting,
    },
    drawing: event('ring_double', true, false),
  },
  end: {
    kind: 'event',
    label: 'End event',
    description: 'Where a path of the process ends: a thick circle with a filled marker.',
    category: 'Events',
    base: 'ellipse',
    facts: {
      trigger: trigger(
        [
          'none',
          'message',
          'escalation',
          'error',
          'cancel',
          'compensation',
          'signal',
          'terminate',
          'multiple',
        ],
        'What it sends as it ends',
      ),
    },
    drawing: event('ring_end', false, true),
  },

  // Gateways.
  exclusive: {
    kind: 'gateway',
    label: 'Exclusive gateway',
    description:
      'Takes exactly one of its outgoing flows: a diamond with an X (unless its style says gatewayMarker false).',
    category: 'Gateways',
    base: 'rhombus',
    drawing: gateway([{ part: 'gateway_exclusive', unlessStyle: { gatewayMarker: '0' } }]),
  },
  inclusive: {
    kind: 'gateway',
    label: 'Inclusive gateway',
    description: 'Takes one or more of its outgoing flows: a diamond with a circle.',
    category: 'Gateways',
    base: 'rhombus',
    drawing: gateway([{ part: 'gateway_inclusive' }]),
  },
  parallel: {
    kind: 'gateway',
    label: 'Parallel gateway',
    description:
      'Takes all of its outgoing flows, or waits for all incoming ones: a diamond with a plus.',
    category: 'Gateways',
    base: 'rhombus',
    drawing: gateway([{ part: 'gateway_parallel' }]),
  },
  complex: {
    kind: 'gateway',
    label: 'Complex gateway',
    description: 'Splits or merges by a rule of its own: a diamond with an asterisk.',
    category: 'Gateways',
    base: 'rhombus',
    drawing: gateway([{ part: 'gateway_complex' }]),
  },
  eventbased: {
    kind: 'gateway',
    label: 'Event-based gateway',
    description:
      'Takes the flow whose event happens first: a diamond with a pentagon in a double circle.',
    category: 'Gateways',
    base: 'rhombus',
    facts: {
      instantiate: bool('Whether its first event starts a new process instance'),
      parallel: bool('Whether a starting gateway waits for all of its events, not the first'),
    },
    drawing: gateway([
      { part: 'gateway_eventbased', if: { instantiate: 'false' } },
      { part: 'gateway_eventbased_start', if: { instantiate: 'true', parallel: 'false' } },
      { part: 'gateway_eventbased_parallel', if: { instantiate: 'true', parallel: 'true' } },
    ]),
  },

  // Data.
  dataobject: {
    kind: 'data',
    label: 'Data object',
    description:
      'Information an activity reads or writes: a page, with three bars when it is a collection.',
    category: 'Data',
    base: 'document',
    facts: { collection: COLLECTION, state: STATE },
    drawing: data([collection]),
  },
  datainput: {
    kind: 'data',
    label: 'Data input',
    description: 'Information a process or activity needs: a page with a hollow arrow.',
    category: 'Data',
    base: 'document',
    facts: { collection: COLLECTION, state: STATE },
    drawing: data([{ part: 'data_input' }, collection]),
  },
  dataoutput: {
    kind: 'data',
    label: 'Data output',
    description: 'Information a process or activity produces: a page with a filled arrow.',
    category: 'Data',
    base: 'document',
    facts: { collection: COLLECTION, state: STATE },
    drawing: data([{ part: 'data_output' }, collection]),
  },
  datastore: {
    kind: 'data',
    label: 'Data store',
    description: 'Where information lasts beyond the process: a cylinder.',
    category: 'Data',
    base: 'cylinder',
    drawing: { width: 50, height: 50, layers: [{ part: 'datastore' }] },
  },
  message: {
    label: 'Message',
    description: 'What a message flow carries between participants: an envelope.',
    category: 'Data',
    base: 'rect',
    drawing: { width: 36, height: 24, layers: [{ part: 'envelope' }] },
  },

  // Artifacts.
  annotation: {
    label: 'Text annotation',
    description: 'A comment on the diagram: an open bracket with the text.',
    category: 'Artifacts',
    base: 'note',
    drawing: { width: 100, height: 30, labelPosition: 'inside', layers: [{ part: 'annotation' }] },
  },
  group: {
    label: 'Group',
    description: 'Gathers elements across lanes and pools without owning them: a dash-dotted box.',
    category: 'Artifacts',
    base: 'rounded',
    drawing: { width: 200, height: 120, labelPosition: 'inside', layers: [{ part: 'group' }] },
  },

  // Swimlanes.
  pool: {
    label: 'Pool',
    description: 'A participant: a swimlane holding its process, its name down the left side.',
    category: 'Swimlanes',
    base: 'swimlane',
    style: { horizontal: '0' },
    facts: {
      multiple: bool('Whether it stands for many participants of a kind: three bars at the bottom'),
    },
  },
  lane: {
    label: 'Lane',
    description:
      'A part of a pool, by role or department: a swimlane, its name down the left side. Its flow nodes stay in the pool and say `in` the lane; it owns only its child lanes.',
    category: 'Swimlanes',
    base: 'swimlane',
    owns: ['lane'],
    style: { horizontal: '0' },
  },
});

// Choreographies.
const CHOREOGRAPHY_FACTS = {
  party: { type: 'elements', description: 'The pools that take part, drawn in its bands' },
  initiator: {
    type: 'element',
    description: 'The party that starts it; the other bands are shaded',
  },
  loop: LOOP,
};
const CHOREOGRAPHY_ROW = { x: 50, y: 54, step: 16 };
const choreoLayers = (body, tail = []) => ({
  width: 100,
  height: 80,
  labelPosition: 'inside',
  row: CHOREOGRAPHY_ROW,
  layers: [{ part: body }, { part: 'loop_{loop}', row: true }, ...tail],
});
Object.assign(kinds, {
  choreographytask: {
    label: 'Choreography task',
    description:
      'A message exchange between participants: a rounded box with a band for each of them.',
    category: 'Choreographies',
    base: 'rounded',
    facts: CHOREOGRAPHY_FACTS,
    drawing: choreoLayers('choreography'),
  },
  subchoreography: {
    label: 'Sub-choreography',
    description: 'A choreography made of other choreography activities: a plus at the bottom.',
    category: 'Choreographies',
    base: 'rounded',
    facts: CHOREOGRAPHY_FACTS,
    drawing: choreoLayers('choreography', [collapsed]),
  },
  callchoreography: {
    label: 'Call choreography',
    description: 'Calls a choreography or a global choreography task: a thick border.',
    category: 'Choreographies',
    base: 'rounded',
    facts: {
      ...CHOREOGRAPHY_FACTS,
      calls: {
        values: ['choreography', 'choreographytask'],
        default: 'choreography',
        description:
          'What it calls: a choreography (drawn with a plus) or a global choreography task',
      },
    },
    drawing: choreoLayers('choreography_call', [
      { part: 'collapsed', if: { calls: 'choreography' }, row: true },
    ]),
  },

  // Conversations.
  conversation: {
    label: 'Conversation',
    description: 'Messages exchanged between participants about one thing: a hexagon.',
    category: 'Conversations',
    base: 'hexagon',
    drawing: { width: 40, height: 36, layers: [{ part: 'hexagon' }] },
  },
  subconversation: {
    kind: 'conversation',
    label: 'Sub-conversation',
    description: 'A conversation made of other conversations: a hexagon with a plus.',
    category: 'Conversations',
    base: 'hexagon',
    drawing: {
      width: 40,
      height: 36,
      layers: [{ part: 'hexagon' }, { part: 'hexagon_collapsed' }],
    },
  },
  callconversation: {
    kind: 'conversation',
    label: 'Call conversation',
    description: 'Calls a conversation or a collaboration defined elsewhere: a thick hexagon.',
    category: 'Conversations',
    base: 'hexagon',
    facts: {
      calls: {
        values: ['conversation', 'collaboration'],
        default: 'conversation',
        description: 'What it calls: a global conversation, or a collaboration (drawn with a plus)',
      },
    },
    drawing: {
      width: 40,
      height: 36,
      layers: [
        { part: 'hexagon_call' },
        { part: 'hexagon_collapsed', if: { calls: 'collaboration' } },
      ],
    },
  },
});

// ------------------------------------------------------------------ renamed

// The 145 shape-kinds of version 1.0.0 and their new spelling. A document that still writes one
// gets an error that shows what to write instead.
const renamed = {};
// `${alias}` stands for the alias the document uses the library under.
const say = (kind, facts = '') => `\${alias}:${kind}${facts ? ` ${facts}` : ''}`;
const FILLED_OLD = { parallel_multiple: 'parallelmultiple' };
// Each event position of 1.0.0, its new kind and facts, and the markers it had.
const TRIGGERS_OLD = {
  start_event: [
    'start',
    '',
    true,
    ['message', 'timer', 'conditional', 'signal', 'multiple', 'parallel_multiple'],
  ],
  start_non_interrupting_event: [
    'start',
    'interrupting false',
    false,
    ['message', 'timer', 'escalation', 'conditional', 'signal', 'multiple', 'parallel_multiple'],
  ],
  start_event_subprocess_event: ['start', '', false, ['error', 'escalation', 'compensation']],
  intermediate_catch_event: [
    'catch',
    '',
    true,
    [
      'message',
      'timer',
      'error',
      'escalation',
      'cancel',
      'compensation',
      'conditional',
      'link',
      'signal',
      'multiple',
      'parallel_multiple',
    ],
  ],
  intermediate_catch_non_interrupting_event: [
    'boundary',
    'interrupting false',
    false,
    ['message', 'timer', 'escalation', 'conditional', 'signal', 'multiple', 'parallel_multiple'],
  ],
  intermediate_throw_event: [
    'throw',
    '',
    true,
    ['message', 'escalation', 'compensation', 'link', 'signal', 'multiple'],
  ],
  end_event: [
    'end',
    '',
    true,
    ['message', 'error', 'escalation', 'cancel', 'compensation', 'signal', 'terminate', 'multiple'],
  ],
};
for (const [old, [kind, extra, plain, markers]] of Object.entries(TRIGGERS_OLD)) {
  // 1.0.0 drew an interrupting boundary event as an intermediate catch event on its activity.
  const also = (facts) =>
    kind === 'catch' ? `, or ${say('boundary', facts)} on the activity it is on` : '';
  if (plain) {
    renamed[old] = say(kind, extra) + also(extra);
  }
  for (const m of markers) {
    const facts = [`trigger ${FILLED_OLD[m] ?? m}`, extra].filter(Boolean).join(' ');
    // A boundary event cannot be a link.
    renamed[`${old}_${m}`] = say(kind, facts) + (m === 'link' ? '' : also(facts));
  }
}
const OLD_ACTIVITIES = {
  task: 'task',
  user_task: 'usertask',
  service_task: 'servicetask',
  send_task: 'sendtask',
  receive_task: 'receivetask',
  manual_task: 'manualtask',
  business_rule_task: 'businessruletask',
  script_task: 'scripttask',
  call_activity: 'callactivity calls task',
  call_subprocess: 'callactivity',
  subprocess: 'subprocess',
  event_subprocess: 'eventsubprocess',
  transaction: 'transaction',
  ad_hoc_subprocess: 'adhocsubprocess',
};
const OLD_ACTIVITY_MARKERS = {
  loop: 'loop standard',
  mi_parallel: 'loop parallel',
  mi_sequential: 'loop sequential',
  compensation: 'compensation true',
};
for (const [old, now] of Object.entries(OLD_ACTIVITIES)) {
  // `task` and `subprocess` keep their names.
  if (old !== now) {
    renamed[old] = say(now);
  }
  for (const [m, facts] of Object.entries(OLD_ACTIVITY_MARKERS)) {
    renamed[`${old}_${m}`] = say(now, facts);
  }
}
Object.assign(renamed, {
  // The composite of a task with a timer on its edge.
  task_with_timer: `${say('task')} with a ${say('boundary', 'trigger timer')} on it`,
  exclusive_gateway: say('exclusive'),
  exclusive_gateway_plain: `${say('exclusive')}, styled with gatewayMarker false`,
  inclusive_gateway: say('inclusive'),
  parallel_gateway: say('parallel'),
  complex_gateway: say('complex'),
  event_based_gateway: say('eventbased'),
  event_based_gateway_start: say('eventbased', 'instantiate true'),
  parallel_event_based_gateway: say('eventbased', 'instantiate true parallel true'),
  data_object: say('dataobject'),
  data_object_collection: say('dataobject', 'collection true'),
  data_input: say('datainput'),
  data_input_collection: say('datainput', 'collection true'),
  data_output: say('dataoutput'),
  data_output_collection: say('dataoutput', 'collection true'),
  data_store: say('datastore'),
  text_annotation: say('annotation'),
  call_conversation: say('callconversation'),
  sub_conversation: say('subconversation'),
  choreography_task: say('choreographytask'),
  sub_choreography: say('subchoreography'),
});
// What can't contain other elements (`canContain`), nor can a kind built on one of these.
for (const id of [
  'event',
  'gateway',
  'data',
  'task',
  'callactivity',
  'message',
  'annotation',
  'choreographytask',
  'callchoreography',
  'conversation',
]) {
  kinds[id].canContain = false;
}
// A sub-conversation is broken down into others.
kinds.subconversation.canContain = true;

const relationshipsRenamed = {
  message: say('messageflow'),
  data_association: say('dataassociation'),
};

// ------------------------------------------------------------------ fragments

mkdirSync(join(root, 'fragments'), { recursive: true });
writeFileSync(
  join(root, 'fragments', 'approval.draw'),
  `\${received} = \${alias}:start "Request received" trigger message
\${review} = \${alias}:usertask "Review request"
\${decide} = \${alias}:exclusive "Approved?"
\${notify} = \${alias}:sendtask "Notify requester"
\${done} = \${alias}:end "Done"
\${received} -> \${review}
\${review} -> \${decide}
\${decide} -> \${notify} "yes" condition "approved"
\${decide} -> \${review} "no" default true
\${notify} -> \${done}
`,
);
writeFileSync(
  join(root, 'fragments', 'timeout.draw'),
  `\${task} = \${alias}:usertask "\${task_name}"
\${timer} = \${alias}:boundary "\${timeout}" on \${task} trigger timer
\${escalate} = \${alias}:task "Escalate"
\${timer} -> \${escalate}
`,
);

// ------------------------------------------------------------------ manifest

const manifest = {
  name: 'bpmn',
  version: '1.1.0',
  description:
    "BPMN 2.0's element kinds (tasks, sub-processes, events, gateways, data, artifacts, pools and lanes, choreographies and conversations) and relationship kinds, with the facts each states (an event's trigger, an activity's loop) and the notation drawn from them.",
  license: 'MIT',
  author: 'DiaDraw',
  source: { kind: 'original' },
  kinds,
  parts,
  fragments: {
    approval: {
      label: 'Approval loop',
      category: 'Fragments',
      description: 'A message start, a review task and an exclusive gateway that loops back.',
      params: ['received', 'review', 'decide', 'notify', 'done'].map((name) => ({
        name,
        default: name,
      })),
      text: 'fragments/approval.draw',
    },
    timeout: {
      label: 'Task with a timeout',
      category: 'Fragments',
      description: 'A user task with a timer boundary event leading to an escalation task.',
      params: [
        { name: 'task', default: 'work' },
        { name: 'task_name', default: 'Do the work' },
        { name: 'timer', default: 'late' },
        { name: 'timeout', default: '2 days' },
        { name: 'escalate', default: 'escalate' },
      ],
      text: 'fragments/timeout.draw',
    },
  },
  // Relationship kinds (`-[bpmn:messageflow]->`). A plain `->` between flow nodes is a sequence
  // flow, whose facts are the library's `plainRelationship` ones.
  relationships: {
    messageflow: {
      label: 'Message flow',
      description:
        'A message between participants: dashed, from a hollow circle to a hollow arrowhead.',
      style: {
        dashed: '1',
        dashPattern: '6 3',
        startArrow: 'oval',
        startFill: '0',
        endArrow: 'block',
        endFill: '0',
      },
      facts: {
        message: { type: 'element', description: 'The message it carries (a bpmn:message)' },
      },
    },
    association: {
      label: 'Association',
      description:
        'Links an artifact, such as a text annotation, to another element: dotted, without arrowheads unless it has a direction.',
      style: { dashed: '1', dashPattern: '2 3', endArrow: 'none' },
      // Its direction is a fact, so `<-[bpmn:association]->` is not a second spelling of it.
      twoWay: 'towards both',
      facts: {
        towards: {
          values: ['none', 'target', 'both'],
          default: 'none',
          description: 'Which ends it points to: an open arrowhead at the target, or at both ends',
        },
      },
    },
    dataassociation: {
      label: 'Data association',
      description: 'Data an activity reads or writes: dotted, with an open arrowhead.',
      style: { dashed: '1', dashPattern: '2 3', endArrow: 'open' },
    },
    conversationlink: {
      label: 'Conversation link',
      description: 'Links a conversation to a participant: a double line.',
      style: { strokeWidth: '4', endArrow: 'none' },
    },
  },
  plainRelationship: {
    facts: {
      condition: { type: 'text', description: 'The condition under which the flow is taken' },
      default: bool('Whether it is the flow taken when no other condition holds'),
    },
  },
  renamed: { kinds: renamed, relationships: relationshipsRenamed },
  // BPMN's element types and the kinds that say them, for the BPMN importer.
  mappings: {
    bpmn: {
      startEvent: 'start',
      endEvent: 'end',
      intermediateCatchEvent: 'catch',
      intermediateThrowEvent: 'throw',
      boundaryEvent: 'boundary',
      task: 'task',
      userTask: 'usertask',
      serviceTask: 'servicetask',
      sendTask: 'sendtask',
      receiveTask: 'receivetask',
      manualTask: 'manualtask',
      businessRuleTask: 'businessruletask',
      scriptTask: 'scripttask',
      callActivity: 'callactivity',
      subProcess: 'subprocess',
      transaction: 'transaction',
      adHocSubProcess: 'adhocsubprocess',
      exclusiveGateway: 'exclusive',
      inclusiveGateway: 'inclusive',
      parallelGateway: 'parallel',
      complexGateway: 'complex',
      eventBasedGateway: 'eventbased',
      dataObject: 'dataobject',
      dataObjectReference: 'dataobject',
      dataInput: 'datainput',
      dataOutput: 'dataoutput',
      dataStoreReference: 'datastore',
      dataStore: 'datastore',
      message: 'message',
      textAnnotation: 'annotation',
      group: 'group',
      participant: 'pool',
      lane: 'lane',
      conversation: 'conversation',
      callConversation: 'callconversation',
      subConversation: 'subconversation',
      choreographyTask: 'choreographytask',
      subChoreography: 'subchoreography',
      callChoreography: 'callchoreography',
    },
  },
};
// Written as Biome formats it, so `npm run check` passes on a freshly generated manifest.
const manifestPath = join(root, 'diadraw-library.json');
writeFileSync(manifestPath, formatCode(manifestPath, JSON.stringify(manifest)));
const concrete = Object.values(kinds).filter((k) => !k.abstract).length;
console.log(
  `${concrete} kinds (+${Object.keys(kinds).length - concrete} abstract), ${Object.keys(parts).length} parts, ${Object.keys(renamed).length} renamed`,
);
