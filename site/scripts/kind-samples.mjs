// The document that shows one kind of a built-in library, for scripts/render-kinds.mjs: the kind
// with its own name as the label, and what it needs to be drawn as a reader will meet it.

/** The built-in libraries of element kinds. The others hold shapes only: PlantUML's icon sets. */
export const drawnLibraries = ['aws', 'bpmn', 'c4', 'cmmn', 'dmn', 'er', 'flowchart', 'gcp', 'uml'];

/**
 * A line for some compartments, so that a class is not an empty box. Not for `parameter`: its box
 * says that the class is a template.
 */
const LINES = {
  attribute: 'name: String',
  method: 'save()',
  literal: 'RED',
  slot: 'name = "Ann"',
  extension: 'payment',
  behavior: 'entry / start()',
};

/** Kinds drawn as a small symbol with the name beside it, where the page has the name already. */
const SYMBOLS = new Set(['uml:actor', 'uml:association', 'uml:accepttime']);

/** An entity of ER is a table, whose rows are its attributes. */
const table = (kind, label) => `  x = er:${kind} "${label}" {
    id = er:attribute "Attribute"
  }
`;

/** Kinds that need another element to look as they do in a diagram: the model of each. */
const SAMPLES = {
  'c4:instance': `  api = container "Orders API"
  x = c4:instance of api
`,
  'er:attribute': `  x = er:entity "Entity" {
    id = er:attribute "Attribute"
  }
`,
  'er:category': `  human = er:entity "Person"
  student = er:entity "Student"
  staff = er:entity "Staff"
  x = er:category "Category set"
  student -[er:subtype]-> human in x
  staff -[er:subtype]-> human in x
`,
  'er:arc': `  account = er:entity "Account"
  human = er:entity "Person"
  company = er:entity "Company"
  x = er:arc "Exclusive arc"
  account -[er:relates]-> human in x
  account -[er:relates]-> company in x
`,
  'er:entity': table('entity', 'Entity'),
  'er:relationship': table('relationship', 'Relationship'),
  'er:associative': table('associative', 'Associative entity'),
};

/** What the view of such a model says besides. */
const VIEWS = {
  // An instance is drawn as the element it is a copy of, which is not in the picture.
  'c4:instance': '  exclude api\n',
  // Closer together, the lines have no room for the arc.
  'er:arc': '  layout spacing 60\n',
};

/**
 * Kinds whose page describes them with something inside, as the groups of the clouds are: a loop has
 * its end under its body, and a case its name on a tab.
 */
const HOLDERS = new Set([
  'c4:environment',
  'c4:node',
  'cmmn:caseplan',
  'cmmn:stage',
  'cmmn:planfragment',
  'dmn:decisionservice',
  'flowchart:loop',
]);

const document = (library, model, view = '') =>
  `import "${library}"\n\nmodel {\n${model}}\n\nview sample {\n  include *\n${view}}\n`;

/** The document that draws the element kind `name`, as its library's manifest describes it. */
export function kindSample(library, name, kind) {
  const ref = `${library}:${name}`;
  if (Object.hasOwn(SAMPLES, ref)) {
    return document(library, SAMPLES[ref], VIEWS[ref]);
  }
  // What a cloud icon has under it is cut off with the picture's margin (render-kinds.mjs).
  const icon = kind.kindLabel !== undefined && kind.drawing !== undefined;
  const label = icon || kind.on || kind.hideName || SYMBOLS.has(ref) ? '' : kind.label;
  const element = `x = ${ref} ${JSON.stringify(label)}`;
  if (kind.kind === 'port') {
    // A port is part of its owner.
    return document(library, `  owner = process "" {\n    ${element}\n  }\n`);
  }
  if (kind.on) {
    // On the edge of a task, both as big as a diagram has them; only a fixed layout keeps it there.
    const { width: w, height: h } = kind.drawing;
    return document(
      library,
      `  owner = ${library}:task ""\n  ${element} on owner\n`,
      `  layout fixed\n  pin owner at 0, 0 size 100, 80\n  pin x at ${70 - w / 2}, ${80 - h / 2} size ${w}, ${h}\n`,
    );
  }
  if (kind.kind === 'group' || HOLDERS.has(ref)) {
    return document(
      library,
      `  ${element} {\n    part = process ""\n  }\n`,
      // A group's name has a line of its own, which the group is not widened for.
      `  size x.part ${Math.max(90, Math.round(6.5 * kind.label.length))}, 30\n`,
    );
  }
  const compartments = (kind.compartments ?? [])
    .map((compartment) => compartment.name ?? compartment)
    .filter((word) => Object.hasOwn(LINES, word))
    .map((word) => `    ${word} ${JSON.stringify(LINES[word])}\n`)
    .join('');
  // A kind that holds a whole diagram is as big as one until it is given a size.
  const width = kind.width ?? kind.drawing?.width ?? 0;
  return document(
    library,
    `  ${element}\n${compartments}`,
    width > 200 || kind.base === 'swimlane' ? '  size x 150, 90\n' : '',
  );
}

/** The line kinds that end at an element of a certain kind, which they are drawn with. */
const TARGETS = { 'uml:provides': 'uml:interface', 'uml:requires': 'uml:interface' };

/** The lines whose target a layout puts first: laid out leftwards, they start on the left. */
const FROM_TARGET = new Set(['uml:requires']);

/** The document that draws the line kind `name` between two boxes. */
export function lineSample(library, name) {
  const ref = `${library}:${name}`;
  const target = Object.hasOwn(TARGETS, ref) ? TARGETS[ref] : undefined;
  // How many of each there are is what a line between entities is drawn with.
  const ends =
    ref === 'er:relates' ? '    source multiplicity "1"\n    target multiplicity "0..*"\n' : '';
  return document(
    library,
    `  a = process ""\n  b = ${target ?? 'process'} ""\n  a -[${ref}]-> b\n${ends}`,
    `  layout direction ${FROM_TARGET.has(ref) ? 'left' : 'right'} spacing 45\n  size a 20, 40\n${target ? '' : '  size b 20, 40\n'}`,
  );
}
