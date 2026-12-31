// The raw Emscripten module built from src/wasm/src/bindings.cpp and session_bindings.cpp.
// Structured values cross as JSON strings; src/index.ts wraps them in typed calls. Not part of the
// public API.

export interface RawSession {
  source(): string;

  setSource(source: string): void;

  state(): string;

  render(viewId: string): string;

  /** `shownJson` is a list of element ids for view `viewId` to draw, or "" for none. */
  apply(operationJson: string, viewId: string, shownJson: string): string;

  drop(
    viewId: string,
    id: string,
    x: number,
    y: number,
    width: number,
    height: number,
    freeform: boolean,
  ): string;

  /** `parent`: `''` for the top level. */
  reparent(
    viewId: string,
    id: string,
    parent: string,
    x: number,
    y: number,
    width: number,
    height: number,
    freeform: boolean,
  ): string;

  /** `group`: `''` for no group. */
  regroup(
    viewId: string,
    id: string,
    group: string,
    x: number,
    y: number,
    width: number,
    height: number,
    freeform: boolean,
  ): string;

  reorders(viewId: string, id: string): string;

  reorder(viewId: string, id: string, way: string): string;

  dropHint(
    viewId: string,
    id: string,
    x: number,
    y: number,
    width: number,
    height: number,
    freeform: boolean,
  ): string;

  resize(viewId: string, id: string, x: number, y: number, width: number, height: number): string;

  /** `idsJson`: `["id", …]`. */
  fit(viewId: string, idsJson: string): string;

  /** `tag` is empty for the elements themselves: a source update or `null`. */
  layer(viewId: string, command: string, idsJson: string, tag: string): string;

  /** `[{ "command", "tag"?, "on", "problem"? }]`. */
  layerChoices(viewId: string, idsJson: string): string;

  rotate(viewId: string, id: string, degrees: number): string;

  drawAsConnectors(viewId: string, id: string, label: string): string;

  drawAsLine(viewId: string, id: string): string;

  connectorLabel(viewId: string, id: string): string;

  freeConnectorLabel(viewId: string): string;

  /** `idsJson`: `["id", …]`. */
  move(viewId: string, idsJson: string, dx: number, dy: number): string;

  moveDecoration(viewId: string, index: number, x: number, y: number): string;

  resizeDecoration(
    viewId: string,
    index: number,
    x: number,
    y: number,
    width: number,
    height: number,
  ): string;

  fitDecoration(viewId: string, index: number): string;

  attachDecoration(viewId: string, index: number, element: string, side: string): string;

  drawArrow(
    viewId: string,
    fromIndex: number,
    fromElement: string,
    toIndex: number,
    toElement: string,
  ): string;

  reconnectArrow(
    viewId: string,
    index: number,
    end: string,
    ontoIndex: number,
    ontoElement: string,
  ): string;

  /** `pointsJson`: `[{ "x": …, "y": … }, …]`. */
  reroute(viewId: string, id: string, pointsJson: string): string;

  fixEnd(viewId: string, id: string, end: string, fixed: boolean, x: number, y: number): string;

  exportSvg(viewId: string): string;

  exportPage(viewId: string): string;

  connect(source: string, target: string, toLine: boolean, label: string): string;

  reconnect(id: string, end: string, target: string, toLine: boolean): string;

  create(kind: string, parent: string, name: string, shape: string, viewId: string): string;

  addInterface(owner: string, provided: boolean, viewId: string): string;

  isInterfaceLine(id: string): boolean;

  joinInterfaces(viewId: string, dropped: string, onto: string): string;

  switchInterfaceLine(id: string): string;

  remove(selectionJson: string, viewId: string): string;

  /** `selectionJson` as for `remove`. */
  removeFromView(viewId: string, selectionJson: string): string;

  /** `selectionJson` as for `remove`: `{ "id", "update" }`. */
  group(viewId: string, selectionJson: string, name: string): string;

  /** `selectionJson` as for `remove`. */
  ungroup(selectionJson: string): string;

  renameGroup(id: string, name: string): string;

  /** `selectionJson` as for `remove`: `[{ "tag", "fill", "stroke", "text", "on" }, …]`. */
  styleSwatches(viewId: string, selectionJson: string): string;

  setStyleTag(viewId: string, selectionJson: string, tag: string): string;

  updateRelationship(relationshipJson: string, name: string): string;

  renameElement(id: string, to: string): string;

  elementProblems(elementJson: string, localId: string): string;

  relationshipProblems(relationshipJson: string, name: string): string;

  decorationNameProblem(view: string, index: number, name: string): string;

  elementFactsHint(id: string): string;

  relationshipFactsHint(id: string): string;

  elementFactPickers(id: string): string;

  markElementFacts(elementJson: string): string;

  elementAt(offset: number): string;

  declaredAt(offset: number): string;

  sourceMap(): string;

  completionTyped(inserted: string, caret: number): string;

  completionInvoke(caret: number): string;

  completionCaret(caret: number): string;

  completionClose(): void;

  completionList(): string;

  freshViewId(): string;

  lineName(id: string): string;

  isPort(id: string): boolean;

  canContain(id: string): boolean;

  takesBodyFill(id: string): boolean;

  newLibraryAlias(name: string): string;

  rowParent(view: string, kind: string, selected: string): string;

  addDecoration(
    view: string,
    kind: string,
    selected: string,
    x: number,
    y: number,
    hasAt: boolean,
  ): string;

  addView(id: string, scope: string): string;

  freshScenarioId(): string;

  addScenario(id: string, view: string): string;

  removeView(id: string): string;

  moveView(id: string, past: string): string;

  setScenarioTitle(id: string, title: string): string;

  removeScenario(id: string): string;

  renameView(id: string, to: string): string;

  scenarioSteps(id: string): string;

  editSteps(id: string, edit: string, row: number, text: string): string;

  editStepsOnCanvas(id: string, gestureJson: string): string;

  refreshLibraries(): void;

  setImports(path: string, read: ((path: string) => string | undefined) | undefined): void;

  reloadImports(): void;

  setCheckNotation(on: boolean): void;

  delete(): void;
}

export interface RawLanguageServer {
  send(messageJson: string): string;

  exitCode(): number;

  delete(): void;
}

/** Alignment guides for a drag (bindings.cpp's GuideIndex). */
export interface RawGuideIndex {
  snap(x: number, y: number, width: number, height: number, tolerance: number): string;

  shift(x: number, y: number, width: number, height: number, tolerance: number): string;

  guides(
    x: number,
    y: number,
    width: number,
    height: number,
    vertical: boolean,
    horizontal: boolean,
  ): string;

  delete(): void;
}

/** A PDF being written (bindings.cpp's PdfDocument). */
export interface RawPdfDocument {
  open(inter: Uint8Array): string;

  addPage(svg: string): string;

  pictureCount(): number;

  picture(index: number): string;

  setPicture(index: number, width: number, height: number, rgba: Uint8ClampedArray): string;

  /** The bytes, or `{"error": …}` JSON. */
  file(): Uint8Array<ArrayBuffer> | string;

  delete(): void;
}

export interface RawScript {
  step(line: string): void;

  finish(): string;

  delete(): void;
}

/** What `setFileSystem` reads libraries on disk through. */
export interface RawFileSystem {
  read(path: string): Uint8Array | string | undefined;

  list(dir: string): readonly string[] | undefined;

  join(dir: string, name: string): string;

  parent(path: string): string;

  env(name: string): string | undefined;
}

export interface RawModule {
  version(): string;

  parse(source: string): string;

  print(modelJson: string): string;

  updateSource(source: string, operationJson: string): string;

  renderView(modelJson: string, viewId: string): string;

  importDiagram(
    data: string | Uint8Array,
    fileName: string,
    stencils: boolean,
    keepDrawioProperties: boolean,
    resolve:
      | ((path: string, from: string | undefined) => { path: string; text: string }[] | undefined)
      | undefined,
  ): string;

  loadDrawioIndex(indexJson: string): string;

  readStencilSets(text: string, file: string): string;

  highlight(text: string): string;

  formatSource(
    text: string,
    indentSize: number,
    wrap: string,
    maxWidth: number,
    group: boolean,
  ): string;

  removeImportProperties(text: string): string;

  exportDrawio(modelJson: string, pagesJson: string): string;

  exportBpmn(modelJson: string, pagesJson: string): string;

  bpmnFixedPages(modelJson: string): string;

  foldRanges(text: string): string;

  namedColors(): string;

  addLibrary(bundleJson: string): string;

  libraryList(): string;

  libraryPalette(modelJson: string): string;

  expandFragment(modelJson: string, alias: string, id: string, valuesJson: string): string;

  buildLibrary(manifestJson: string, read: (path: string) => string | undefined): string;

  setFileSystem(fs: RawFileSystem | undefined, drawioDir: string): void;
  Session: new (
    source: string,
    path: string,
    listener: ((type: string, json: string) => void) | undefined,
  ) => RawSession;
  LanguageServer: new (
    listener: (messageJson: string) => void,
    fallbackDir: string,
  ) => RawLanguageServer;
  /** A gesture script's run against a shell (`ScriptShell` in src/index.ts), from script.cpp. */
  Script: new (
    shell: object,
  ) => RawScript;
  /** Built from the boxes a drag can line up with: `[x, y, width, height, …]` as JSON. */
  GuideIndex: new (
    boxesJson: string,
  ) => RawGuideIndex;
  PdfDocument: new () => RawPdfDocument;
}

export interface ModuleOptions {
  /** Where the `.wasm` file is, when the bundler cannot tell (`locateFile` in Emscripten terms). */
  locateFile?: (path: string, prefix: string) => string;
  /** The compiled module itself, when the host loads it. */
  wasmBinary?: ArrayBuffer | Uint8Array;
}

declare function createDiaDraw(options?: ModuleOptions): Promise<RawModule>;

export default createDiaDraw;
