/**
 * The DiaDraw C++ core (src/) as WebAssembly.
 *
 * `loadDiaDraw()` instantiates the module once; everything after is synchronous. Models,
 * operations and geometry have the shapes in `types.ts`, and text offsets are UTF-16, like
 * JavaScript strings and editors.
 */
import type {
  Box,
  EdgeRoute,
  Element,
  Guide,
  GuideSnap,
  LayoutHint,
  Model,
  Operation,
  Point,
  Relationship,
} from './types.js';
import type { ModuleOptions, RawModule, RawSession } from './core/diadraw.mjs';
import { Emitter } from './events.js';

export type { ModuleOptions } from './core/diadraw.mjs';
export type * from './types.js';

export interface Span {
  readonly from: number;
  readonly to: number;
}

export interface Diagnostic extends Span {
  readonly severity: 'error' | 'warning';
  readonly message: string;
  /** 1-based line and column of `from`; the column counts UTF-16 units. */
  readonly line: number;
  readonly column: number;
}

export interface SourceMap {
  readonly model?: Span;
  readonly elements: Readonly<
    Record<string, { decl: Span; name: Span; kind: Span; label?: Span; body?: Span }>
  >;
  readonly relationships: Readonly<Record<string, { decl: Span; target: Span; label?: Span }>>;
  readonly groups: Readonly<Record<string, { decl: Span; body: Span }>>;
  readonly views: Readonly<
    Record<
      string,
      {
        decl: Span;
        body: Span;
        layout?: Span;
        hints: readonly Span[];
        /** One per decoration, in view order; omitted when there are none. */
        decorations?: readonly Span[];
        selectors: readonly {
          list: 'include' | 'exclude';
          selector: string;
          span: Span;
          statement: Span;
        }[];
      }
    >
  >;
  readonly libraries?: Readonly<Record<string, Span>>;
  /** `login = scenario { … }` declarations; omitted when there are none. */
  readonly scenarios?: Readonly<Record<string, { decl: Span; name: Span; body?: Span }>>;
}

export interface ParseResult {
  readonly model: Model;
  readonly diagnostics: readonly Diagnostic[];
  readonly sourceMap: SourceMap;
  readonly operations: readonly Operation[];
}

/** Whether Format Document puts properties on lines of their own (see `formatSource`). */
export type FormatWrap = 'never' | 'long' | 'always';

export type HighlightToken = readonly [from: number, to: number, tag: string];

/**
 * A block a text pane can fold (`model`, `view`, an element with children, a group, …): `from`
 * and `to` are the hidden text in UTF-16 offsets, from the end of the `{` line (`startLine`) to
 * the end of the line before the `}` (`endLine`), so the `}` keeps its line. Lines are 0-based.
 */
export interface FoldRange {
  readonly from: number;
  readonly to: number;
  readonly startLine: number;
  readonly endLine: number;
}

/** One entry of the completion list: what it shows, and what it writes. */
export interface CompletionItem {
  readonly label: string;
  /** `keyword`, `element`, `kind`, `style-key`, `value`, `library`, `snippet`, … */
  readonly kind: string;
  /** One line beside the label; absent when there is nothing to say. */
  readonly detail?: string;
  /** The text that replaces the word. */
  readonly insert: string;
  /** A snippet's first field, `[from, to]` in `insert` (UTF-16): selected after it is written. */
  readonly field?: readonly [number, number];
  /** The parts of the label the typed word matched, `[from, to]` in UTF-16, for drawing in bold. */
  readonly matched: readonly (readonly [number, number])[];
}

/**
 * Whether the text pane's completion list is open, as the core's controller
 * (dd::complete::Completer) keeps it for every app, and the word its items replace (UTF-16).
 */
export type CompletionState =
  { readonly open: false } | { readonly open: true; readonly from: number; readonly to: number };

/** The completion list with its items, best first. */
export type CompletionList =
  | { readonly open: false }
  | {
      readonly open: true;
      readonly from: number;
      readonly to: number;
      readonly items: readonly CompletionItem[];
    };

export interface TextEdit {
  readonly from: number;
  readonly to: number;
  readonly insert: string;
}

/** A change to the text: apply `edits` to the old text, or take `source` whole. */
export interface SourceUpdate {
  readonly source: string;
  readonly edits: readonly TextEdit[];
  readonly model: Model;
  /** False when the change could not be made in place and the file was reprinted. */
  readonly minimal: boolean;
  readonly diagnostics: readonly Diagnostic[];
  /**
   * Lines the change named so that a route could refer to them, and derived ids that moved with
   * them (old id to new, all at once); absent when none. A selection follows them.
   */
  readonly renamedLines?: readonly { readonly from: string; readonly to: string }[];
}

/** Inspector fields an edit would refuse, each with why: `{ id: '"2x" is not a name: …' }`. */
export type FieldProblems = Readonly<Record<string, string>>;

export interface SessionState {
  /** The model, with an implicit view of everything when the text declares none. */
  readonly model: Model;
  readonly diagnostics: readonly Diagnostic[];
  readonly views: readonly { readonly id: string; readonly algorithm: string }[];
  /**
   * Every file the text's `import` lines read, through other files too: what a host watches, to
   * call `reloadImports` when one changes.
   */
  readonly importedFiles: readonly string[];
}

/** The lines a view draws to an interface drawn as a ball or a socket (RenderedView.interfaceSides). */
export interface InterfaceSides {
  /** A line provides it: drawn as a ball. */
  readonly provided: boolean;
  /** A line requires it: drawn as a socket. */
  readonly required: boolean;
}

/**
 * Whether an interface drawn with `dropped`'s lines, joined to one drawn with `onto`'s, connects
 * anything: not when both are only provided (two balls) or both only required (two sockets).
 * The core's joining_connects.
 */
export function joiningConnects(dropped: InterfaceSides, onto: InterfaceSides): boolean {
  const oneSided = dropped.provided !== dropped.required;
  return !oneSided || dropped.provided !== onto.provided || dropped.required !== onto.required;
}

/** A laid-out, rendered view: SVG markup to place in an `<svg>`, and the geometry behind it. */
export interface RenderedView {
  /** The view's id. */
  readonly view: string;
  readonly content: string;
  readonly viewBox: string;
  readonly width: number;
  readonly height: number;
  /** The view's layout algorithm: `layered`, `fixed` or `sequence`. */
  readonly algorithm: string;
  /**
   * Boxes and routes by id. A line drawn as connectors (`connector "A" a -> b`) has none of its
   * own: its parts are `connector:source:<id>` and `connector:target:<id>`, a connector's box in
   * `nodes` and the short line to it in `edges`.
   */
  readonly nodes: Readonly<Record<string, Box>>;
  readonly edges: Readonly<Record<string, EdgeRoute>>;
  /** Turned nodes: degrees clockwise about the centre of their (unturned) box. */
  readonly rotations: Readonly<Record<string, number>>;
  /** The lanes the layout placed, each with whether its name runs down its side. */
  readonly lanes: Readonly<Record<string, boolean>>;
  readonly ignoredHints: readonly LayoutHint[];
  /** Ids of the elements the view shows, of those drawn as containers, and of its relationships. */
  readonly elements: readonly string[];
  readonly containers: readonly string[];
  readonly relationships: readonly string[];
  /** Each port the view shows (a child of kind `port`, drawn on its owner's edge), with its owner. */
  readonly ports: Readonly<Record<string, string>>;
  /** Each element the view shows that is inside another one, with its parent in the model. */
  readonly parents: Readonly<Record<string, string>>;
  /** The element the view is of (`view … of shop`), null for the whole model. */
  readonly scope: string | null;
  /**
   * Elements that stay where they are: drawn on another element's edge or on a line (`on`), or
   * anchored on their parent (an adornment).
   */
  readonly attached: readonly string[];
  /** The containers a node can be dropped into: parents of a drawn child other than a port, an adornment or a row. */
  readonly holders: readonly string[];
  /** The drawn elements that can't contain others (`canContain`), ports among them: no node is dropped into one. */
  readonly closedToDrops: readonly string[];
  /** The interfaces drawn as a ball, a socket or both: one dropped on another joins them. */
  readonly joinable: readonly string[];
  /**
   * Each of `joinable` with the lines the view draws to it: any that provides it (a ball) and any
   * that requires it (a socket). Two only provided, or two only required, do not join.
   */
  readonly interfaceSides: Readonly<Record<string, InterfaceSides>>;
  /** Each element drawn as a row of a table, with the table. */
  readonly rowTables: Readonly<Record<string, string>>;
  /**
   * The elements at each end of the relationships written in the text (relationships a view
   * lifts from hidden elements are left out), lines drawn as connectors among them. A canvas can
   * reconnect those with a route of their own in `edges`.
   */
  readonly ends: Readonly<Record<string, { readonly source: string; readonly target: string }>>;
  /** The `group "…" { }` blocks drawn as boxes, outermost first. */
  readonly groups: readonly DrawnGroup[];
  /** The notes, text, boxes and legends drawn, in the view's order. */
  readonly decorations: readonly DrawnDecoration[];
  /** A sequence view's steps, for its canvas to pick and move; null for any other view. */
  readonly sequence: SequenceSteps | null;
}

/**
 * One line of a scenario's steps as they print, without the scenario's own head and closing
 * brace: a step, a frame's or coregion's head (`open`), a frame's further section and a closing
 * brace. `row` is its steps panel row (a closing brace gives its block's), `end` an `open` line's
 * closing brace (any other line: itself).
 */
export interface StepLine {
  readonly kind: 'step' | 'open' | 'section' | 'close';
  readonly depth: number;
  readonly row: number;
  readonly end: number;
}

/** Where a sequence view draws its scenario's steps, as the C++ SequenceGeometry has them. */
export interface SequenceSteps {
  readonly lines: readonly StepLine[];
  /** The height of the place before each line, then after the last. */
  readonly gaps: readonly number[];
  /** Where each line is drawn: a message's parts carry its index in `messages`. */
  readonly hits: readonly { readonly box: Box; readonly line: number; readonly message?: number }[];
  readonly lifelines: Readonly<
    Record<string, { readonly x: number; readonly top: number; readonly bottom: number }>
  >;
  /** Each drawn message's points, from its sender to its receiver. */
  readonly messages: readonly (readonly Point[])[];
  readonly left: number;
  readonly right: number;
}

/**
 * An edit a sequence view's canvas makes to its scenario: `move` line `line` to gap `gap`; `add`
 * a message from lifeline `from` to `to` at gap `gap`; `reconnect` an `end` of the message on row
 * `row` to lifeline `to`; `remove` row `row`.
 */
export type StepGesture =
  | { readonly kind: 'move'; readonly line: number; readonly gap: number }
  | { readonly kind: 'add'; readonly gap: number; readonly from: string; readonly to: string }
  | {
      readonly kind: 'reconnect';
      readonly row: number;
      readonly end: 'source' | 'target';
      readonly to: string;
    }
  | { readonly kind: 'remove'; readonly row: number };

/** What an importer could not carry over. */
export interface ImportReport {
  readonly dropped: readonly {
    readonly line?: number;
    readonly message: string;
    readonly construct?: string;
  }[];
  readonly notes: readonly string[];
  readonly unknownShapes?: Readonly<Record<string, number>>;
  readonly unknownStyles?: Readonly<Record<string, number>>;
  readonly stats?: Readonly<Record<string, number>>;
}

export interface ImportResult {
  readonly model: Model;
  readonly report: ImportReport;
  /** The model as DiaDraw text, with the style blocks last (after the model and its views). */
  readonly source: string;
}

/** Reads local includes (PlantUML, Structurizr): a file, or every file under a directory. */
export type IncludeResolver = (
  path: string,
  from: string | undefined,
) => readonly { readonly path: string; readonly text: string }[] | undefined;

export interface ImportOptions {
  /** Draw draw.io stencils with the artwork of the drawio-* libraries (needs `loadDrawioIndex`). */
  readonly stencils?: boolean;
  /** draw.io: `drop` leaves out every `drawio.*` property, `drawio.id` too; `keep` by default. */
  readonly drawioProperties?: 'keep' | 'drop';
  readonly resolve?: IncludeResolver;
}

/** draw.io stencil sets drawn as SVG (`readStencilSets`). */
export interface StencilSets {
  readonly sets: readonly {
    readonly name: string;
    readonly file: string;
    readonly shapes: readonly {
      readonly style: string;
      readonly id: string;
      readonly label: string;
      readonly width: number;
      readonly height: number;
      readonly body: string;
    }[];
    readonly skipped: readonly { readonly name: string; readonly reason: string }[];
  }[];
  readonly colors: { readonly fill: string; readonly stroke: string; readonly glyph: string };
}

/** One page of a draw.io or BPMN export: a view and its laid-out geometry. */
export interface ExportPage {
  readonly view: string;
  readonly nodes: Readonly<Record<string, Box>>;
  readonly edges: Readonly<
    Record<
      string,
      {
        readonly points: readonly { x: number; y: number }[];
        /** A `perpendicular` line's stubs (EdgeRoute.stubs), which draw.io gets as waypoints. */
        readonly stubs?: boolean;
      }
    >
  >;
  /** The lanes the layout placed (RenderedView.lanes): their orientation in the file. */
  readonly lanes?: Readonly<Record<string, boolean>>;
  /**
   * Drawn in its libraries' own drawing, whatever the view's notation: one that draws other
   * elements and lines than the model's (Chen's diamonds) cannot be written as the model's.
   */
  readonly ownDrawing?: boolean;
  /**
   * A view of a scenario: its lifelines, bars, messages, destructions, frames, notes and refs, as
   * the export writes them. Passed back to the export as it came.
   */
  readonly sequence?: unknown;
  /**
   * Where the view's notes, texts and boxes landed, by their index in the view, with an attached
   * note's line to its element: the export writes them as draw.io cells.
   */
  readonly decorations?: readonly {
    readonly index: number;
    readonly box: Box;
    readonly connector?: readonly { x: number; y: number }[];
  }[];
}

/** A library shape as the renderer and the palette show it. */
export interface ShapeArt {
  readonly body?: string;
  readonly viewBox?: string;
  readonly base?: string;
  readonly width?: number;
  readonly height?: number;
  readonly kind?: string;
  readonly labelPosition?: 'below' | 'inside';
  readonly colors?: { readonly fill?: readonly string[]; readonly stroke?: readonly string[] };
  readonly label: string;
}

/** One entry of the palette: a shape, a composite, an element kind or a fragment of a library a model uses. */
export interface PaletteItem {
  readonly type: 'shape' | 'composite' | 'kind' | 'fragment';
  readonly alias: string;
  readonly library: string;
  readonly id: string;
  /** `alias:id`, what `shape` refers to (shapes and composites) or what elements are declared as (kinds). */
  readonly ref: string;
  readonly label: string;
  readonly category: string;
  /** The kind of the element the item adds: built-in (`component`) or a library's (`alias:kind`). */
  readonly kind?: string;
  readonly keywords: readonly string[];
  readonly art?: ShapeArt;
  readonly description?: string;
}

/** A relationship kind a library adds (`-[uml:inherits]->`). */
export interface RelationshipKindItem {
  /** `alias:id`, what an arrow names. */
  readonly ref: string;
  readonly label: string;
  readonly alias: string;
  /**
   * The multiplicities its ends offer, each with how a picker shows it (`1..*  one or more`): those
   * its library draws in their own way (`endArrows`, er:relates' crow's feet). Absent for none.
   */
  readonly multiplicities?: readonly { readonly value: string; readonly label: string }[];
}

/** A notation a library declares (`notation er:chen` in a view): another way to draw its kinds. */
export interface NotationItem {
  /** `alias:name`, what `notation` names. */
  readonly ref: string;
  readonly label: string;
  readonly description?: string;
}

export interface Palette {
  readonly items: readonly PaletteItem[];
  /** The libraries' relationship kinds, which the palette does not show but an inspector offers. */
  readonly relationshipKinds: readonly RelationshipKindItem[];
  /** The libraries' notations, which a view picks. */
  readonly notations: readonly NotationItem[];
  /** library imports whose library is not available, with why. */
  readonly unresolved: readonly { readonly spec: string; readonly message: string }[];
}

/**
 * A picker for a fact that names an element, under an inspector's Facts field: the fact, what it
 * says, and what it offers: unsaid (`''`, shown as `(none)`) first, then the elements it may name,
 * each by its full id with what the picker shows for it (`API (bank.api)`, or the id alone for an
 * element without a name of its own), and last what the fact names as written when it is none of
 * those.
 */
export interface FactPicker {
  readonly fact: string;
  readonly description: string;
  readonly choices: readonly { readonly value: string; readonly label: string }[];
}

export interface LibraryInfo {
  readonly name: string;
  readonly version: string;
  readonly description?: string;
  readonly builtin: boolean;
}

export interface LibraryIssue {
  readonly severity: 'error' | 'warning';
  readonly message: string;
  readonly path?: string;
}

export interface Selection {
  readonly elements: readonly string[];
  readonly relationships: readonly string[];
  /** `group "…" { }` blocks the view draws as boxes (RenderedView.groups); absent: none. */
  readonly groups?: readonly string[];
  /** The view's notes, text, boxes and legends, by their index in its decorations; absent: none. */
  readonly decorations?: readonly number[];
}

/** A note, text, box or legend a view draws. */
export interface DrawnDecoration {
  /** Its index in the view's decorations (the SVG's `data-decoration`). */
  readonly index: number;
  readonly kind: 'note' | 'text' | 'box' | 'legend' | 'arrow';
  readonly box: Box;
  /** A note, text or legend, drawn over the nodes; a box is drawn behind them. */
  readonly front: boolean;
  /** False for a box drawn `around` elements, which goes with them. */
  readonly movable: boolean;
  /** What a screen reader calls it: its text, else its name, else what it is (`Legend`). */
  readonly name: string;
  /**
   * The elements it is placed by, so it moves when they do: the one it is placed beside, or those
   * a box is drawn `around`, or those an arrow ends at. Empty for one placed `at` a point.
   */
  readonly follows: readonly string[];
  /** An arrow's line, from its start to its end; empty for the others. */
  readonly points: readonly Point[];
  /** An arrow's two ends, its start first; empty for the others. */
  readonly ends: readonly ArrowTarget[];
}

/** What an arrow between decorations is drawn to: a decoration of the view, or an element. */
export type ArrowTarget = { readonly decoration: number } | { readonly element: string };

/** A `group "…" { }` block a view draws as a box. */
export interface DrawnGroup {
  readonly id: string;
  readonly name: string;
  /** Its box's key in `nodes`. */
  readonly node: string;
  /**
   * What a drag of the group moves: the drawn elements declared in it or in a group inside it,
   * and every drawn element inside those, in the view's order.
   */
  readonly members: readonly string[];
}

/**
 * A predefined style, as the inspector's swatch shows it: the look the view's theme gives a tag
 * (`style tag "blue"` in the theme), applied by tagging an element or a line with it.
 */
export interface StyleSwatch {
  readonly tag: string;
  /** The fill, line and text colour its look gives an element; "" for one it does not set. */
  readonly fill: string;
  readonly stroke: string;
  readonly text: string;
  /** Whether every selected item has the tag, so a click takes it off. */
  readonly on: boolean;
}

/** A change to a session's text: from the host (`setSource`), or an operation or gesture. */
export interface SessionChange {
  /** The text update an operation or gesture made; absent when the host set the text. */
  readonly update?: SourceUpdate;
  readonly state: SessionState;
}

/** What a session tells its listeners, by event type. */
export interface SessionEvents {
  /** The text changed; the session is already in its new state. */
  readonly change: SessionChange;
  /** Library shapes were resolved again (`refreshLibraries`): render the views again. */
  readonly libraries: undefined;
}

/** Stops a listener. */
export type Unsubscribe = () => void;

/** One row of a scenario's steps panel: a step, or a frame, section or coregion line. */
export interface StepRow {
  readonly kind: 'step' | 'frame' | 'section' | 'coregion';
  /** 0 for the scenario's own steps, one more inside each frame or coregion. */
  readonly depth: number;
  /** The row as one line of the language, without braces: `user -> web "Log in"`, `alt "ok"`. */
  readonly text: string;
  readonly canMoveUp: boolean;
  readonly canMoveDown: boolean;
}

/** A choice of a steps panel's Add menu: the step it adds, naming the scenario's participants. */
export interface StepTemplate {
  readonly label: string;
  readonly text: string;
}

/** What a steps panel does to a row. */
export type StepEdit = 'insert' | 'replace' | 'remove' | 'moveUp' | 'moveDown';

/**
 * An editing session: the text, its parse and the last layout of each view. Gestures turn into
 * minimal text updates; the session moves to the new text and tells its listeners, so panes can
 * follow changes whoever made them. Call `dispose()` when done.
 */
export interface Session {
  on<K extends keyof SessionEvents>(
    type: K,
    listener: (event: SessionEvents[K]) => void,
  ): Unsubscribe;
  readonly source: string;
  setSource(source: string): void;

  state(): SessionState;

  render(viewId: string): RenderedView;

  /**
   * Applies an operation. With `show`, one that adds elements also makes the view draw those of
   * `elements` it would leave out, by adding them to its `include`, as one change; not one its
   * `exclude` takes, nor in a scenario's view without `include`, which draws its participants.
   */
  apply(
    operation: Operation,
    show?: { readonly view: string; readonly elements: readonly string[] },
  ): SourceUpdate;

  /** Turns a dropped node into a hint (alignment, a pin, or `pin … at` when `freeform`). */
  drop(viewId: string, id: string, box: Box, freeform?: boolean): SourceUpdate | undefined;

  /**
   * A node dropped into another container (`parent`), or out of its own (no `parent`: to the top
   * level), as one change. The layout places it there, without the hints that placed it before; a
   * `layout fixed` view pins it at `box`. `id` is its id afterwards (`edge.web` for `shop.web` moved
   * into `edge`). One in `parent` already is dropped at `box` instead, as `drop` does with
   * `freeform`; undefined when that changes nothing.
   */
  reparent(
    viewId: string,
    id: string,
    parent: string | undefined,
    box: Box,
    freeform?: boolean,
  ): { id: string; update: SourceUpdate } | undefined;

  /** The hint a drop would write, without writing it: for a preview while dragging. */
  dropHint(viewId: string, id: string, box: Box, freeform?: boolean): LayoutHint | undefined;

  /**
   * A node resized on the canvas. In a `layout fixed` view: `pin id at X, Y size W, H`, rewritten
   * where the pin stands; in other views `size id W, H`, which the layout keeps. Undefined when
   * nothing changes.
   */
  resize(viewId: string, id: string, box: Box): SourceUpdate | undefined;

  /**
   * Sizes elements to fit their content: removes their `size` hints and the sizes of their pins
   * (in a fixed view a container's pin goes, so it wraps its children). Undefined when nothing
   * changes.
   */
  fit(viewId: string, ids: string[]): SourceUpdate | undefined;

  /** A node turned `degrees` clockwise on the canvas: `rotate id D` (0 removes it). */
  rotate(viewId: string, id: string, degrees: number): SourceUpdate | undefined;

  /**
   * Draws a line as a pair of connectors labelled `label` (`connector "A" a -> b`), replacing its
   * routes; throws on an empty label or in a sequence view. Undefined when nothing changes.
   */
  drawAsConnectors(viewId: string, id: string, label: string): SourceUpdate | undefined;

  /** Draws a line drawn as connectors as a line again. Undefined when nothing changes. */
  drawAsLine(viewId: string, id: string): SourceUpdate | undefined;

  /** The label of the line's connectors in the view; undefined when it is drawn as a line. */
  connectorLabel(viewId: string, id: string): string | undefined;

  /** A label no connector in the view has yet: A, B, … then A1, … */
  freeConnectorLabel(viewId: string): string;

  /**
   * Several elements dragged together by `offset`, as one change: boxes get `pin … at` where they
   * land, whatever the layout (in a fixed view an unpinned container whose drawn children all move
   * stays unpinned, and lines whose ends both move keep their bend points relative to them); ids
   * not drawn in the view are ignored. Undefined when nothing changes; throws on an offset that is
   * not finite.
   */
  move(viewId: string, ids: readonly string[], offset: Point): SourceUpdate | undefined;

  /**
   * A note, text, box or legend of the view (its index) dragged so its top-left corner is at
   * `at`: `at X, Y` (whole numbers) in place of the element it was placed by; its size stays.
   * Undefined when it stays where it is, or is a box drawn `around` elements.
   */
  moveDecoration(viewId: string, index: number, at: Point): SourceUpdate | undefined;

  /**
   * An arrow drawn on the canvas between decorations, or between one and an element: `a -> b`
   * after the view's decorations. A decoration without a name is given one (`note1`). Throws when
   * neither end is a decoration, when they are the same, or when one is an arrow.
   */
  drawArrow(viewId: string, from: ArrowTarget, to: ArrowTarget): SourceUpdate;

  /**
   * An end of the arrow at `index` in the view's decorations dropped on another decoration or
   * element; the arrow is rewritten where it stands. Undefined when it stays.
   */
  reconnectArrow(
    viewId: string,
    index: number,
    end: 'source' | 'target',
    onto: ArrowTarget,
  ): SourceUpdate | undefined;

  /**
   * A relationship's bend points dragged in a `layout fixed` view: `route name via …` or `route a -> b via …`, keeping its
   * `from` and `to`. No points and no `from`/`to` remove the route.
   */
  reroute(viewId: string, id: string, points: readonly Point[]): SourceUpdate | undefined;

  /** A standalone SVG document of a view. */
  exportSvg(viewId: string): string;

  /**
   * A view as a page of a draw.io or BPMN export, in its libraries' own drawing when its notation
   * draws other elements and lines than the model's. Render the canvas's view again afterwards.
   */
  exportPage(viewId: string): ExportPage;

  connect(source: string, target: string, label?: string): SourceUpdate;

  /**
   * Moves one end of a relationship onto another element. `id` is the relationship's id
   * afterwards: a named one keeps its id, one derived from its endpoints (`a->b`) follows them.
   * Undefined when that end is already on `element`.
   */
  reconnect(
    id: string,
    end: 'source' | 'target',
    element: string,
  ): { id: string; update: SourceUpdate } | undefined;

  /** Adds an element. The view `view`, when given, draws it as `apply` with `show` has it. */
  create(
    kind: string,
    options?: { parent?: string; name?: string; shape?: string; view?: string },
  ): { id: string; update: SourceUpdate };

  /**
   * Add Provided Interface (`provided`) or Add Required Interface: a new `uml:interface` beside
   * `owner` (a port's beside the port's owner) and a `uml:provides` or `uml:requires` line from
   * `owner` to it, with `import "uml"` when the document uses no uml library yet. `id` is the
   * interface's, which view `viewId`, when given, draws as `create` has it.
   */
  addInterface(
    owner: string,
    provided: boolean,
    viewId?: string,
  ): { id: string; update: SourceUpdate };

  /**
   * A ball or a socket dropped on another in view `viewId`: the `uml:provides` and
   * `uml:requires` lines of `dropped` move to `onto`, and `dropped` goes when that takes nothing
   * else with it (see the core's Session::join_interfaces).
   */
  joinInterfaces(viewId: string, dropped: string, onto: string): SourceUpdate;

  /** Whether a line provides or requires an interface, so switchInterfaceLine takes it. */
  isInterfaceLine(id: string): boolean;

  /** Provided ⇄ Required: a `uml:provides` line becomes `uml:requires`, or back. */
  switchInterfaceLine(id: string): SourceUpdate;

  /** Deletes a selection; its decorations are view `viewId`'s. */
  remove(selection: Selection, viewId?: string): SourceUpdate | undefined;

  /**
   * Remove from This View: leaves the selected elements, and what is inside them, out of view
   * `viewId`, in its `include` and `exclude`; the model and the other views keep them. The view's
   * selected decorations are removed. Undefined when the view draws nothing of the selection.
   */
  removeFromView(viewId: string, selection: Selection): SourceUpdate | undefined;

  /** The predefined styles the view's theme offers, with `on` for `selection`. */
  styleSwatches(viewId: string, selection: Selection): StyleSwatch[];

  /**
   * A swatch clicked: gives the selection the predefined style `tag` (taking the others off), or
   * takes it off when every selected item has it. One change for the whole selection.
   */
  setStyleTag(viewId: string, selection: Selection, tag: string): SourceUpdate | undefined;

  /**
   * An inspector's edit of a relationship: `relationship`'s label, classifiers, arrow, tags, style
   * and properties (its id says which one), with `name` as its explicit id (`name = a -> b`), or
   * none for an id derived from its ends. A new name can renumber the derived ids of later lines
   * between the same elements; their routes follow. `id` is the relationship's id afterwards;
   * `update` is undefined when nothing changed.
   */
  updateRelationship(
    relationship: Relationship,
    name?: string,
  ): { id: string; update: SourceUpdate | undefined };

  /**
   * Renames an element: `to` replaces the last part of its id (`shop.web` with `store` becomes
   * `shop.store`), and its descendants, every reference to them and the ids derived from them
   * (unnamed relationships and their routes, groups inside it) follow; the text changes only where
   * the names are written. An element without a label shows its id, so its name follows too. `id`
   * is the element's id afterwards; `update` is undefined when the name stays. Throws when `to`
   * is not a name, is taken, or would change what another reference in the text names.
   */
  renameElement(id: string, to: string): { id: string; update: SourceUpdate | undefined };

  /**
   * What an inspector's edit of an element would refuse, field by field, without changing
   * anything, so the inspector can mark those fields while they are typed in: `element` with the
   * typed fields applied (its id still the one it has) and `localId` as typed in the Id field. A
   * field (`id`, `kind`, `shape`, `style` or `facts`) maps to why; `{}` when the edit applies.
   */
  elementProblems(element: Element, localId: string): FieldProblems;

  /** The same for a relationship (`name`, `style` and `facts`), with `name` as `updateRelationship` takes it. */
  relationshipProblems(relationship: Relationship, name?: string): FieldProblems;

  /**
   * What the facts of element `id`'s kind take, for an inspector's Facts field: `trigger: none,
   * message or timer; note: a text in quotes`; empty when the kind declares none.
   */
  elementFactsHint(id: string): string;

  /** The same for relationship `id`: its kind's facts, or a plain line's library's. */
  relationshipFactsHint(id: string): string;

  /**
   * A picker for each fact of element `id`'s kind that names an element (a c4 instance's `of`),
   * with the elements it offers; empty when the kind declares none.
   */
  elementFactPickers(id: string): FactPicker[];

  /**
   * `element`, an inspector's edit of an element: when its facts differ from the element's now,
   * each fact its kind declares as naming elements is marked `valueKind: 'element'` when every
   * value is an element's full id, so the text writes the shortest name that reaches each, as the
   * native apps do. `apply` writes an operation's facts as given. Throws for an element the core
   * cannot read.
   */
  markElementFacts(element: Element): Element;

  /**
   * The element whose name is written at `offset` (UTF-16, as the text editor counts), in its
   * declaration or in a reference to it (`shop` or `web` in `shop.web`); undefined elsewhere.
   */
  elementAt(offset: number): string | undefined;

  /**
   * The text pane's completion list, through the controller the native apps use, so it opens,
   * filters and closes alike everywhere. Offsets are UTF-16 in the session's text: set the
   * editor's text (setSource) before telling of a key. The person typed `inserted` ('' for a
   * deletion) and the caret is at `caret` after it.
   */
  completionTyped(inserted: string, caret: number): CompletionState;

  /** Ctrl+Space (⌥Esc on macOS): the list at `caret` whatever was typed. */
  completionInvoke(caret: number): CompletionState;

  /** The caret moved with no typing: the list closes when it left the word. */
  completionCaret(caret: number): CompletionState;

  /** Esc, an accepted item, or the editor losing the focus. */
  completionClose(): void;

  /** The list's items, read when the editor draws them. */
  completionList(): CompletionList;

  /** A free id for a new view: `view1`, `view2`, … */
  freshViewId(): string;

  /**
   * The name a line without one gets when it is given a style, as a route gives it one: from its
   * label, else its ends (`a_b`), not taken yet. Empty for no such line. For a line with no
   * name only: a named line's own name counts as taken.
   */
  lineName(id: string): string;

  /** Whether an element is a port: its kind is `port`, or built on it here or in a library. */
  isPort(id: string): boolean;

  /**
   * Whether an element can contain other elements: not a port, nor one of a kind that says it
   * can't (a person, a UML actor). False for an unknown id.
   */
  canContain(id: string): boolean;

  /**
   * Whether an element is drawn with a body apart from its header or tab, which `bodyFill` colours:
   * a frame, a swimlane, a UML container that holds others.
   */
  takesBodyFill(id: string): boolean;

  /**
   * The alias a new `import` of library `name` gets, as the native apps' Add and the unknown-kind hint
   * give it: its preferred alias (`fc` for `flowchart`, else its default), or `fc2`, `fc3`… when a
   * `import` or a declared kind has the name, or an element, a named line or a scenario has it as its
   * last name.
   */
  newLibraryAlias(name: string): string;

  /**
   * Where Add puts a new element of `kind` (drawn as a row, `er:attribute`) in view `view` while
   * `selected` is the one element selected: into `selected` when the view draws it as a table (an
   * entity), beside it (in its parent) when it is a row. A port (`port`, `uml:inputpin`) goes on
   * `selected`, or beside it when it is a port. Undefined for the view's scope.
   */
  rowParent(view: string, kind: string, selected?: string): string | undefined;

  /**
   * Annotate: adds a note, text, box or legend to view `view` where the palette puts it, appended
   * to its decorations. A note goes beside the one element `selected` holds, else with its top-left
   * corner at `at`, else in its default place; a box around the elements `selected` holds, else at
   * `at` with a size of its own; a text and a legend in their default places. Throws when the view
   * does not exist or `at` is not finite.
   */
  addDecoration(
    view: string,
    kind: 'note' | 'text' | 'box' | 'legend',
    selected: readonly string[],
    at?: { readonly x: number; readonly y: number },
  ): SourceUpdate;

  /**
   * Adds `view id { include * }` (`of scope` when given) after the other views. A text without
   * views has its implied `view default` written out first, so it stays. Throws when `id` is not
   * a name or is taken.
   */
  addView(id: string, scope?: string): SourceUpdate;

  /** A free id for a new scenario: `scenario1`, `scenario2`, … */
  freshScenarioId(): string;

  /**
   * New Sequence Diagram: adds `id = scenario { … }` at the end of the model block, its first
   * message between two elements that view `view` draws, so its lifelines show at once. The
   * document draws it in a view named `id`. Throws when `id` is not a name or is taken.
   */
  addScenario(id: string, view?: string): SourceUpdate;

  /** Removes a view; throws for the document's only view. */
  removeView(id: string): SourceUpdate;

  /** Gives a view a new id where it stands; undefined when the id stays. */
  renameView(id: string, to: string): SourceUpdate | undefined;

  /**
   * The steps panel of scenario `id`: its rows, top to bottom, and the Add menu's templates. Both
   * are empty for an id that names no scenario.
   */
  scenarioSteps(id: string): { rows: StepRow[]; templates: StepTemplate[] };

  /**
   * A steps panel's edit of row `row` (undefined for none) of scenario `id`. `insert` adds `text`
   * below the row (at the end without one); `replace` sets the row's text; `remove` takes it out
   * with its steps; `moveUp` and `moveDown` move it one line of the outline. `row` is the row to
   * select afterwards; `update` is undefined when nothing changed. Throws with the language's own
   * message when the scenario would not read back, and when the text is not one step on one line.
   */
  editSteps(
    id: string,
    edit: StepEdit,
    row: number | undefined,
    text?: string,
  ): { row: number | undefined; update: SourceUpdate | undefined };

  /**
   * A sequence view canvas's edit of scenario `id`, as `editSteps` returns it. Throws with why
   * when the line cannot go there or the scenario would not read back.
   */
  editStepsOnCanvas(
    id: string,
    gesture: StepGesture,
  ): { row: number | undefined; update: SourceUpdate | undefined };

  /** Draws library shapes again, after `addLibrary` made more libraries available. */
  refreshLibraries(): void;

  /**
   * Where the text lives (`path`, which its `import` lines are read relative to, `/` between its
   * parts) and how imported files are read: `read(path)` gives a file's text, or undefined when
   * there is none. Without `read`, they are read from the file system `setFileSystem` gave.
   * Reads the text again, and tells `libraries` listeners.
   */
  setImports(path: string, read?: (path: string) => string | undefined): void;

  /** Reads the imported files again, after one of them changed (`importedFiles`). */
  reloadImports(): void;

  /**
   * The Check Notation setting, off by default: whether the diagnostics warn about elements,
   * lines and shapes that are not of the notation their view is drawn in. `state()` has them at
   * once; no `change` event is sent.
   */
  setCheckNotation(on: boolean): void;

  dispose(): void;
}

/** A JSON-RPC message of the Language Server Protocol. */
export interface JsonRpcMessage {
  readonly jsonrpc: '2.0';
  readonly id?: number | string | null;
  readonly method?: string;
  readonly params?: unknown;
  readonly result?: unknown;
  readonly error?: { readonly code: number; readonly message: string };
}

/** What a language server tells its listeners. */
export interface LanguageServerEvents {
  /** A reply or a notification (diagnostics) for the client. */
  readonly message: JsonRpcMessage;
}

/**
 * The DiaDraw language server, without a transport: hand it client messages with `send`, and
 * deliver its `message` events to the client. Call `dispose()` when done.
 */
export interface LanguageServer {
  send(message: JsonRpcMessage | string): void;

  on<K extends keyof LanguageServerEvents>(
    type: K,
    listener: (event: LanguageServerEvents[K]) => void,
  ): Unsubscribe;
  /** Set once the client sent `exit`: 0 after `shutdown`, 1 otherwise. */
  readonly exitCode: number | undefined;
  dispose(): void;
}

/**
 * The host's file system, for libraries on disk: the `diadraw-lock.json` next to a document,
 * the library cache and draw.io's stencil sets. Paths are the host's own.
 */
export interface HostFileSystem {
  /** A file's bytes, or undefined when it cannot be read. */
  read(path: string): Uint8Array | undefined;

  /** Names in a directory; empty or undefined when it is not one. */
  list(dir: string): readonly string[] | undefined;

  join(dir: string, name: string): string;

  /** The directory holding `path`; `path` itself at the root. */
  parent(path: string): string;

  env(name: string): string | undefined;
}

/**
 * What a drag can line up with (alignment guides), built from the boxes of everything else drawn
 * as the drag starts: the canvas asks it where the dragged box snaps at each move. Call
 * `dispose()` when the drag ends.
 */
export interface GuideIndex {
  /** Where `box` snaps within `tolerance` diagram units, and the guides it then shares. */
  snap(box: Box, tolerance: number): GuideSnap;

  /** `snap` without its guides, for a drop moved again before they are drawn (see `guides`). */
  shift(box: Box, tolerance: number): Omit<GuideSnap, 'guides'>;

  /**
   * The guides `box` shares with the targets where it lands: across x when `vertical`, across y
   * when `horizontal` (for a drop moved again after `snap`, onto the grid on its other axis).
   */
  guides(box: Box, vertical: boolean, horizontal: boolean): readonly Guide[];

  dispose(): void;
}

export interface DiaDraw {
  readonly version: string;
  parse(source: string): ParseResult;

  print(model: Model): string;

  /**
   * Syntax colouring: `[from, to, tag]` runs in UTF-16 offsets, with CodeMirror's tag names
   * (`keyword`, `typeName`, `string`, …); text between runs is plain.
   */
  highlight(text: string): readonly HighlightToken[];

  /**
   * Format Document: the text reindented with `indentSize` spaces per level (1 to 8, default 2)
   * and respaced, keeping every token and comment. With `wrap` 'never' (the default) the line
   * breaks between tokens stay; with 'long' an element or a line longer than `maxWidth`
   * characters (20 to 1000, default 100) gets one property per line, and with 'always' every one
   * with two or more properties does; the others get theirs on one line. With `group` (default
   * false) the statements of each model body are put in groups: elements, then lines, then
   * scenarios, one blank line between two groups.
   */
  formatSource(
    text: string,
    options?: {
      readonly indentSize?: number;
      readonly wrap?: FormatWrap;
      readonly maxWidth?: number;
      readonly group?: boolean;
    },
  ): string;

  /** Applies an operation to source text as a minimal patch. */
  updateSource(source: string, operation: Operation): SourceUpdate;

  /** A standalone SVG document for a view, laid out and rendered by the core. */
  renderSvg(model: Model, viewId: string): string;

  /** The foldable `{` … `}` blocks of DiaDraw source, one per start line, in order. */
  foldRanges(text: string): readonly FoldRange[];

  /**
   * The web's 148 named colours a style may write (`fill aliceblue`), lower case and in name
   * order, with their values as `#rrggbb`: the list the core checks and completes.
   */
  readonly namedColors: Readonly<Record<string, string>>;

  /**
   * An editing session. With `path` (where the file is saved) and a file system from
   * `setFileSystem`, library shapes resolve like the CLI resolves them for that file.
   */
  createSession(source?: string, options?: { readonly path?: string }): Session;

  /**
   * A run of a gesture script (src/apps/shell-tests) against `shell`, one line at a time, with
   * the interpreter the native apps use. Only test builds need it.
   */
  createScriptRun(shell: ScriptShell): ScriptRun;

  /** Alignment guides for a drag, from the boxes it can line up with (see GuideIndex). */
  createGuideIndex(boxes: readonly Box[]): GuideIndex;

  /** A language server; unsaved documents resolve libraries as if they were in `cwd`. */
  createLanguageServer(options?: { readonly cwd?: string }): LanguageServer;

  /**
   * Gives the core the host's file system, so sessions and language servers read libraries on
   * disk (`drawio`: where draw.io's converted stencil sets are). `undefined` takes it back.
   */
  setFileSystem(fs: HostFileSystem | undefined, options?: { readonly drawio?: string }): void;

  /**
   * Imports Mermaid, PlantUML, Structurizr, draw.io (text or the bytes of a .drawio.png/.svg) or
   * BPMN; the format comes from the file name and the content.
   */
  importDiagram(data: string | Uint8Array, fileName: string, options?: ImportOptions): ImportResult;

  /** The index of draw.io's stencil sets (`index.json`, gunzipped), for importing with artwork. */
  loadDrawioIndex(index: unknown): void;

  /**
   * Draws draw.io's stencil sources (a set's `.xml`, or `stencils.min.js`) as SVG, for converting
   * them into `drawio-*` libraries. `colors` are the placeholders draw.io fills from the cell style.
   */
  readStencilSets(text: string, fileName: string): StencilSets;

  /** Every page as a draw.io file. */
  exportDrawio(model: Model, pages: readonly ExportPage[]): string;

  /** BPMN 2.0 XML with diagram interchange, one diagram per page. */
  exportBpmn(model: Model, pages: readonly ExportPage[]): string;

  /** Pages from views with fixed geometry, without a layout (what imported BPMN views hold). */
  bpmnFixedPages(model: Model): ExportPage[];

  /** Makes a built library (a draw.io stencil set, a user's library) available to documents. */
  addLibrary(bundle: object | string): void;

  /** The built-in libraries and the ones added with `addLibrary`. */
  libraries(): readonly LibraryInfo[];

  /** The shapes, composites and fragments of the libraries a model uses. */
  palette(model: Model): Palette;

  /** A fragment's text with its placeholders filled. */
  expandFragment(
    model: Model,
    alias: string,
    id: string,
    values?: Readonly<Record<string, string>>,
  ): string;

  /**
   * Builds a library from its manifest, reading its files with `read`. `license` says whether
   * the library could ship with DiaDraw.
   */
  buildLibrary(
    manifest: object | string,
    read: (path: string) => string | undefined,
  ): {
    readonly text?: string;
    readonly issues: readonly LibraryIssue[];
    readonly license?: {
      readonly status: 'allowed' | 'restricted' | 'disallowed' | 'unknown';
      readonly reason: string;
    };
  };
}

/** A point on the canvas, in the shell's own units (the web app's: CSS pixels on the page). */
export interface ScriptPoint {
  readonly x: number;
  readonly y: number;
}

export interface ScriptModifiers {
  readonly shift: boolean;
  /** Places a drop by its neighbours (Option on macOS, Alt elsewhere). */
  readonly snap: boolean;
  /** Adds to or takes from the selection (Command on macOS, Ctrl elsewhere). */
  readonly toggle: boolean;
}

/**
 * What the gesture scripts' interpreter asks of an app: `ScriptShell` in
 * src/canvas/include/diadraw/canvas/script.hpp, whose comments say what each call does. Points
 * are null where there is none.
 */
export interface ScriptShell {
  centerOf(element: string): ScriptPoint | null;

  labelPoint(relationship: string): ScriptPoint | null;

  /** A note, text, box or legend by its index in the view. */
  decorationPoint(index: number): ScriptPoint | null;

  handlePoint(): ScriptPoint | null;

  endPoint(end: 'source' | 'target'): ScriptPoint | null;

  /** Sequence views: where line `line` of the scenario is drawn, at a point that picks it. */
  stepPoint(line: number): ScriptPoint | null;

  /** Sequence views: on `element`'s lifeline ('' for the first) at the height of gap `gap`. */
  lifelinePoint(element: string, gap: number): ScriptPoint | null;

  /** From the top left clockwise. */
  resizePoints(): readonly ScriptPoint[];

  /** A point in diagram units, on the canvas. */
  toView(x: number, y: number): ScriptPoint;

  unitsPerPixel(): number;

  selection(): {
    readonly elements: readonly string[];
    readonly relationships: readonly string[];
    readonly groups?: readonly string[];
    readonly decorations?: readonly number[];
  };

  clearSelection(): void;

  views(): readonly string[];

  currentView(): string;

  chooseView(id: string): void;

  /** `clicks` is 2 for a double-click's second press, which no release follows. */
  press(at: ScriptPoint, clicks: number, modifiers: ScriptModifiers): void;

  dragTo(at: ScriptPoint, modifiers: ScriptModifiers): void;

  release(at: ScriptPoint, modifiers: ScriptModifiers): void;

  commitEditing(text: string): boolean;

  selectAll(): void;

  deleteSelection(): void;

  setGrid(step: number): void;

  /** View › Snap to guides, for this canvas only (scripts start with it off). */
  setGuides(on: boolean): void;

  undo(): void;

  redo(): void;

  addElement(kind: string): boolean;

  addPort(element: string): boolean;

  removeFromView(element: string): boolean;

  addInterface(element: string, provided: boolean): boolean;

  switchInterfaceLine(relationship: string): boolean;

  suggestedConnectorLabel(relationship: string): string;

  setConnector(relationship: string, label: string | null): void;

  openInside(element: string): void;

  newView(name: string): void;

  newScenario(name: string): void;

  renameView(name: string): void;

  removeView(): void;

  clearCanvas(): void;

  elementAtCaret(): string | null;

  selectedElementToRename(): string | null;

  renameElement(element: string, name: string): void;

  formatText(): void;

  setIndent(size: number): boolean;

  setWrap(choice: string): boolean;

  setGroup(group: boolean): void;

  typeLine(line: string): boolean;

  /** Types at the caret one key at a time, as a person types, so the completion list follows. */
  typeKeys(text: string): boolean;

  /** `up`, `down`, `pageup`, `pagedown`, `enter`, `tab`, `escape` or `complete` (Ctrl+Space). */
  pressTextKey(key: string): boolean;

  /** The completion list's labels as shown, and the selected one (from 0); null when closed. */
  completions(): { readonly labels: readonly string[]; readonly selected: number } | null;

  /** Both from 1. */
  placeCaret(line: number, column: number): void;

  /** `line` from 0. */
  folds(): readonly { readonly line: number; readonly folded: boolean }[];

  toggleFold(line: number): boolean;

  inspecting(): boolean;

  setInspectorField(field: string, value: string): boolean;

  typeInspectorField(field: string, value: string): boolean;

  invalidFields(): readonly { readonly field: string; readonly message: string }[];

  setStyleField(field: string, value: string): boolean;

  stepRows(): readonly { readonly depth: number; readonly text: string }[];

  /** From 0; null when none is selected. */
  selectedStep(): number | null;

  stepError(): string;

  addStep(label: string): boolean;

  selectStep(row: number): void;

  typeStep(row: number, text: string): boolean;

  pressStepButton(button: 'up' | 'down' | 'remove'): boolean;

  toggleTextPane(): void;

  togglePropertiesPanel(): void;

  textPaneShown(): boolean;

  propertiesPanelShown(): boolean;

  panelChecksAgree(): boolean;

  text(): string;

  status(): string;
}

export interface ScriptRun {
  /**
   * Performs one line of the script and logs it. What the shell throws ends the run and is
   * thrown here; the shell must not call the run back while it performs a step.
   */
  step(line: string): void;

  /** The log, ended with the text and the status. The run ends here, as it does when a step throws. */
  finish(): string;
}

/** A refusal from the core: an invalid operation, malformed input, an unknown view. */
export class DiaDrawError extends Error {
  override readonly name = 'DiaDrawError';
}

/** An arrow's end as the core's bindings take it: a decoration's index, or -1 and an element. */
function arrowTarget(target: ArrowTarget): [number, string] {
  return 'decoration' in target ? [target.decoration, ''] : [-1, target.element];
}

function decode<T>(json: string): T {
  const value = JSON.parse(json) as T | { error: string } | null;
  if (
    value !== null &&
    typeof value === 'object' &&
    'error' in value &&
    typeof value.error === 'string'
  ) {
    throw new DiaDrawError(value.error);
  }
  return value as T;
}

function wrapSession(
  create: (listener: (type: string, json: string) => void) => RawSession,
): Session {
  const events = new Emitter<SessionEvents>();
  const raw = create((type, json) => {
    if (type === 'change') {
      const { update, state } = JSON.parse(json) as {
        update: SourceUpdate | null;
        state: SessionState;
      };
      events.emit('change', update ? { update, state } : { state });
    } else if (type === 'libraries') {
      events.emit('libraries', undefined);
    }
  });
  let disposed = false;
  const live = () => {
    if (disposed) {
      throw new DiaDrawError('The session was disposed');
    }
    return raw;
  };
  return {
    on: (type, listener) => events.on(type, listener),
    get source() {
      return live().source();
    },
    setSource: (source) => live().setSource(source),
    state: () => decode<SessionState>(live().state()),
    render: (viewId) => decode<RenderedView>(live().render(viewId)),
    apply: (operation, show) =>
      decode<SourceUpdate>(
        live().apply(
          JSON.stringify(operation),
          show?.view ?? '',
          show ? JSON.stringify(show.elements) : '',
        ),
      ),
    drop: (viewId, id, box, freeform = false) =>
      decode<SourceUpdate | null>(
        live().drop(viewId, id, box.x, box.y, box.width, box.height, freeform),
      ) ?? undefined,
    reparent: (viewId, id, parent, box, freeform = true) =>
      decode<{ id: string; update: SourceUpdate } | null>(
        live().reparent(viewId, id, parent ?? '', box.x, box.y, box.width, box.height, freeform),
      ) ?? undefined,
    dropHint: (viewId, id, box, freeform = false) =>
      decode<LayoutHint | null>(
        live().dropHint(viewId, id, box.x, box.y, box.width, box.height, freeform),
      ) ?? undefined,
    resize: (viewId, id, box) =>
      decode<SourceUpdate | null>(live().resize(viewId, id, box.x, box.y, box.width, box.height)) ??
      undefined,
    fit: (viewId, ids) =>
      decode<SourceUpdate | null>(live().fit(viewId, JSON.stringify(ids))) ?? undefined,
    rotate: (viewId, id, degrees) =>
      decode<SourceUpdate | null>(live().rotate(viewId, id, degrees)) ?? undefined,
    drawAsConnectors: (viewId, id, label) =>
      decode<SourceUpdate | null>(live().drawAsConnectors(viewId, id, label)) ?? undefined,
    drawAsLine: (viewId, id) =>
      decode<SourceUpdate | null>(live().drawAsLine(viewId, id)) ?? undefined,
    connectorLabel: (viewId, id) =>
      decode<string | null>(live().connectorLabel(viewId, id)) ?? undefined,
    freeConnectorLabel: (viewId) => live().freeConnectorLabel(viewId),
    move: (viewId, ids, offset) =>
      decode<SourceUpdate | null>(live().move(viewId, JSON.stringify(ids), offset.x, offset.y)) ??
      undefined,
    moveDecoration: (viewId, index, at) =>
      decode<SourceUpdate | null>(live().moveDecoration(viewId, index, at.x, at.y)) ?? undefined,
    drawArrow: (viewId, from, to) =>
      decode<SourceUpdate>(live().drawArrow(viewId, ...arrowTarget(from), ...arrowTarget(to))),
    reconnectArrow: (viewId, index, end, onto) =>
      decode<SourceUpdate | null>(
        live().reconnectArrow(viewId, index, end, ...arrowTarget(onto)),
      ) ?? undefined,
    reroute: (viewId, id, points) =>
      decode<SourceUpdate | null>(
        live().reroute(viewId, id, JSON.stringify(points.map(({ x, y }) => ({ x, y })))),
      ) ?? undefined,
    exportSvg: (viewId) => decode<{ svg: string }>(live().exportSvg(viewId)).svg,
    exportPage: (viewId) => decode<ExportPage>(live().exportPage(viewId)),
    connect: (source, target, label) =>
      decode<SourceUpdate>(live().connect(source, target, label ?? '')),
    reconnect: (id, end, element) =>
      decode<{ id: string; update: SourceUpdate } | null>(live().reconnect(id, end, element)) ??
      undefined,
    create: (kind, options = {}) =>
      decode<{ id: string; update: SourceUpdate }>(
        live().create(
          kind,
          options.parent ?? '',
          options.name ?? '',
          options.shape ?? '',
          options.view ?? '',
        ),
      ),
    addInterface: (owner, provided, viewId) =>
      decode<{ id: string; update: SourceUpdate }>(
        live().addInterface(owner, provided, viewId ?? ''),
      ),
    joinInterfaces: (viewId, dropped, onto) =>
      decode<SourceUpdate>(live().joinInterfaces(viewId, dropped, onto)),
    isInterfaceLine: (id) => live().isInterfaceLine(id),
    switchInterfaceLine: (id) => decode<SourceUpdate>(live().switchInterfaceLine(id)),
    remove: (selection, viewId) =>
      decode<SourceUpdate | null>(live().remove(JSON.stringify(selection), viewId ?? '')) ??
      undefined,
    removeFromView: (viewId, selection) =>
      decode<SourceUpdate | null>(live().removeFromView(viewId, JSON.stringify(selection))) ??
      undefined,
    styleSwatches: (viewId, selection) =>
      decode<StyleSwatch[]>(live().styleSwatches(viewId, JSON.stringify(selection))),
    setStyleTag: (viewId, selection, tag) =>
      decode<SourceUpdate | null>(live().setStyleTag(viewId, JSON.stringify(selection), tag)) ??
      undefined,
    updateRelationship: (relationship, name) => {
      const r = decode<{ id: string; update: SourceUpdate | null }>(
        live().updateRelationship(JSON.stringify(relationship), name ?? ''),
      );
      return { id: r.id, update: r.update ?? undefined };
    },
    renameElement: (id, to) => {
      const r = decode<{ id: string; update: SourceUpdate | null }>(live().renameElement(id, to));
      return { id: r.id, update: r.update ?? undefined };
    },
    elementProblems: (element, localId) =>
      decode<FieldProblems>(live().elementProblems(JSON.stringify(element), localId)),
    relationshipProblems: (relationship, name) =>
      decode<FieldProblems>(live().relationshipProblems(JSON.stringify(relationship), name ?? '')),
    elementFactsHint: (id) => live().elementFactsHint(id),
    relationshipFactsHint: (id) => live().relationshipFactsHint(id),
    elementFactPickers: (id) => decode<FactPicker[]>(live().elementFactPickers(id)),
    markElementFacts: (element) =>
      decode<Element>(live().markElementFacts(JSON.stringify(element))),
    elementAt: (offset) => live().elementAt(offset) || undefined,
    completionTyped: (inserted, caret) =>
      decode<CompletionState>(live().completionTyped(inserted, caret)),
    completionInvoke: (caret) => decode<CompletionState>(live().completionInvoke(caret)),
    completionCaret: (caret) => decode<CompletionState>(live().completionCaret(caret)),
    completionClose: () => live().completionClose(),
    completionList: () => decode<CompletionList>(live().completionList()),
    freshViewId: () => live().freshViewId(),
    lineName: (id) => live().lineName(id),
    isPort: (id) => live().isPort(id),
    canContain: (id) => live().canContain(id),
    takesBodyFill: (id) => live().takesBodyFill(id),
    newLibraryAlias: (name) => live().newLibraryAlias(name),
    rowParent: (view, kind, selected) => live().rowParent(view, kind, selected ?? '') || undefined,
    addDecoration: (view, kind, selected, at) =>
      decode<SourceUpdate>(
        live().addDecoration(
          view,
          kind,
          JSON.stringify(selected),
          at?.x ?? 0,
          at?.y ?? 0,
          at !== undefined,
        ),
      ),
    addView: (id, scope) => decode<SourceUpdate>(live().addView(id, scope ?? '')),
    freshScenarioId: () => live().freshScenarioId(),
    addScenario: (id, view) => decode<SourceUpdate>(live().addScenario(id, view ?? '')),
    removeView: (id) => decode<SourceUpdate>(live().removeView(id)),
    renameView: (id, to) => decode<SourceUpdate | null>(live().renameView(id, to)) ?? undefined,
    scenarioSteps: (id) =>
      decode<{ rows: StepRow[]; templates: StepTemplate[] }>(live().scenarioSteps(id)),
    editSteps: (id, edit, row, text = '') => {
      const r = decode<{ row: number | null; update: SourceUpdate | null }>(
        live().editSteps(id, edit, row ?? -1, text),
      );
      return { row: r.row ?? undefined, update: r.update ?? undefined };
    },
    editStepsOnCanvas: (id, gesture) => {
      const r = decode<{ row: number | null; update: SourceUpdate | null }>(
        live().editStepsOnCanvas(id, JSON.stringify(gesture)),
      );
      return { row: r.row ?? undefined, update: r.update ?? undefined };
    },
    refreshLibraries: () => live().refreshLibraries(),
    setImports: (path, read) => live().setImports(path, read),
    reloadImports: () => live().reloadImports(),
    setCheckNotation: (on) => live().setCheckNotation(on),
    dispose: () => {
      if (!disposed) {
        raw.delete();
      }
      disposed = true;
      events.clear();
    },
  };
}

function wrapLanguageServer(raw: RawModule, cwd: string): LanguageServer {
  const events = new Emitter<LanguageServerEvents>();
  const server = new raw.LanguageServer(
    (json) => events.emit('message', JSON.parse(json) as JsonRpcMessage),
    cwd,
  );
  let disposed = false;
  return {
    send: (message) => {
      if (disposed) {
        throw new DiaDrawError('The language server was disposed');
      }
      decode(server.send(typeof message === 'string' ? message : JSON.stringify(message)));
    },
    on: (type, listener) => events.on(type, listener),
    get exitCode() {
      const code = disposed ? -1 : server.exitCode();
      return code < 0 ? undefined : code;
    },
    dispose: () => {
      if (!disposed) {
        server.delete();
      }
      disposed = true;
      events.clear();
    },
  };
}

function wrap(raw: RawModule): DiaDraw {
  return {
    version: raw.version(),
    parse: (source) => decode<ParseResult>(raw.parse(source)),
    print: (model) => {
      const text = raw.print(JSON.stringify(model));
      // print returns plain text, or `{"error": …}` JSON for a malformed model.
      if (text.startsWith('{"error":')) {
        decode(text);
      }
      return text;
    },
    highlight: (text) => decode<HighlightToken[]>(raw.highlight(text)),
    formatSource: (text, options = {}) =>
      raw.formatSource(
        text,
        options.indentSize ?? 2,
        options.wrap ?? 'never',
        options.maxWidth ?? 100,
        options.group ?? false,
      ),
    updateSource: (source, operation) =>
      decode<SourceUpdate>(raw.updateSource(source, JSON.stringify(operation))),
    renderSvg: (model, viewId) =>
      decode<{ svg: string }>(raw.renderView(JSON.stringify(model), viewId)).svg,
    foldRanges: (text) => decode<FoldRange[]>(raw.foldRanges(text)),
    namedColors: Object.freeze(decode<Record<string, string>>(raw.namedColors())),
    createSession: (source = '', options = {}) =>
      wrapSession((listener) => new raw.Session(source, options.path ?? '', listener)),
    createLanguageServer: (options = {}) => wrapLanguageServer(raw, options.cwd ?? ''),
    createGuideIndex: (boxes) => {
      const index = new raw.GuideIndex(
        JSON.stringify(boxes.flatMap((b) => [b.x, b.y, b.width, b.height])),
      );
      let disposed = false;
      const live = () => {
        if (disposed) {
          throw new DiaDrawError('The guide index was disposed');
        }
      };
      return {
        snap: (box, tolerance) => {
          live();
          return JSON.parse(
            index.snap(box.x, box.y, box.width, box.height, tolerance),
          ) as GuideSnap;
        },
        shift: (box, tolerance) => {
          live();
          return JSON.parse(index.shift(box.x, box.y, box.width, box.height, tolerance)) as Omit<
            GuideSnap,
            'guides'
          >;
        },
        guides: (box, vertical, horizontal) => {
          live();
          return JSON.parse(
            index.guides(box.x, box.y, box.width, box.height, vertical, horizontal),
          ) as Guide[];
        },
        dispose: () => {
          if (!disposed) {
            index.delete();
          }
          disposed = true;
        },
      };
    },
    createScriptRun: (shell) => {
      const run = new raw.Script(shell);
      let finished = false;
      let busy = false;
      /** Runs `call` on the run; a shell that throws ends it, and one that calls back is refused. */
      const guarded = <T>(call: () => T, last: boolean): T => {
        if (finished) {
          throw new DiaDrawError('The script run has finished');
        }
        if (busy) {
          throw new DiaDrawError('The shell called back into its script run');
        }
        busy = true;
        let ended = last;
        try {
          return call();
        } catch (error) {
          ended = true;
          throw error;
        } finally {
          busy = false;
          if (ended) {
            finished = true;
            run.delete();
          }
        }
      };
      return {
        step: (line) => guarded(() => run.step(line), false),
        finish: () => guarded(() => run.finish(), true),
      };
    },
    setFileSystem: (fs, options = {}) => raw.setFileSystem(fs, options.drawio ?? ''),

    importDiagram: (data, fileName, options = {}) =>
      decode<ImportResult>(
        raw.importDiagram(
          data,
          fileName,
          options.stencils ?? false,
          options.drawioProperties !== 'drop',
          options.resolve ? (path, from) => options.resolve!(path, from)?.slice() : undefined,
        ),
      ),
    loadDrawioIndex: (index) => {
      decode(raw.loadDrawioIndex(typeof index === 'string' ? index : JSON.stringify(index)));
    },
    readStencilSets: (text, fileName) => decode<StencilSets>(raw.readStencilSets(text, fileName)),
    exportDrawio: (model, pages) =>
      decode<{ xml: string }>(raw.exportDrawio(JSON.stringify(model), JSON.stringify(pages))).xml,
    exportBpmn: (model, pages) =>
      decode<{ xml: string }>(raw.exportBpmn(JSON.stringify(model), JSON.stringify(pages))).xml,
    bpmnFixedPages: (model) =>
      decode<{ pages: ExportPage[] }>(raw.bpmnFixedPages(JSON.stringify(model))).pages,

    addLibrary: (bundle) => {
      decode(raw.addLibrary(typeof bundle === 'string' ? bundle : JSON.stringify(bundle)));
    },
    libraries: () => decode<LibraryInfo[]>(raw.libraryList()),
    palette: (model) => decode<Palette>(raw.libraryPalette(JSON.stringify(model))),
    expandFragment: (model, alias, id, values = {}) =>
      decode<{ text: string }>(
        raw.expandFragment(JSON.stringify(model), alias, id, JSON.stringify(values)),
      ).text,
    buildLibrary: (manifest, read) =>
      decode<ReturnType<DiaDraw['buildLibrary']>>(
        raw.buildLibrary(typeof manifest === 'string' ? manifest : JSON.stringify(manifest), read),
      ),
  };
}

let loaded: Promise<DiaDraw> | undefined;

/** Loads the WebAssembly module (once; later calls share it). */
export function loadDiaDraw(options?: ModuleOptions): Promise<DiaDraw> {
  // Imported when first needed: bundlers that output CommonJS (the VS Code extension) keep the
  // Emscripten module as a separate ES module file next to its .wasm.
  loaded ??= import('./core/diadraw.mjs').then(({ default: create }) => create(options)).then(wrap);
  return loaded;
}
