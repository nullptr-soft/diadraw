import { collectExamples, exampleGroups, exampleTitle } from '@diadraw/web/example-catalog';

declare const DIADRAW_EXAMPLES: Record<string, string>;
declare const DIADRAW_CHECKOUT: string;

/** The examples by group, each with a title to show, as the extension's build collects them. */
export function catalog(files = DIADRAW_EXAMPLES, checkout = DIADRAW_CHECKOUT) {
  const examples = collectExamples(files, checkout);
  return Object.entries(exampleGroups).map(([prefix, label]) => ({
    label,
    entries: examples
      .filter((x) => x.name.startsWith(prefix + '-'))
      .map((x) => ({ ...x, title: exampleTitle(x.name) })),
  }));
}

/** The examples of one category, as the picker lists them. */
export type ExampleGroup = {
  label: string;
  entries: { name: string; title: string }[];
};

/** Keep source text on the extension host, even for the in-canvas chooser. */
export function choices(groups: ReturnType<typeof catalog>): ExampleGroup[] {
  return groups.map(({ label, entries }) => ({
    label,
    entries: entries.map(({ name, title }) => ({ name, title })),
  }));
}
