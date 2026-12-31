// The Layer menu of the web app, the desktop app and the VS Code extension: what each layer
// command (Session.layerChoices) is called, and how a menu item names the one it gives.

import type { LayerChoice, LayerCommand } from '@diadraw/wasm';

/** A layer command, for the selected elements or for every one with a tag. */
export interface LayerPick {
  readonly command: LayerCommand;
  readonly tag?: string;
}

const LABELS: Readonly<Record<LayerCommand, string>> = {
  first: 'First layer',
  last: 'Last layer',
  same: 'Same layer',
  release: 'Let the layout place it',
};

/** After `Every “db” `. */
const TAG_LABELS: Readonly<Record<LayerCommand, string>> = {
  first: 'in the first layer',
  last: 'in the last layer',
  same: 'in one layer',
  release: 'where the layout puts it',
};

/** What the menu calls a layer command. */
export const layerLabel = ({ command, tag }: LayerPick): string =>
  tag === undefined ? LABELS[command] : `Every “${tag}” ${TAG_LABELS[command]}`;

/** Let the layout place it. */
export const RELEASE: LayerPick = { command: 'release' };

/** What a menu item carries for the command: `first`, or `first db` for a tag. */
export const layerValue = ({ command, tag }: LayerPick): string =>
  tag === undefined ? command : `${command} ${tag}`;

/** The command that `layerValue` wrote; undefined for anything else. */
export function readLayerValue(value: string): LayerPick | undefined {
  const space = value.indexOf(' ');
  const name = space < 0 ? value : value.slice(0, space);
  if (!isLayerCommand(name)) {
    return undefined;
  }
  return space < 0 ? { command: name } : { command: name, tag: value.slice(space + 1) };
}

/** Whether `name` is one of the layer commands. */
export const isLayerCommand = (name: unknown): name is LayerCommand =>
  typeof name === 'string' && Object.hasOwn(LABELS, name);

/** The menu without a selection: the commands for one, which nothing can be chosen of. */
export const NO_LAYER_CHOICES: readonly LayerChoice[] = (
  ['first', 'last', 'same', 'release'] as const
).map((command) => ({ command, on: false, problem: 'Select a shape first' }));
