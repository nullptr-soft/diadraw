# DiaDraw user guide

This guide is for people drawing diagrams with DiaDraw, whether in the text editor, on the canvas
or both. It explains what the features are for and when to use them. The exact syntax lives in
the [DSL reference](../dsl/README.md); the guide links to it rather than repeating it.

## Chapters

- [Finding help](help.md): the Help menus, the concepts, the tutorial, the
  reference and the mouse and keyboard list they open.
- [Examples](examples.md): the example diagrams every app ships (C4, flowcharts, UML class,
  sequence, activity, state, use case and component diagrams, and BPMN), and how they are drawn.
- [Relationships](relationships.md): connecting elements, arrows and labels, ports,
  reconnecting a line on the canvas, and when to give a relationship a name.
- [Line ends and line styles](line-styles.md): arrows, diamonds, crow's foot and other ends,
  dotted, double, curved and rounded lines, and picking them in the app or the text.
- [Drawing flowcharts on the canvas](flowcharts.md): adding the flowchart library's symbols
  from Add, working on what a loop or a predefined process holds with Open Inside, and
  attaching comments.
- [Drawing UML diagrams on the canvas](uml.md): adding the uml library's kinds from Add, by
  section, and where to edit their kinds and compartments.
- [Drawing ER diagrams on the canvas](er-diagrams.md): adding the er library's entities,
  attributes and relationships from Add, attributes that go into the selected entity, the line
  kind a line drawn between two ER elements takes, and picking each end's cardinality.
- [What a view shows](what-a-view-shows.md): choosing what a view is of and what it shows, how a
  shape you add joins the view you are looking at, and removing a shape from one view while the
  file and the other views keep it.
- [Annotating a view](annotating-a-view.md): adding a note, a line of text, a box or a legend
  to a view from Add shape's Annotate group, where each goes, and editing its text and look in
  that view only.
- [Layouts](layouts.md): the layout algorithms (`layered`, `tree`, `grid`, `radial`, `force`,
  `fixed`, `sequence`), which to pick, and how hints and containers work with them.
- [Editing a sequence diagram's steps](scenario-steps.md): the Steps panel of a scenario's view,
  adding every kind of step, typing in a row, moving steps into and out of frames, and removing
  them.
- [Editing properties on the canvas](element-properties.md): the inspector for elements and
  relationships, what each field writes, naming a line, and how the change lands in your text.
- [Styles and themes on the canvas](styles-and-themes.md): style blocks for kinds, tags and
  relationships, picking and making themes, and how those edits land in your text.
- [Moving boxes](moving.md): dragging a box to where you want it in any view, the `pin … at`
  line that keeps, Option-drag to place it by its neighbours instead, dragging it into or out of
  a container, and selecting several boxes to move or delete them together.
- [Resizing and rotating](resize-and-rotate.md): making a box bigger or smaller and turning it,
  in any view, and the `size` and `rotate` lines that keeps.
- [The grid](grid.md): showing a grid on the canvas, and how moves, resizes and bends line up
  with it while it shows.
- [Alignment guides](alignment-guides.md): how a dragged box snaps into line with the boxes
  around it, the lines that show it, and how to turn them off.
- [Formatting the text](formatting.md): Format Document in every app, what it changes and what
  it leaves alone, and its settings: indent size, Wrap Properties and Group Statements.
- [Checking a view's notation](notation-check.md): Check Notation in every app, in VS Code and
  on the command line, which warns about elements, lines and shapes that are not of the notation
  their view is drawn in.
- [Clearing the canvas](clear-canvas.md): starting the open diagram again from nothing, and how
  Undo brings it back.
- [Hiding the text and the properties](panels.md): giving the canvas the whole window by
  hiding the text pane, the properties panel or both, and showing them again; presenting a
  diagram full screen, and where the web app puts the diagram on the canvas.
- [Completing as you type](completion.md): the list of what fits at the caret in the text pane
  of every app and in VS Code, when it opens, the keys it takes, and what it offers where.
- [Folding blocks in the text](folding.md): hiding a `model`, `view` or container block behind
  the triangle in the text pane's margin, and showing it again.
- [Drawing by hand in fixed views](fixed-views.md): moving and resizing boxes and bending lines
  on the canvas, and the `pin` and `route` lines that keeps.
- [Drawing with AI agents](agents.md): the MCP server (`diadraw mcp`) and the Claude Code
  skill, which let an agent such as Claude Code write, check, render and fix diagrams.
- [Diagrams in Markdown](markdown.md): writing a diagram as a ` ```diadraw ` block in a Markdown
  page, and drawing it on documentation sites (remark, markdown-it) or in the browser
  (`diadraw.js`).
- [Diagrams in Confluence](confluence.md): the DiaDraw diagram macro for Confluence Cloud, its
  editor, themes, importing Mermaid and PlantUML, saving diagrams as pictures, and publishing `.draw` files
  from a repository to pages.
- [Google Drive and OneDrive](cloud-storage.md): opening and saving diagrams in either service
  from every app, the web app's Storage dialog, what DiaDraw can see there, and how to register
  a build of DiaDraw with Google and Microsoft.
- [DiaDraw from Python](python.md): the `diadraw` package, which checks, formats, renders and
  imports diagrams from a Python script with the same core as the apps.
- [Reporting bugs and giving feedback](feedback.md): Report a Bug and Give Feedback in each
  app, what they fill in for you, and what they never send.

More chapters will follow as the guide grows: models and views, sequence diagrams, libraries, and importing from other tools.
