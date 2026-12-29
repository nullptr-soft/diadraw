// Generates assets/builtin/dmn: the element and relationship kinds of DMN's decision
// requirements diagrams (DRDs), and the parts their notation is drawn from (original artwork).
// node tools/gen/dmn_library.mjs, then node tools/gen/builtin_libraries.mjs
//
// One kind per DRD element (dmn:decision, dmn:businessknowledgemodel, dmn:inputdata, …) and one
// relationship kind per
// requirement (dmn:information, dmn:knowledge, dmn:authority), as the bpmn library has one kind
// per BPMN element. A decision service gathers its decisions with `in`, as a BPMN lane does,
// since DMN's decisions belong to the model and a service only lists them. Membership is said
// once, by `in`: a decision says whether it is one of its service's outputs or `encapsulated`,
// and the service's inputs are what the requirements into its decisions bring.
import { mkdirSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { formatCode } from '../lib/format.mjs';

const root = fileURLToPath(new URL('../../assets/builtin/dmn/', import.meta.url));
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

const outline = (body) =>
  `${body} fill="${PAPER}" stroke="${INK}" stroke-width="1.5" stroke-linejoin="round"/>`;
part('decision', 180, 80, outline('<rect x="1" y="1" width="178" height="78"'));
part('inputdata', 125, 45, outline('<rect x="1" y="1" width="123" height="43" rx="21.5"'));
// A knowledge source: a page whose bottom edge waves.
part(
  'knowledgesource',
  100,
  63,
  outline('<path d="M1 1 H99 V54 C82 44 66 44 50 54 C34 64 18 64 1 54 Z"'),
);
// A business knowledge model: a box with its top left and bottom right corners cut off.
part(
  'bkm',
  135,
  46,
  `<path d="M13 1 H134 V33 L121 45 H1 V13 Z" fill="${PAPER}" stroke="${INK}" stroke-width="1.5" stroke-linejoin="round"/>`,
);
// A text annotation: an open bracket on the left, as BPMN's.
part(
  'annotation',
  100,
  30,
  `<rect x="0" y="0" width="100" height="30" fill="none"/><path d="M12 1 H1.5 V29 H12" fill="none" stroke="${INK}" stroke-width="1.3"/>`,
);
// A group: a dash-dotted rounded box, as BPMN's.
part(
  'group',
  200,
  120,
  `<rect x="1" y="1" width="198" height="118" rx="8" fill="none" stroke="${INK}" stroke-width="1.3" stroke-dasharray="8 3 2 3"/>`,
);

const kinds = {
  decision: {
    label: 'Decision',
    description:
      'Determines an output from its inputs by its decision logic (a decision table, an expression): a box.',
    category: 'Decisions',
    base: 'rect',
    drawing: { width: 180, height: 80, labelPosition: 'inside', layers: [{ part: 'decision' }] },
    facts: {
      question: { type: 'text', description: 'The question the decision answers' },
      answers: { type: 'text', description: 'The answers it allows, as DMN writes them' },
      encapsulated: {
        type: 'bool',
        default: false,
        description:
          'For a decision `in` a decision service: `true` when the service uses it only inside, rather than as one of its outputs (in several services, when it is an output of none)',
      },
    },
  },
  businessknowledgemodel: {
    label: 'Business knowledge model',
    description:
      'Reusable decision logic, a function that decisions invoke: a box with two corners cut off.',
    category: 'Decisions',
    keywords: ['business knowledge model', 'bkm', 'function'],
    base: 'rect',
    drawing: { width: 135, height: 46, labelPosition: 'inside', layers: [{ part: 'bkm' }] },
  },
  decisionservice: {
    label: 'Decision service',
    description:
      'A set of decisions that can be invoked as one: a rounded box round the decisions that are `in` it, which stay in the model and may be in other services too.',
    category: 'Decisions',
    base: 'rounded',
    width: 320,
    height: 240,
    fill: PAPER,
    stroke: INK,
    fontColor: INK,
    // Round the decisions `in` it, a solid line rather than a group's dashes.
    style: { dashed: '0', strokeWidth: '1.5', rounded: '1' },
  },
  inputdata: {
    label: 'Input data',
    description: 'Information a decision takes from outside: a box with round ends.',
    category: 'Inputs',
    keywords: ['input data'],
    base: 'stadium',
    drawing: { width: 125, height: 45, labelPosition: 'inside', layers: [{ part: 'inputdata' }] },
  },
  knowledgesource: {
    label: 'Knowledge source',
    description:
      'The authority for a decision or a business knowledge model (a policy, a regulation, an expert): a page with a wavy bottom edge.',
    category: 'Inputs',
    keywords: ['knowledge source', 'authority'],
    base: 'document',
    drawing: {
      width: 100,
      height: 63,
      labelPosition: 'inside',
      layers: [{ part: 'knowledgesource' }],
    },
  },
  annotation: {
    label: 'Text annotation',
    description: 'A comment on the diagram: an open bracket with the text.',
    category: 'Artifacts',
    base: 'note',
    drawing: { width: 100, height: 30, labelPosition: 'inside', layers: [{ part: 'annotation' }] },
  },
  group: {
    label: 'Group',
    description: 'Gathers elements that are `in` it, without owning them: a dash-dotted box.',
    category: 'Artifacts',
    base: 'rounded',
    drawing: { width: 200, height: 120, labelPosition: 'inside', layers: [{ part: 'group' }] },
  },
};

// ------------------------------------------------------------------ fragments

writeFileSync(
  join(root, 'fragments', 'requirements.draw'),
  `\${decision} = \${alias}:decision "\${decision_name}"
\${input} = \${alias}:inputdata "\${input_name}"
\${rules} = \${alias}:businessknowledgemodel "\${rules_name}"
\${policy} = \${alias}:knowledgesource "\${policy_name}"
\${input} -[\${alias}:information]-> \${decision}
\${rules} -[\${alias}:knowledge]-> \${decision}
\${policy} -[\${alias}:authority]-> \${decision}
`,
);

// ------------------------------------------------------------------ manifest

// What can't contain other elements (`canContain`), nor can a kind built on one of these.
for (const id of [
  'decision',
  'businessknowledgemodel',
  'inputdata',
  'knowledgesource',
  'annotation',
]) {
  kinds[id].canContain = false;
}

const manifest = {
  name: 'dmn',
  version: '1.0.0',
  description:
    "DMN's decision requirements diagrams: decisions, business knowledge models, decision services, input data and knowledge sources, and the information, knowledge and authority requirements between them.",
  license: 'MIT',
  author: 'DiaDraw',
  source: { kind: 'original' },
  kinds,
  parts,
  fragments: {
    requirements: {
      label: 'Decision and its requirements',
      category: 'Fragments',
      description:
        'A decision with the input data, business knowledge model and knowledge source it requires.',
      params: [
        { name: 'decision', default: 'eligibility' },
        { name: 'decision_name', default: 'Eligibility' },
        { name: 'input', default: 'applicant' },
        { name: 'input_name', default: 'Applicant' },
        { name: 'rules', default: 'rules' },
        { name: 'rules_name', default: 'Eligibility rules' },
        { name: 'policy', default: 'policy' },
        { name: 'policy_name', default: 'Lending policy' },
      ],
      text: 'fragments/requirements.draw',
    },
  },
  // A requirement goes from what is required to what requires it, as DMN draws it: the
  // arrowhead is at the decision that needs the information.
  relationships: {
    information: {
      label: 'Information requirement',
      description:
        'A decision needs the output of another decision or an input data: a solid line with a filled arrowhead.',
      style: { endArrow: 'block', endFill: '1' },
    },
    knowledge: {
      label: 'Knowledge requirement',
      description:
        'A decision or business knowledge model invokes a business knowledge model: a dashed line with an open arrowhead.',
      style: { dashed: '1', dashPattern: '6 3', endArrow: 'open' },
    },
    authority: {
      label: 'Authority requirement',
      description:
        'A knowledge source is the authority for a decision, a business knowledge model or another knowledge source: a dashed line ending in a filled dot.',
      style: { dashed: '1', dashPattern: '6 3', endArrow: 'oval', endFill: '1' },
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
