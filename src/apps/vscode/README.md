# DiaDraw for VS Code

Diagrams as code in `.draw` files: syntax highlighting (also inside ` ```diadraw ` fences
in Markdown), diagnostics, outline, go to definition, hover, completion, an editable canvas, and diagram export.

## Get started

Run **DiaDraw: Get Started** for a walkthrough that opens the CI pipeline
example in an unsaved editor. Choose the **?** button in the DiaDraw sidebar
or run **DiaDraw: Help…** to find guides, the language reference, keyboard
shortcuts, extension details and feedback forms.

Right-click empty canvas space and choose **Mouse and Keyboard** for a guide
to selection, editing and connections. With no preview open the same command
opens a searchable list. **Open Keyboard Shortcuts** filters VS Code’s
shortcut editor to DiaDraw commands.

**Report a Bug…** and **Give Feedback…** open a GitHub form with the extension
version and system information. Review the details before submitting. No
diagram text or file paths are attached.

## Start a diagram

Run **DiaDraw: New Diagram** or **DiaDraw: Open Example…** from the Command Palette
or use the buttons at the top of the DiaDraw sidebar. Each opens a fresh, unsaved
document beside its canvas. Use Save to choose a location for the new .draw file.

With a preview active, **Open Example…** shows the examples grouped by notation
in the canvas. Elsewhere it opens a searchable Quick Pick. Try **Shop checkout**
to explore the Overview and Components views.

## Open a saved diagram

Run **DiaDraw: Open Diagram…** or choose the folder button in the DiaDraw
sidebar. Browse files, search **Workspace Diagrams…** by name or folder, or
open a URL. Right-click a `.draw` file in the Explorer to open it directly
beside its preview. Reopening an edited file keeps its unsaved text.

Use the Explorer to rename or delete files. A synced cloud folder works
through the file picker. There is no separate cloud account sign-in here.

## Share and open links

Run **DiaDraw: Share Link…** from the source or preview. Check the file name
before choosing **Copy Link**. Anyone with the link can read the entire current
source, including comments and unsaved edits. The link captures a snapshot.
Creating it does not upload the document. Linked files are not included.

**DiaDraw: Open Diagram from URL…** opens a new unsaved document and preview.
Share links decode locally. A direct HTTP or HTTPS file URL downloads from the
extension host without credentials. Both accept up to 8 MiB of source.

## Format source

Use **Format Document** on a DiaDraw file. Indentation follows the editor’s
tab size in spaces. In Settings, search for `diadraw.format` to configure the
current workspace or your user defaults.

- **Wrap Properties** keeps existing line breaks by default. Choose 80, 100
  or 120 characters to wrap long statements or **Always** to put multiple
  properties on separate lines.
- **Group Statements** puts elements first, then connections, then scenarios
  in each model block. It is off by default.

## Edit a diagram

Run **DiaDraw: Open Preview to the Side** to work with the source and canvas side by side,
or **DiaDraw: Open Canvas** to draw in the current editor group. **Show source** returns to
the text editor or opens it beside the diagram.

- Double-click a shape or line to edit its label. Press F2 on a shape to rename its identifier.
- Drag one or more shapes to move them. Drag a corner to resize or the round handle to rotate.
- Drag the connection handle to another shape, or to a line. Select a line to move an endpoint or, in a fixed
  layout, edit its bends. There, drag an endpoint along the border of its shape to fix it at that
  place, or into the shape to let it go.
- **Snap to guides** is on by default. Drag near a shape to align edges or centers. The
  bottom toolbar lets you toggle guides independently of the grid. A guide takes priority
  on its axis. Hold Command or Ctrl during a move to bypass both.
- A label previews the drop position. In an automatic layout, hold Option or Alt to
  preview placement relative to neighboring shapes. Press Escape to cancel the drag.
- Use the bottom toolbar for grid spacing, zoom and fit. The percentage resets zoom to 100%.
- Each canvas edit updates the open document in one undo step. Save the source file as usual.
  While the source contains errors the canvas shows diagnostics and pauses editing.

Right-click a shape to rename its identifier, edit its label, connect it to another
visible shape or line, or size it to fit. Right-click a line to edit its label, reverse it or
open Properties. Right-clicking a selected shape preserves the rest of the selection.
Right-click empty space to add or paste shapes, select all or fit the view.

## Clear a diagram

Run **DiaDraw: Clear Canvas…** from the source or preview, or right-click
empty canvas space. This clears the whole document, including other views.
DiaDraw asks first for an unsaved diagram. Use **Undo** to restore it in
one step. The file on disk stays unchanged until you save.

## Navigate between source and canvas

Move the text cursor within a declaration to highlight its shape or connection.
Right-click **Reveal on Canvas** to select it and scroll it into view. On a
view declaration the same command opens that view. If the current view filters
out a shape, choose another view first.

Canvas selections highlight the corresponding declarations in a visible editor.
Use **Reveal in Source** in the canvas context menu or **Show source** in the
toolbar to focus the source and select the declaration.

## Fix a misspelled reference

Place the cursor on an unknown element such as `stok` in a connection.
Run **Quick Fix…** or choose the light bulb. If the model contains nearby
names such as `stock`, pick one to replace just that reference. Use **Undo**
to restore the previous spelling.

## Ports, interfaces and connectors

Right-click a shape to **Add Port**. On a shape or port, **Add Provided Interface**
creates a ball and **Add Required Interface** creates a socket. Drag one onto the
other to join them. Right-click the interface line to **Switch Provided / Required**.

Choose **Draw as Connectors…** on a line to replace it with a labelled pair in
this view. Accept the suggested label or type your own. Choose **Draw as Line**
or clear the label to restore the line. Escape cancels the prompt.

These commands are also available in the Command Palette with the canvas active.

## Copy, cut and duplicate shapes

With the canvas focused, press Command on macOS or Ctrl on Windows and Linux with
**C** to copy, **X** to cut, **V** to paste or **D** to duplicate. These actions are
also available from the canvas context menu and Command Palette. Text fields keep
their normal shortcuts.

A shape brings its children, their styles and connections within the selection.
Pasting uses the destination view’s scope and chooses unused names. The shape clipboard
is shared between DiaDraw previews in the same VS Code window and leaves the system
text clipboard alone. Duplicating keeps the previous copy. Each paste, cut or
duplicate is one undoable source change.

## Add shapes

Open **DiaDraw** in the Activity Bar or run **DiaDraw: Add Shape…**. On the canvas, use
**Add Shape** or press **Shift+A**. The sidebar lists the diagram’s views and the built-in
shape libraries. Choose a library or search across all of them. Press Enter to insert the
first match, Down to browse the results or Escape to clear the search.

Shapes go into the current view’s scope. Select an ER table or one of its rows before adding
an attribute. Adding a shape and its library declaration takes one undo step. A view that lists
its elements gets the new one in its `include` line. If a view's `exclude` takes the new element
out, the extension leaves that line alone and tells you where the element was added.

Right-click shapes and choose **Remove from This View** to leave them out of the current view
only. **Delete** removes them from the file. **Group Selection** puts them in a frame with a title,
which opens for typing, and **Ungroup** takes the frame away again. **Move Up** and **Move Down**
take one shape, port or table row one place up or down in the file, and a table row can also **Move
into the Row Above** or **Move out of Its Row**.

## Edit properties

Select a shape or connection and choose **Properties** on the canvas toolbar, or run
**DiaDraw: Show Properties**. Pin the panel to keep it open when you clear the selection.

Edit labels, identifiers, tags, facts and appearance. For connections you can also edit
the roles and multiplicities at either end or reverse the connection. A container in a
layered view has its own **Direction** under **Layout**. Press Enter in a
single-line field or in a label, or leave the field, to apply a change. In a label, here and on
the canvas, Shift+Enter starts a new line. Escape cancels the current input.
Use Undo to revert a change in the source and on the canvas together.

## Edit diagram properties

Open **Properties** with nothing selected, or run **DiaDraw: Show Diagram Properties**
from the canvas. A pinned panel returns to the diagram when you clear a selection.

- Pick what the active view is of, what it shows and what it leaves out in **View**, and its
  layout, direction and spacing. For a sequence diagram, choose there whether its messages are
  numbered.
- Edit the title and description in **General**. Rename the file in VS Code’s Explorer.
- Use the **…** button beside **Theme** to pick a theme, or type a new name to create one.
  **Advanced** edits the active view’s theme and notation. Clear the override to inherit
  the document theme or use the library’s default notation.
- Edit shared style blocks in **Styles**. For a custom theme, **Advanced** also shows its
  base theme, keys and rules.
- **Canvas workspace** changes the preview background independently of the diagram.
  **Preview export** opens the export dialog with the active view selected.

## Manage views

Click the current view name above the canvas or run **DiaDraw: Switch View** to search
the diagram’s views. The picker also offers **New View**, **Rename View**, **Move View Up**,
**Move View Down** and **Remove View**, and for a view of a scenario **Remove Scenario**. Each action
is available from the Command Palette with the preview focused.

A new view starts in the same scope as the current one. Creating or renaming a view
opens it immediately. Moving a view changes the order of the `view` blocks in the text,
which is the order of the picker. Removing a view asks for confirmation and keeps at least one
view. A scenario keeps a view of its own: **Remove Scenario** removes it with its steps and all its
views. Use Undo in the source editor to reverse the change.

### Open inside a shape

Select one shape and open the view picker. **Open Inside** opens an existing view
scoped to that shape. If none exists, **New Interior View** creates one and opens it
in a single undoable edit. You can also use the layers button in the Properties header
or run either command from the Command Palette. Use the view picker to return to the
outer diagram.

## Present a diagram

Choose **Present Diagram** in the editor title bar or run **DiaDraw: Present Diagram**
from the source or preview. A read-only tab fits the current view to the editor group.
It follows changes to the source, including unsaved edits.

Use **→**, **Page Down** or **Space** to advance and **←** or **Page Up** to go
back. Navigation wraps at the ends. Press **Escape** or choose **Exit** to close
the presentation and return to your editor. The editing canvas keeps its zoom
and selection.

## Create a sequence diagram

Choose **New Sequence Diagram…** in the view picker or run **DiaDraw: New Sequence
Diagram** with the preview focused. Enter a scenario name. When the current view shows
at least two participants, DiaDraw connects them with a first message. In an empty
model, choose between a starter person and system or an empty sequence.

The preview opens the new view and its Steps panel. Undo removes the scenario and
any starter participants together.

## Edit sequence steps

Open a view of a scenario and choose **Steps** on the bottom toolbar or run
**DiaDraw: Show Sequence Steps**. Select a message or frame on the canvas to locate its
row. Focus a row to highlight it on the sequence diagram. **Scenario title**, above the steps, is the
quoted text after the word `scenario`.

- **Add…** opens a searchable list of templates. The new step goes below the selection,
  or at the end when nothing is selected.
- Edit a row and press Enter or leave the field to apply it. If the language rejects
  the change, correct the highlighted text or press Escape to restore the original.
- The arrows move steps into and out of frames. **Remove** deletes the selected row
  and any steps inside it. Each change uses the source editor’s Undo history.

## Import a diagram

Run **DiaDraw: Import Diagram…** in the Command Palette or the editor’s More Actions
menu. Choose Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN or CMMN, then
choose a file. The result opens as a new, unsaved DiaDraw document beside its
preview. Save it as a .draw file to keep it. The original file stays unchanged.

For draw.io, choose whether to keep cell ids, styles and layers as properties
for a trip back to draw.io. DiaDraw remembers this choice.

**Show Problems** opens the import report. Warnings describe dropped items,
and information entries show the importer’s notes. Locations refer to the
original file. Dismiss a report from its notification or run
**DiaDraw: Dismiss Import Reports** to clear all import reports.

## Export a diagram

Choose **Export…** in the preview or run **DiaDraw: Export Diagram…** from the Command Palette
with a `.draw` file open. The dialog starts on the active view. Select **All views** to page
through the other diagrams without changing the editor selection.

- SVG and PNG save one file per view. For multiple views, choose a folder and confirm any replacements.
- PDF, draw.io and BPMN save one document with one page per view.
- PNG and PDF use the preview at double resolution. PDF pages are images. Choose SVG for vector output.

**DiaDraw: Export View as SVG** remains available for direct SVG export.

Everything runs on the DiaDraw core compiled to WebAssembly (`@diadraw/wasm`), so the extension
has no native binaries: the language server is the core's (`dist/server.cjs` frames its messages
over stdio), and previews and exports render through a core session. Libraries resolve like the
CLI resolves them: `diadraw-lock.json` next to the file, the library cache (`$DIADRAW_CACHE` or
`~/.cache/diadraw/libraries`) and the built-in libraries; set `DIADRAW_DRAWIO` to a folder of
converted draw.io stencil sets to use those too.

## Develop

```bash
npm run build -w @diadraw/wasm   # needs Emscripten; see src/wasm
npm run build -w diadraw-vscode
```

Then open `src/apps/vscode` in VS Code and press F5 to start an Extension Development Host.

To make a `.vsix`, install `@vscode/vsce` and run `vsce package --no-dependencies` in this
folder (everything is bundled into `dist/`). Publishing needs a Marketplace publisher id.
