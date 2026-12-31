/** Taking a view or a scenario out of the diagram: whether it can go, and what goes with it. */

import type { Model, Scenario, View } from '@diadraw/wasm';
import type { ViewsShown } from './view-order';

/** Whether the view shown can be removed: the text writes it, and others besides it. */
export const canRemoveView = ({
  writtenViews,
  current,
}: Pick<ViewsShown, 'writtenViews' | 'current'>): boolean =>
  writtenViews.length > 1 && writtenViews.includes(current);

/** The scenario that a view draws, unless another file declares it: that file changes it. */
export function ownScenario(
  model: Pick<Model, 'views' | 'scenarios'> | undefined,
  view: string | undefined,
): Scenario | undefined {
  const id = view === undefined ? undefined : model?.views[view]?.scenario;
  const scenario = model?.scenarios?.find((s) => s.id === id);
  return scenario?.importedFrom === undefined ? scenario : undefined;
}

/** The name of the file at `path`, without the folders. */
export const fileName = (path: string): string => path.slice(path.search(/[^/\\]*$/));

/** The views that draw a scenario, by id. */
const viewsOf = (views: Readonly<Record<string, View>>, scenario: string): string[] =>
  Object.values(views)
    .filter((v) => v.scenario === scenario)
    .map((v) => v.id);

/** What is asked before view `id` is removed. */
export function viewRemovalQuestion(views: Readonly<Record<string, View>>, id: string): string {
  const scenario = views[id]?.scenario;
  const question = `Remove “${id}” from this diagram?`;
  return scenario !== undefined && viewsOf(views, scenario).length === 1
    ? `${question} The scenario “${scenario}” stays, so a view of its own still shows it.`
    : question;
}

/** What is asked before a scenario is removed; `views` has at least one that draws it. */
export function scenarioRemovalQuestion(
  views: Readonly<Record<string, View>>,
  { id, name }: Pick<Scenario, 'id' | 'name'>,
): string {
  const names = viewsOf(views, id).map((view) => `“${view}”`);
  const title = name === id.slice(id.lastIndexOf('.') + 1) ? '' : `, “${name}”,`;
  const drawn = names.length > 1 ? `the views ${names.join(', ')}` : `the view ${names[0]}`;
  return `Remove the scenario “${id}”${title} from this diagram with its steps and ${drawn}?`;
}
