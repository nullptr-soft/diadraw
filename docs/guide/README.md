# DiaDraw user guide

This guide is for people drawing diagrams with DiaDraw, whether in the text editor, on the canvas
or both. It explains what the features are for and when to use them. The exact syntax lives in
the [DSL reference](../dsl/README.md); the guide links to it rather than repeating it.

## Chapters

### Getting around

- [What DiaDraw is](what-is-diadraw.md): the text and the canvas, the model and its views,
  what it draws, and when another tool fits better.
- [Installing DiaDraw](install.md): the web app, which needs no installation, the desktop app on each
  system, the command line, and what is built from the source.
- [What is new](releases.md): what each version added, and what to change in a diagram that an older
  version wrote.
- [A tour of the app](tour.md): the parts of the window, numbered in a picture, and where to find
  the things people look for first.
- [Tutorial on the canvas](canvas-tutorial.md): drawing a small online shop with the mouse, in
  six steps with a picture of each.
- [Cheat sheet](cheat-sheet.md): the part of the language that most diagrams need, on one page.
- [Finding help](help.md): the Help menu, the mouse and keyboard list and where a key is changed.
- [The app's tutorials](tutorials.md): the tour and the others in **Help ▸ Tutorials**, what each
  one teaches and what its steps accept.
- [Hiding the text and the properties](panels.md): giving the canvas the whole window, showing the
  text and the panel again, and presenting full screen.
- [Clearing the canvas](clear-canvas.md): starting the open diagram again from nothing, when the
  app asks first, and how Undo brings it back.

### Placing and arranging shapes

- [Moving boxes](moving.md): dragging a box, placing it by its neighbours, dragging it into or out
  of a container, and moving several at once.
- [Resizing and rotating](resize-and-rotate.md): making a box bigger or smaller, turning it, and
  the `size` and `rotate` lines that keeps.
- [Layouts](layouts.md): the layout algorithms, which to pick, and how hints and containers work
  with them.
- [Drawing by hand in fixed views](fixed-views.md): moving and resizing boxes and bending lines
  on the canvas, and the `pin` and `route` lines that keeps.
- [Grouping shapes](grouping.md): putting shapes in a frame with a title, how that differs from a
  container, and ungrouping.
- [The grid](grid.md): showing a grid on the canvas, and how moves, resizes and bends line up
  with it.
- [Alignment guides](alignment-guides.md): how a dragged box snaps into line with the boxes
  around it, and how to turn that off.

### Lines

- [Relationships](relationships.md): connecting elements, arrows and labels, ports and
  interfaces, and drawing a line as connectors.
- [Reconnecting lines](reconnecting-lines.md): moving a line's end to another element, a port or
  another line, and what the canvas writes.
- [Line ends and line styles](line-styles.md): arrows, diamonds, crow's foot and other ends, and
  dotted, double, curved and rounded lines.
- [A relationship's properties on the canvas](relationship-properties.md): the panel for a line,
  its ends, its kind and its name, and which names are refused.
- [Relationship ids and names](relationship-ids.md): the id every line has, when to give a line
  a name, and what reconnecting does to both.

### Views

- [What a view shows](what-a-view-shows.md): choosing what a view is of and what it shows, taking a
  shape out of one view, and the order of the views.
- [Annotating a view](annotating-a-view.md): adding notes, text, boxes and legends to one view,
  editing and attaching them, and drawing arrows from them.
- [Editing a sequence diagram's steps](scenario-steps.md): the Steps panel: adding and typing
  steps, moving them into and out of frames, removing them, the scenario's title, and removing a
  scenario with its views.
- [Checking a view's notation](notation-check.md): the check that warns about shapes and lines
  that are not of a view's notation, and how that notation is worked out.

### Properties and looks

- [Editing properties on the canvas](element-properties.md): the Properties panel for an
  element, what each field writes, and descriptions.
- [Renaming an element](renaming.md): from the Properties panel, the canvas or the text, and what
  follows the new name.
- [The look of one element](element-look.md): its shape, the controls under Appearance, the
  colour palette and the picker, and the style block they write.
- [Styles and themes on the canvas](styles-and-themes.md): style blocks for kinds, tags and
  relationships, and the predefined colours.
- [Themes on the canvas](themes.md): picking a built-in theme for the document or for one view,
  and making your own with its keys and rules.

### Working in the text

- [Completing as you type](completion.md): the list of what fits at the caret, when it opens, the
  keys it takes, and what it offers where.
- [Formatting the text](formatting.md): what Format source changes and what it leaves alone, and
  its settings.
- [Folding blocks in the text](folding.md): hiding a `model`, `view` or container block behind
  the arrow in the margin, and showing it again.
- [Removing import properties](import-properties.md): taking what an import kept for draw.io or
  Structurizr out of a diagram that will not go back there.

### Files and sharing

- [Exporting a diagram](exporting.md): the formats, the file name, and one view or all of them.
- [Google Drive and OneDrive](cloud-storage.md): opening and saving diagrams in either service,
  what DiaDraw can see there, and registering your own build.

### Kinds of diagrams

- [Examples](examples.md): the seventeen example diagrams the apps ship, what each shows, and how to
  open one.
- [C4 diagrams](c4-diagrams.md): people, systems, containers and components as one model, with a view
  for each level.
- [Drawing flowcharts on the canvas](flowcharts.md): adding symbols, changing a step's or a line's
  kind, working inside a loop, and attaching comments.
- [Sequence diagrams](sequence-diagrams.md): messages, replies, choices and loops as the steps of a
  scenario.
- [Drawing UML diagrams on the canvas](uml.md): adding UML's kinds, elements inside another and on
  its edge, compartments, and lines to an interface.
- [Drawing ER diagrams on the canvas](er-diagrams.md): adding entities, attributes and
  relationships, keys, each end's cardinality, category sets and exclusive arcs.
- [BPMN diagrams](bpmn-diagrams.md): events, tasks, gateways, pools and lanes.
- [AWS and Google Cloud diagrams](cloud-diagrams.md): services by name, with each provider's icons
  and frames.
- [Freeform diagrams](freeform-diagrams.md): boxes where you put them, with the look you give them.

### Agents, documents and code

- [Import and export](import-export.md): the tools whose files DiaDraw reads and writes, and what
  each import carries over.
- [The command line](command-line.md): checking, drawing, formatting and converting diagrams in a
  terminal, a script or CI.
- [DiaDraw in VS Code](vscode.md): the extension's commands, what it adds to the text and the
  canvas, and its settings.
- [Drawing with AI agents](agents.md): the MCP server (`diadraw mcp`) and the Claude Code
  skill, which let an agent write, check, render and fix diagrams.
- [Diagrams in Markdown](markdown.md): writing a diagram as a ` ```diadraw ` block, and drawing it
  on documentation sites or in the browser.
- [Diagrams in Confluence](confluence.md): the DiaDraw macro for Confluence Cloud, its editor, and
  publishing `.draw` files from a repository to pages.
- [DiaDraw from Python](python.md): the `diadraw` package, which checks, formats, renders and
  imports diagrams from a script.

### Reaching us

- [Reporting bugs and giving feedback](feedback.md): the two forms, what the app fills in for you,
  and what it never sends.
- [DiaDraw's code](code.md): for people who change DiaDraw or call it from a program: how it is
  built, how the text is read, and the names in the model.

<!-- repository-only -->

_This guide was written with AI. Found a mistake?
[Tell us](https://github.com/nullptr-soft/diadraw/issues/new?template=feedback.yml)._

<!-- /repository-only -->
