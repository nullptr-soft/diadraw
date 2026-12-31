// Both hosts bundle the same examples. Only the way they read the files differs.
export const exampleGroups = { bpmn: 'BPMN', c4: 'C4', er: 'ER', flow: 'Flowchart', uml: 'UML' };

/** The title of an example, from the name of its file. */
export const exampleTitle = (name: string) => {
  const words = name
    .replace(/^\w+-\d+-/, '')
    .replaceAll('-', ' ')
    .replace('ci pipeline', 'CI pipeline');
  return words.charAt(0).toUpperCase() + words.slice(1);
};

/**
 * The examples in these files, sorted by name. `checkout` is the text of `c4-01-shop-checkout`, in
 * place of the one in its file.
 */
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
