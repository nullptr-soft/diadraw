import type { LayerChoice } from '@diadraw/wasm';
import { layerLabel, type LayerPick } from '@diadraw/web/layer-menu';

/** A layer command in VS Code's picker. */
export interface LayerItem extends LayerPick {
  readonly label: string;
  /** On a command that holds: choosing it takes it back. */
  readonly description?: string;
}

/** The layer commands that can be given for a selection, as the picker lists them. */
export const layerItems = (choices: readonly LayerChoice[]): LayerItem[] =>
  choices
    .filter((c) => c.problem === undefined)
    .map(({ command, tag, on }) => ({
      command,
      ...(tag !== undefined && { tag }),
      label: layerLabel({ command, ...(tag !== undefined && { tag }) }),
      ...(on && { description: 'on: choose it to switch it off' }),
    }));
