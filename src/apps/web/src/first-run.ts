/**
 * What the web app opens with when there is nothing to restore: the CI pipeline example, a
 * flowchart anyone can read, with a first comment that invites both ways of editing it.
 */

export const WELCOME =
  '// Try editing a label, or drag a box on the canvas.\n// Both editors update automatically.\n';

/** The example the first run opens. */
export const FIRST_RUN_EXAMPLE = 'flow-03';

/** `source` with its leading comment lines replaced by the welcome. */
export function welcome(source: string): string {
  const lines = source.split('\n');
  let first = 0;
  while (first < lines.length && lines[first]!.trimStart().startsWith('//')) {
    first++;
  }
  return WELCOME + lines.slice(first).join('\n');
}
