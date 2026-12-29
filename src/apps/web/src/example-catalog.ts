// Both hosts bundle the same examples. Only the way they read the files differs.
export const exampleGroups = { bpmn: 'BPMN', c4: 'C4', er: 'ER', flow: 'Flowchart', uml: 'UML' };

export const exampleTitle = (name: string) => {
  const words = name
    .replace(/^\w+-\d+-/, '')
    .replaceAll('-', ' ')
    .replace('ci pipeline', 'CI pipeline');
  return words.charAt(0).toUpperCase() + words.slice(1);
};

export function collectExamples(files: Record<string, string>, checkout: string) {
  return Object.entries(files)
    .map(([path, source]) => {
      const name = path
        .split('/')
        .pop()!
        .replace(/\.draw$/, '');
      return { name, source: name === 'c4-01-shop-checkout' ? checkout : source };
    })
    .sort((a, b) => a.name.localeCompare(b.name));
}
