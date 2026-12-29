// Generates assets/builtin/cmmn: CMMN 1.1's element and relationship kinds, their facts, and the
// parts their notation is drawn from (original artwork).
// node tools/gen/cmmn_library.mjs, then node tools/gen/builtin_libraries.mjs
//
// One kind per CMMN element (cmmn:humantask, cmmn:stage, cmmn:milestone, …), as the bpmn library
// has one per BPMN element. What CMMN draws as a decorator is a fact the plan item states
// (`required true`, `repetition true`, `manual true`, `autocomplete true`), and so is being
// discretionary (`discretionary true`, a dashed outline) and a human task's `blocking`. A sentry's
// entry and exit criteria are kinds that sit `on` the plan item they guard, and the plan items
// and case file items that trigger them are lines to them (`-[cmmn:onpart]->`, with the
// standard `event`).
import { mkdirSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { formatCode } from '../lib/format.mjs';

const root = fileURLToPath(new URL('../../assets/builtin/cmmn/', import.meta.url));
for (const dir of ['parts', 'fragments']) {
  rmSync(join(root, dir), { recursive: true, force: true });
}
mkdirSync(join(root, 'parts'), { recursive: true });
mkdirSync(join(root, 'fragments'), { recursive: true });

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
const DASH = ' stroke-dasharray="6 4"';

// ------------------------------------------------------------------ tasks (100 × 80)

const task = (dash) =>
  `<rect x="1" y="1" width="98" height="78" rx="10" fill="${PAPER}" stroke="${INK}" stroke-width="1.5"${dash ? DASH : ''}/>`;
part('task', 100, 80, task(false));
part('task_dashed', 100, 80, task(true));

/** Task type icons, in the top left corner. */
const ICONS = {
  // A blocking human task: a person, as BPMN's user task.
  user:
    `<circle cx="13" cy="10.5" r="3.6" fill="${PAPER}" stroke="${INK}" stroke-width="1.1"/>` +
    `<path d="M6 21 V18.5 C6 15.5 8.5 14 11 14 H15 C17.5 14 20 15.5 20 18.5 V21 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1.1"/>`,
  // A non-blocking human task: a hand, as BPMN's manual task.
  manual: `<path d="M6 12.5 C6 10.5 8 9.5 9.5 9.5 H18.5 C19.6 9.5 19.6 11.2 18.5 11.2 H13.5 H20.5 C21.6 11.2 21.6 13 20.5 13 H14 H20 C21.1 13 21.1 14.8 20 14.8 H14 H19 C20 14.8 20 16.5 19 16.5 H9.5 C7.5 16.5 6 15 6 12.5 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1" stroke-linejoin="round"/>`,
  // A process task: a chevron.
  process: `<path d="M6 7 H17 L21.5 12.5 L17 18 H6 L10.5 12.5 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1.1" stroke-linejoin="round"/>`,
  // A case task: a folder.
  case: `<path d="M6 9 H11 L12.5 11 H21 V19 H6 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1.1" stroke-linejoin="round"/><path d="M6 12.5 H21" stroke="${INK}" stroke-width="1"/>`,
  // A decision task: a table with a header row, as BPMN's business rule task.
  decision: `<rect x="6" y="7" width="16" height="12" fill="${PAPER}" stroke="${INK}" stroke-width="1.1"/><rect x="6" y="7" width="16" height="3.2" fill="${INK}"/><path d="M6 14.5 H22 M10.5 10.2 V19" stroke="${INK}" stroke-width="1"/>`,
};
for (const [id, body] of Object.entries(ICONS)) {
  part(`icon_${id}`, 100, 80, body);
}

// Decorators along the bottom edge, centred on the origin and placed by the drawing's row.
const decorator = (id, w, h, body) => part(id, w, h, body);
const DECORATORS = {
  // A required item: an exclamation mark.
  required: `<path d="M0 -5.5 V1.5" stroke="${INK}" stroke-width="2" stroke-linecap="round"/><circle cx="0" cy="5" r="1.2" fill="${INK}"/>`,
  // Activated by hand: a play triangle.
  manual: `<path d="M-3.5 -5 L4.5 0 L-3.5 5 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1.2" stroke-linejoin="round"/>`,
  // Repeats: a hash.
  repetition: `<path d="M-2 -5.5 L-3 5.5 M2.5 -5.5 L1.5 5.5 M-5 -2 H5 M-5.5 2 H4.5" stroke="${INK}" stroke-width="1.2" stroke-linecap="round"/>`,
};
for (const [id, body] of Object.entries(DECORATORS)) {
  decorator(id, 100, 80, body);
}
// A milestone is never started by hand, so it has no manual decorator.
for (const id of ['required', 'repetition']) {
  decorator(`${id}_milestone`, 100, 40, DECORATORS[id]);
}

// ------------------------------------------------------------------ other plan items

part(
  'milestone',
  100,
  40,
  `<rect x="1" y="1" width="98" height="38" rx="19" fill="${PAPER}" stroke="${INK}" stroke-width="1.5"/>`,
);
part(
  'listener',
  36,
  36,
  `<circle cx="18" cy="18" r="16.5" fill="${PAPER}" stroke="${INK}" stroke-width="1.3"/><circle cx="18" cy="18" r="13.5" fill="none" stroke="${INK}" stroke-width="1.3"/>`,
);
part(
  'listener_timer',
  36,
  36,
  `<circle cx="18" cy="18" r="9" fill="${PAPER}" stroke="${INK}" stroke-width="1.3"/>` +
    [0, 30, 60, 90, 120, 150, 180, 210, 240, 270, 300, 330]
      .map((a) => {
        const r = (a * Math.PI) / 180;
        const p = (d) =>
          `${(18 + Math.sin(r) * d).toFixed(2)} ${(18 - Math.cos(r) * d).toFixed(2)}`;
        return `<path d="M${p(7)} L${p(9)}" stroke="${INK}" stroke-width="1"/>`;
      })
      .join('') +
    `<path d="M18 18 L18 12 M18 18 L22 20" stroke="${INK}" stroke-width="1.3" fill="none"/>`,
);
part(
  'listener_user',
  36,
  36,
  `<circle cx="18" cy="13.5" r="3.6" fill="${PAPER}" stroke="${INK}" stroke-width="1.1"/>` +
    `<path d="M11 24 V21.5 C11 18.5 13.5 17 16 17 H20 C22.5 17 25 18.5 25 21.5 V24 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1.1"/>`,
);
// A case file item: a page with its top right corner folded.
part(
  'casefileitem',
  36,
  50,
  `<path d="M1 1 H25 L35 11 V49 H1 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/><path d="M25 1 V11 H35" fill="none" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/>`,
);
// Criteria: a diamond on the edge of the plan item they guard, hollow to enter and filled to exit.
part(
  'entry',
  20,
  28,
  `<path d="M10 1 L19 14 L10 27 L1 14 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/>`,
);
part(
  'exit',
  20,
  28,
  `<path d="M10 1 L19 14 L10 27 L1 14 Z" fill="${INK}" stroke="${INK}" stroke-width="1.3" stroke-linejoin="round"/>`,
);
part(
  'annotation',
  100,
  30,
  `<rect x="0" y="0" width="100" height="30" fill="none"/><path d="M12 1 H1.5 V29 H12" fill="none" stroke="${INK}" stroke-width="1.3"/>`,
);

// ------------------------------------------------------------------ facts

const bool = (description, value = false) => ({ type: 'bool', default: value, description });
const REQUIRED = bool('Whether it must be done before its stage or case can complete: a "!"');
const REPETITION = bool('Whether it can happen again once it is done: a "#"');
const MANUAL = bool('Whether someone must start it once it is enabled: a play triangle');
const DISCRETIONARY = bool(
  'Whether it is planned by a case worker at run time rather than always part of the plan: a dashed outline',
);
// A stage and the case plan are drawn as containers, which do not draw these marks yet: their
// facts say so rather than promise a mark.
const AUTOCOMPLETE = bool(
  'Whether it completes by itself once its required items are done (CMMN draws a small filled square, not drawn yet)',
);
const onStage = (fact) => ({
  ...fact,
  description: fact.description.replace(/: (.*)$/, ' (CMMN draws $1, not drawn on a stage yet)'),
});
const CONDITION = {
  type: 'text',
  description: "The sentry's condition (its if part), which must also hold",
};

const ROW = { x: 50, y: 68.5, step: 16 };
const MILESTONE_ROW = { x: 50, y: 31, step: 16 };
const marks = (suffix, names) =>
  names.map((name) => ({ part: `${name}${suffix}`, if: { [name]: 'true' }, row: true }));
const taskDrawing = (icons = []) => ({
  width: 100,
  height: 80,
  labelPosition: 'inside',
  row: ROW,
  layers: [
    { part: 'task', if: { discretionary: 'false' } },
    { part: 'task_dashed', if: { discretionary: 'true' } },
    ...icons,
    ...marks('', ['required', 'manual', 'repetition']),
  ],
});

const kinds = {
  caseplan: {
    label: 'Case plan model',
    description:
      'The outermost stage of a case, holding everything in its plan: a box with its name on a tab above it.',
    category: 'Stages',
    keywords: ['case', 'case plan model'],
    base: 'folder',
    width: 640,
    height: 400,
    fill: PAPER,
    stroke: INK,
    fontColor: INK,
    style: { tabPosition: 'left', tabWidth: '160', tabHeight: '26' },
    facts: { autocomplete: AUTOCOMPLETE },
  },
  stage: {
    label: 'Stage',
    description:
      'A part of the case plan holding its own plan items, which it can repeat: a box with its corners cut off.',
    category: 'Stages',
    base: 'octagon',
    width: 360,
    height: 240,
    fill: PAPER,
    stroke: INK,
    fontColor: INK,
    style: { size: '12' },
    facts: {
      discretionary: DISCRETIONARY,
      required: onStage(REQUIRED),
      repetition: onStage(REPETITION),
      manual: onStage(MANUAL),
      autocomplete: AUTOCOMPLETE,
    },
    factStyles: { discretionary: { dashed: '1' } },
  },
  planfragment: {
    label: 'Plan fragment',
    description:
      'A set of plan items and sentries that is planned as one, only ever discretionary: a dashed rounded box.',
    category: 'Stages',
    keywords: ['plan fragment'],
    base: 'rounded',
    width: 320,
    height: 200,
    fill: PAPER,
    stroke: INK,
    fontColor: INK,
    style: { dashed: '1' },
  },
  task: {
    label: 'Task',
    description: 'A unit of work: a rounded box.',
    category: 'Tasks',
    base: 'rounded',
    facts: {
      discretionary: DISCRETIONARY,
      required: REQUIRED,
      repetition: REPETITION,
      manual: MANUAL,
    },
    drawing: taskDrawing(),
  },
  humantask: {
    kind: 'task',
    label: 'Human task',
    description:
      'A task a person does: a rounded box with a person while the case waits for it (blocking), or a hand when it does not.',
    category: 'Tasks',
    keywords: ['human task', 'user'],
    base: 'rounded',
    facts: {
      blocking: bool(
        'Whether the case waits until the person has done it: a person, else a hand',
        true,
      ),
    },
    drawing: taskDrawing([
      { part: 'icon_user', if: { blocking: 'true' } },
      { part: 'icon_manual', if: { blocking: 'false' } },
    ]),
  },
  processtask: {
    kind: 'task',
    label: 'Process task',
    description:
      'A task that starts a business process (often BPMN): a rounded box with a chevron.',
    category: 'Tasks',
    keywords: ['process task', 'bpmn'],
    base: 'rounded',
    drawing: taskDrawing([{ part: 'icon_process' }]),
  },
  casetask: {
    kind: 'task',
    label: 'Case task',
    description: 'A task that starts another case: a rounded box with a folder.',
    category: 'Tasks',
    keywords: ['case task'],
    base: 'rounded',
    drawing: taskDrawing([{ part: 'icon_case' }]),
  },
  decisiontask: {
    kind: 'task',
    label: 'Decision task',
    description: 'A task that evaluates a decision (often DMN): a rounded box with a table.',
    category: 'Tasks',
    keywords: ['decision task', 'dmn'],
    base: 'rounded',
    drawing: taskDrawing([{ part: 'icon_decision' }]),
  },
  milestone: {
    label: 'Milestone',
    description:
      'An achievable target of the case, reached when its entry criteria hold: a box with round ends.',
    category: 'Milestones and events',
    base: 'stadium',
    facts: { required: REQUIRED, repetition: REPETITION },
    drawing: {
      width: 100,
      height: 40,
      labelPosition: 'inside',
      row: MILESTONE_ROW,
      layers: [{ part: 'milestone' }, ...marks('_milestone', ['required', 'repetition'])],
    },
  },
  eventlistener: {
    label: 'Event listener',
    description: 'Something that can happen while the case runs: a double circle.',
    category: 'Milestones and events',
    keywords: ['event listener', 'event'],
    base: 'circle',
    drawing: { width: 36, height: 36, layers: [{ part: 'listener' }] },
  },
  timereventlistener: {
    kind: 'eventlistener',
    label: 'Timer event listener',
    description: 'A point or span of time passing: a double circle with a clock.',
    category: 'Milestones and events',
    keywords: ['timer'],
    base: 'circle',
    drawing: { width: 36, height: 36, layers: [{ part: 'listener' }, { part: 'listener_timer' }] },
  },
  usereventlistener: {
    kind: 'eventlistener',
    label: 'User event listener',
    description:
      'Something a person does, such as pressing a button: a double circle with a person.',
    category: 'Milestones and events',
    keywords: ['user event'],
    base: 'circle',
    drawing: { width: 36, height: 36, layers: [{ part: 'listener' }, { part: 'listener_user' }] },
  },
  casefileitem: {
    label: 'Case file item',
    description: 'Information the case works on: a page with a folded corner.',
    category: 'Case file',
    keywords: ['case file item', 'document'],
    base: 'document',
    drawing: { width: 36, height: 50, layers: [{ part: 'casefileitem' }] },
  },
  entrycriterion: {
    label: 'Entry criterion',
    description:
      'Starts the plan item it is on, or reaches it, when the lines to it fire and its condition holds: a hollow diamond on the edge.',
    category: 'Criteria',
    keywords: ['entry criterion', 'sentry'],
    base: 'rhombus',
    hideName: true,
    on: true,
    facts: { condition: CONDITION },
    drawing: { width: 20, height: 28, layers: [{ part: 'entry' }] },
  },
  exitcriterion: {
    label: 'Exit criterion',
    description:
      'Ends the plan item it is on when the lines to it fire and its condition holds: a filled diamond on the edge.',
    category: 'Criteria',
    keywords: ['exit criterion', 'sentry'],
    base: 'rhombus',
    hideName: true,
    on: true,
    facts: { condition: CONDITION },
    drawing: { width: 20, height: 28, layers: [{ part: 'exit' }] },
  },
  annotation: {
    label: 'Text annotation',
    description: 'A comment on the diagram: an open bracket with the text.',
    category: 'Artifacts',
    base: 'note',
    drawing: { width: 100, height: 30, labelPosition: 'inside', layers: [{ part: 'annotation' }] },
  },
};

// CMMN's standard events: the transitions of plan items' and case file items' lifecycles that
// an on part listens for, lowercased as the library's words are.
const EVENTS = [
  'complete',
  'create',
  'disable',
  'enable',
  'exit',
  'fault',
  'manualstart',
  'occur',
  'parentresume',
  'parentsuspend',
  'reactivate',
  'reenable',
  'resume',
  'start',
  'suspend',
  'terminate',
  'close',
  'addchild',
  'addreference',
  'removechild',
  'removereference',
  'replace',
  'update',
];

// ------------------------------------------------------------------ fragments

writeFileSync(
  join(root, 'fragments', 'sentry.draw'),
  `\${first} = \${alias}:humantask "\${first_name}"
\${second} = \${alias}:humantask "\${second_name}"
\${after} = \${alias}:entrycriterion on \${second}
\${first} -[\${alias}:onpart]-> \${after} event complete
`,
);

// ------------------------------------------------------------------ manifest

// What can't contain other elements (`canContain`), nor can a kind built on one of these.
for (const id of [
  'task',
  'milestone',
  'eventlistener',
  'entrycriterion',
  'exitcriterion',
  'annotation',
]) {
  kinds[id].canContain = false;
}

const manifest = {
  name: 'cmmn',
  version: '1.0.0',
  description:
    "CMMN 1.1's case plan models: stages, tasks, milestones, event listeners and case file items with their decorators, the entry and exit criteria of sentries, and the on parts that trigger them.",
  license: 'MIT',
  author: 'DiaDraw',
  source: { kind: 'original' },
  kinds,
  parts,
  fragments: {
    sentry: {
      label: 'Task started by another',
      category: 'Fragments',
      description:
        'Two human tasks, the second with an entry criterion that the first one completing triggers.',
      params: [
        { name: 'first', default: 'review' },
        { name: 'first_name', default: 'Review claim' },
        { name: 'second', default: 'pay' },
        { name: 'second_name', default: 'Pay claim' },
        { name: 'after', default: 'reviewed' },
      ],
      text: 'fragments/sentry.draw',
    },
  },
  relationships: {
    onpart: {
      label: 'On part',
      description:
        'A plan item or case file item whose event triggers a criterion: a dash-dotted line from the item to the criterion.',
      style: { dashed: '1', dashPattern: '10 5 2 5', endArrow: 'none' },
      facts: {
        event: {
          values: EVENTS,
          description: 'The lifecycle transition of the source that triggers the criterion',
        },
      },
    },
    planning: {
      label: 'Discretionary item',
      description:
        'A human task whose planning table offers a discretionary item to the case worker: a dashed line from the task to the item.',
      style: { dashed: '1', dashPattern: '3 5', endArrow: 'none' },
    },
    association: {
      label: 'Association',
      description: 'Links a text annotation to another element: dotted, without arrowheads.',
      style: { dashed: '1', dashPattern: '2 3', endArrow: 'none' },
    },
  },
};
// Written as Biome formats it, so `npm run check` passes on a freshly generated manifest.
const manifestPath = join(root, 'diadraw-library.json');
writeFileSync(manifestPath, formatCode(manifestPath, JSON.stringify(manifest)));
console.log(`${Object.keys(kinds).length} kinds, ${Object.keys(parts).length} parts`);
