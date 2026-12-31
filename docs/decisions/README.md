# Design decisions

Small decisions made while building, with the reason. Anything here can be revisited; the entry
says what it would take.

Each decision is its own file in this folder, named after its title (`a-kinds-name-is-not-an-id.md`
for "A kind's name is not an id"), so that pull requests that each record a decision do not
conflict. To add one, write the file and link it below under its topic, in alphabetical order by
file name. `npm run lint` checks that every file here is listed and every link resolves.

The milestones of the TypeScript implementation were written for it; the packages they name
(`@diadraw/core`, `dsl`, `layout`, `render`, `import`, `library`, `markdown`, `language-server`)
have since been removed, and the C++ core carries the same decisions (see
[src/README.md](../../src/README.md)).

## Milestones of the TypeScript implementation

- [M0 · Foundations](m0-foundations.md)
- [M1 · Text to diagram](m1-text-to-diagram.md)
- [M2 · WYSIWYG and round-trip](m2-wysiwyg-and-round-trip.md)
- [M3 · Desktop and integrations](m3-desktop-and-integrations.md)
- [M4 · Layout](m4-layout.md)

## Core, bindings and build

- [Node.js bindings](nodejs-bindings.md)
- [One C++ core everywhere](one-c-core-everywhere.md)
- [Rust bindings](rust-bindings.md)
- [Releases are built in the public repository](releases-are-built-in-the-public-repository.md)
- [Undo applies the operations again](undo-applies-the-operations-again.md)
- [Values in rendered SVG and the pages' script policy](values-in-rendered-svg-and-the-pages-script-policy.md)

## Language

- [A boundary shows its shape in miniature](a-boundary-shows-its-shape-in-miniature.md)
- [A clause written twice warns, and the last valid one wins](a-clause-written-twice-warns-and-the-last-valid-one-wins.md)
- [A colour is hex or a web colour name](a-colour-is-hex-or-a-web-colour-name.md)
- [A database and a queue are kinds](a-database-and-a-queue-are-kinds.md)
- [A default is not written](a-default-is-not-written.md)
- [A decoration keeps its size wherever it goes](a-decoration-keeps-its-size-wherever-it-goes.md)
- [A decoration's look is a block](a-decorations-look-is-a-block.md)
- [A kind says whether its elements can contain others](a-kind-says-whether-its-elements-can-contain-others.md)
- [A kind's name is not an id](a-kinds-name-is-not-an-id.md)
- [A library's name takes a colon](a-librarys-name-takes-a-colon.md)
- [A line can be named where an element is](a-line-can-be-named-where-an-element-is.md)
- [A line says what it means at each end](a-line-says-what-it-means-at-each-end.md)
- [A model has a title and a description](a-model-has-a-title-and-a-description.md)
- [A note is no element's kind](a-note-is-no-elements-kind.md)
- [A port is a child of kind `port`](a-port-is-a-child-of-kind-port.md)
- [A reference can start at the top level](a-reference-can-start-at-the-top-level.md)
- [A relationship kind's rule starts with `relationship`](a-relationship-kinds-rule-starts-with-relationship.md)
- [A removed kind gives way to the one it is built on](a-removed-kind-gives-way-to-the-one-it-is-built-on.md)
- [A removed theme gives way to the one it extends](a-removed-theme-gives-way-to-the-one-it-extends.md)
- [A renamed word's old spelling is an error](a-renamed-words-old-spelling-is-an-error.md)
- [A route names its line](a-route-names-its-line.md)
- [A scenario can be drawn on the boxes](a-scenario-can-be-drawn-on-the-boxes.md)
- [A theme's body is style rules](a-themes-body-is-style-rules.md)
- [A UML container's body takes `bodyFill`](a-uml-containers-body-takes-bodyfill.md)
- [A view picks a library's notation](a-view-picks-a-librarys-notation.md)
- [A view's legend is made from what it draws](a-views-legend-is-made-from-what-it-draws.md)
- [An arrow joins a decoration in its view](an-arrow-joins-a-decoration-in-its-view.md)
- [A component lists its interfaces as text too](a-component-lists-its-interfaces-as-text-too.md)
- [A component lists its interfaces from its lines](a-component-lists-its-interfaces-from-its-lines.md)
- [An element with children shows its compartments above them](an-element-with-children-shows-its-compartments-above-them.md)
- [An import brings in another file's model](an-import-brings-in-another-files-model.md)
- [An import stays while the text needs it](an-import-stays-while-the-text-needs-it.md)
- [An instance's lines are drawn, not written](an-instances-lines-are-drawn-not-written.md)
- [An interface is one ball-and-socket symbol](an-interface-is-one-ball-and-socket-symbol.md)
- [Belonging to a group is `in`, and a swimlane group is a lane](belonging-to-a-group-is-in-and-a-swimlane-group-is-a-lane.md)
- [Connectors are drawn by the view](connectors-are-drawn-by-the-view.md)
- [DSL consistency fixes that break no file](dsl-consistency-fixes-that-break-no-file.md)
- [Element kinds from libraries](element-kinds-from-libraries.md)
- [Excluding a container takes what is inside it](excluding-a-container-takes-what-is-inside-it.md)
- [`include` picks a scenario view's lifelines, `order` orders them](include-picks-a-scenario-views-lifelines-order-orders-them.md)
- [Kinds carry the rest of their notation](kinds-carry-the-rest-of-their-notation.md)
- [Kinds carry their notation](kinds-carry-their-notation.md)
- [Looks live in style rules](looks-live-in-style-rules.md)
- [Members and references are language](members-and-references-are-language.md)
- [`name "text"` is a fact or a compartment's line by the kind](name-text-is-a-fact-or-a-compartments-line-by-the-kind.md)
- [One classifier for tech and the stereotype](one-classifier-for-tech-and-the-stereotype.md)
- [One of parallel lines is named, not numbered](one-of-parallel-lines-is-named-not-numbered.md)
- [Predefined styles are a theme's tag rules](predefined-styles-are-a-themes-tag-rules.md)
- [Relationships have kinds](relationships-have-kinds.md)
- [Sequence view type](sequence-view-type.md)
- [Small consistency fixes](small-consistency-fixes.md)
- [Style rules can say everything](style-rules-can-say-everything.md)
- [Styles and themes](styles-and-themes.md)
- [The language is line-oriented](the-language-is-line-oriented.md)
- [Two stars bring in a view's neighbours](two-stars-bring-in-a-views-neighbours.md)
- [Where a label goes is `labelAt`](where-a-label-goes-is-labelat.md)

## Libraries and notations

- [A BPMN lane lists its flow nodes; it does not own them](a-bpmn-lane-lists-its-flow-nodes-it-does-not-own-them.md)
- [A category set and an exclusive arc are shapes drawn from the lines `in` them](a-category-set-and-an-exclusive-arc-are-shapes-drawn-from-the-lines-in-them.md)
- [A flowchart's loop and predefined process own their children](a-flowcharts-loop-and-predefined-process-own-their-children.md)
- [A document's kind gives its compartments options](a-documents-kind-gives-its-compartments-options.md)
- [A kind can draw its label under the name](a-kind-can-draw-its-label-under-the-name.md)
- [A notation may draw the model's elements in other places](a-notation-may-draw-the-models-elements-in-other-places.md)
- [draw.io stencils are not shipped](drawio-stencils-are-not-shipped.md)
- [draw.io stencils as built-in libraries](drawio-stencils-as-built-in-libraries.md)
- [ER entities are tables of their attributes](er-entities-are-tables-of-their-attributes.md)
- [Kinds declare their compartments](kinds-declare-their-compartments.md)
- [Libraries](libraries.md)
- [Library kinds declare facts](library-kinds-declare-facts.md)
- [One BPMN kind per BPMN element, its markers as facts](one-bpmn-kind-per-bpmn-element-its-markers-as-facts.md)
- [The aws library ships AWS's icons](the-aws-library.md)
- [The c4 library's kinds](the-c4-librarys-kinds.md)
- [The flowchart library](the-flowchart-library.md)
- [The gcp library ships Google's icons](the-gcp-library.md)
- [The notation check is inferred, and on request](the-notation-check-is-inferred-and-on-request.md)
- [The uml library covers UML's notation](the-uml-library-covers-umls-notation.md)
- [UML and BPMN kinds are their libraries'](uml-and-bpmn-kinds-are-their-libraries.md)

## Import and export

- [A draw.io ER page is imported in its notation](a-drawio-er-page-is-imported-in-its-notation.md)
- [A draw.io import is drawn with the drawio theme](a-drawio-import-is-drawn-with-the-drawio-theme.md)
- [A draw.io flowchart imports as the flowchart library's kinds](a-drawio-flowchart-imports-as-the-flowchart-librarys-kinds.md)
- [A PDF is written by the core, with pictures from the app](a-pdf-is-written-by-the-core-with-pictures-from-the-app.md)
- [BPMN import and export](bpmn-import-and-export.md)
- [DMN and CMMN import](dmn-and-cmmn-import.md)
- [draw.io import and export](drawio-import-and-export.md)
- [draw.io's AWS shapes are read as the aws kinds](drawios-aws-shapes-are-read-as-the-aws-kinds.md)
- [draw.io's C4 palette is read as the C4 kinds](drawios-c4-palette-is-read-as-the-c4-kinds.md)
- [draw.io's Entity Relation palette is read as the er library](drawios-entity-relation-palette-is-read-as-the-er-library.md)
- [draw.io's Google Cloud shapes are read as the gcp kinds](drawios-google-cloud-shapes-are-read-as-the-gcp-kinds.md)
- [Import brings in libraries and files](import-brings-in-libraries-and-files.md)
- [Imported draw.io kanban boards, labels and fixed ends](imported-drawio-kanban-boards-labels-and-fixed-ends.md)
- [Imported notes are the view's notes](imported-notes-are-the-views-notes.md)
- [Mermaid import](mermaid-import.md)
- [PlantUML import](plantuml-import.md)
- [PlantUML's and Structurizr's AWS icons are the aws kinds](plantumls-and-structurizrs-aws-icons-are-the-aws-kinds.md)
- [PlantUML's and Structurizr's Google Cloud icons are the gcp kinds](plantumls-and-structurizrs-google-cloud-icons-are-the-gcp-kinds.md)
- [Structurizr import](structurizr-import.md)

## Layout and editing on the canvas

- [A box moved into a container is placed by the layout](a-box-moved-into-a-container-is-placed-by-the-layout.md)
- [A container can flow its own way](a-container-can-flow-its-own-way.md)
- [A decoration dropped on an element is attached](a-decoration-dropped-on-an-element-is-attached.md)
- [A drag along a layer writes `order`](a-drag-along-a-layer-writes-order.md)
- [A dragged decoration is pinned at a point](a-dragged-decoration-is-pinned-at-a-point.md)
- [A gesture leaves no hint unmet](a-gesture-leaves-no-hint-unmet.md)
- [A group is written where its first shape is](a-group-is-written-where-its-first-shape-is.md)
- [A line can run straight with square ends](a-line-can-run-straight-with-square-ends.md)
- [A nested pin counts from its container](a-nested-pin-counts-from-its-container.md)
- [A scenario goes with its views](a-scenario-goes-with-its-views.md)
- [A shape dragged off its group's frame leaves the group](a-shape-dragged-off-its-groups-frame-leaves-the-group.md)
- [A view moves past another in the text](a-view-moves-past-another-in-the-text.md)
- [Laying a view out again keeps its layers](laying-a-view-out-again-keeps-its-layers.md)
- [Layers are steered by `align` and `pin`, not numbered](layers-are-steered-by-align-and-pin-not-numbered.md)
- [Lines on one track are drawn side by side](lines-on-one-track-are-drawn-side-by-side.md)
- [More layout algorithms](more-layout-algorithms.md)
- [Move Up and Move Down change the order in the text](move-up-and-down-change-the-order-in-the-text.md)
- [Resizing and bend points in fixed views](resizing-and-bend-points-in-fixed-views.md)
- [Selecting and moving several elements](selecting-and-moving-several-elements.md)
- [Size and rotation in every view](size-and-rotation-in-every-view.md)
- [The canvas edits what a view shows](the-canvas-edits-what-a-view-shows.md)
- [Text is measured in Inter, which every app ships](text-is-measured-in-inter-which-every-app-ships.md)

## Apps

- [An element fact is picked from the elements](an-element-fact-is-picked-from-the-elements.md)
- [An example on the website shows its text and its diagram](an-example-on-the-website-shows-its-text-and-its-diagram.md)
- [AWS editor controls](aws-editor-controls.md)
- [C4 editor controls](c4-editor-controls.md)
- [draw.io editor for Confluence](drawio-editor-for-confluence.md)
- [ER editor controls](er-editor-controls.md)
- [Flowchart editor controls](flowchart-editor-controls.md)
- [Google Cloud editor controls](google-cloud-editor-controls.md)
- [Google Drive and OneDrive](google-drive-and-onedrive.md)
- [Menus and commands are described once](menus-and-commands-are-described-once.md)
- [One completion engine for every editor](one-completion-engine-for-every-editor.md)
- [The canvas edits a sequence by its printed lines](the-canvas-edits-a-sequence-by-its-printed-lines.md)
- [The desktop app is the web app in Tauri](the-desktop-app-is-the-web-app-in-tauri.md)
- [The guide's pictures of the app are taken by a script](the-guides-pictures-of-the-app-are-taken-by-a-script.md)
- [The plugin's skill is the website's page for agents](the-plugins-skill-is-the-websites-page-for-agents.md)
- [The Steps panel edits a scenario line by line](the-steps-panel-edits-a-scenario-line-by-line.md)
- [The web app's elements move to Lit](the-web-apps-elements-move-to-lit.md)
- [The website has a Markdown copy of every page](the-website-has-a-markdown-copy-of-every-page.md)
- [The website has eight sections](the-website-has-eight-sections.md)
- [UML editor controls](uml-editor-controls.md)
- [Website and GitHub Pages](website-and-github-pages.md)

## Testing

- [End-to-end tests drive every app as a person does](end-to-end-tests-drive-every-app-as-a-person-does.md)
