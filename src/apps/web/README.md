# @diadraw/web

The DiaDraw web app: Web Components on the C++ core (`@diadraw/wasm`). The desktop app
(`src/apps/desktop`, Tauri) wraps it too.

```bash
npm run dev:web         # or: npm run dev -w @diadraw/web
npx turbo run build --filter=@diadraw/web...
```

Building needs Emscripten for the core (`EMSDK` pointing at an emsdk checkout); see
`src/wasm`. `npm run build:e2e -w @diadraw/web` builds the test build into `dist-e2e`: the app
plus `script-shell.ts`, which runs the gesture scripts in the page for the end-to-end runner
(`src/apps/e2e`).

| Element            | What it does                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         |
| ------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `<dd-app>`         | The shell: the menu bar (`menus.ts`: File, Edit, View and Help menus, Share link and Export), the toolbar over the canvas (Undo, Redo, Add shape, the selection's commands, the view picker and its menu), the floating zoom control, files (with reload on change in the desktop app), examples, view picker, import, share links, SVG/PNG/draw.io/BPMN export. Owns the core `Session`.                                                                                                                                                                                                            |
| `<dd-text>`        | CodeMirror 6 with DiaDraw highlighting and the core's diagnostics. Canvas edits arrive as transactions, so one undo history covers both panes.                                                                                                                                                                                                                                                                                                                                                                                                                                                       |
| `<dd-canvas>`      | The rendered view as an editor: select, drag to move (writes `pin … at`, Alt for `pin`/`align`), connect from the handle, drag an end of a selected line to reconnect it, double-click to rename, Delete, ⌘Z / ⇧⌘Z. It reports gestures as events; the app turns them into core calls.                                                                                                                                                                                                                                                                                                               |
| `<dd-palette>`     | The toolbar's Add shape button and its pop-up: Common shapes (the built-in kinds) and each built-in library down the left, and the chosen one's kinds, shapes and fragments on the right.                                                                                                                                                                                                                                                                                                                                                                                                            |
| `<dd-inspector>`   | The selected element's or relationship's properties as fields. A committed field fires `dd-update` (an element, applied as `updateElement`) or `dd-update-relationship` (a line and its own name, for `session.updateRelationship`); only what changed is rewritten. An element's Shared styles field lists the `style` blocks that apply to it; editing it adds `addStyleRule`, `updateStyleRule` or `removeStyleRule` to the same edit.                                                                                                                                                            |
| `<dd-storage>`     | The Storage dialog: one tab each for this browser's IndexedDB (`library.ts`), Google Drive and OneDrive (`cloud.ts`, signing in through `public/oauth.html`), behind one interface (`storage.ts`): save the current diagram under a name, open, rename and delete. A diagram opened from one saves back there with ⌘S. The app also keeps the working copy in IndexedDB, so a reload or a closed tab picks up where it left off (a share link still wins). See docs/guide/cloud-storage.md for the client IDs.                                                                                       |
| `<dd-help>`        | The Help dialog that Help ▸ Mouse and keyboard opens: what the canvas does with the mouse and the keyboard, from `src/host/data/canvas-help.txt` (`canvas-help.ts`).                                                                                                                                                                                                                                                                                                                                                                                                                                 |
| `<dd-style-panel>` | With nothing selected: what the view is of, shows and leaves out (`contents`; a change fires `dd-contents-update`, see `view-contents.ts`) and how it is laid out (`layout`, `dd-layout-update`, `view-layout.ts`), the model's title and description, the document's and the view's theme, the view's notation, every style block, and the keys and style rules of the declared theme the view uses. Committing a field fires `dd-document-update`; the app turns it into `describeModel`, `setTheme`, `setNotation`, `addTheme`, `updateTheme` and style block operations (see `style-fields.ts`). |

Every gesture goes to the C++ session, which returns a minimal text patch; the text stays the
source of truth.

The elements are moving to [Lit](https://lit.dev), one at a time (see
docs/decisions/the-web-apps-elements-move-to-lit.md). The inspector's and the style panel's
controls (`controls.ts`, `chips-control.ts` with `tags-control.ts` and `selectors-control.ts`,
`properties-control.ts`) are Lit elements, and so are
`<dd-app>` (its template; the rest is plain methods), `<dd-inspector>`, `<dd-palette>`,
`<dd-style-panel>`, `<dd-steps>`, `<dd-storage>`, `<dd-help>` and `<dd-about>`. `<dd-canvas>` and
`<dd-text>` stay plain custom elements: they wrap the core's SVG and CodeMirror. A Lit element extends `LightElement` or
`LitFieldControl` (`lit-field.ts`), whose comment gives the rules. Their tests run in happy-dom
(`// @vitest-environment happy-dom` at the top of the test file).
