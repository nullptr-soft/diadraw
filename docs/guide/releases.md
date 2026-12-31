# What is new

What each version of DiaDraw added, the newest first, and what to change in a diagram that an older
version wrote.

The [web app](https://nullptr-soft.github.io/diadraw/app/) is always the newest version. The desktop
app and the command line are on
[the releases page](https://github.com/nullptr-soft/diadraw/releases), which does not have every
version. **Help ▸ About DiaDraw** shows the version that you have.

## Opening an older diagram

DiaDraw has not reached version 1.0, so its language still changes.

### What is an error now

The error shows what to write, and the rest of the diagram keeps drawing. All of these came with
0.0.27:

| Before                                           | Now                                                                                                   |
| ------------------------------------------------ | ----------------------------------------------------------------------------------------------------- |
| `use "uml"`                                      | `import "uml"`                                                                                        |
| Several statements on one line                   | [One statement to a line](../dsl/lines.md#4-one-statement-to-a-line)                                  |
| `tag "x"` under an element, not indented         | [Indented under it](../dsl/lines.md#2-a-deeper-line-continues-the-statement)                          |
| An element inside a person, a decision or a port | [Beside it](../dsl/what-can-contain-other-elements.md)                                                |
| `n = note "…"` in the model                      | [A note in the view](annotating-a-view.md)                                                            |
| A `uml` pin or entry point on its own            | [Inside its action or state](uml.md#pins-entry-points-and-exit-points)                                |
| A diagram imported from draw.io                  | Import it again, or move the looks to style blocks under [`theme drawio`](themes.md#the-drawio-theme) |

### What is drawn differently

These give no error:

| Since        | What                                   | Now                                                                                          |
| ------------ | -------------------------------------- | -------------------------------------------------------------------------------------------- |
| 0.0.20       | An element with no colour of its own   | Is grey, not indigo                                                                          |
| 0.0.27       | `exclude shop`                         | [Takes what is inside `shop`](../dsl/views-and-scenarios.md#what-is-inside-goes-too) too     |
| 0.0.27       | `size shop 600, 400` on a container    | [Makes it at least that big](resize-and-rotate.md#resizing-a-container)                      |
| 0.0.27       | A `uml` pin inside an action           | [Sits on the edge](uml.md#pins-entry-points-and-exit-points)                                 |
| After 0.0.32 | `pin shop.db at 40, 40`                | [Counts from the corner of `shop`](fixed-views.md#boxes-inside-a-container), not of the page |
| After 0.0.32 | `rotate shop 90` on a container        | [Turns it](resize-and-rotate.md#turning-a-container)                                         |
| After 0.0.32 | Attributes of an element with children | [Are drawn above the children](../dsl/compartments-and-ends.md#with-children-in-the-view)    |

## After 0.0.32

Not in a numbered version yet.

### Placing and grouping

| New                                                    | Read                                                                     |
| ------------------------------------------------------ | ------------------------------------------------------------------------ |
| Group shapes, move them in and out of a group, ungroup | [Grouping shapes](grouping.md)                                           |
| Turn a container with what it holds                    | [Turning a container](resize-and-rotate.md#turning-a-container)          |
| Put shapes in one layer, or the first or the last      | [Choosing a layer](moving.md#choosing-a-layer-from-the-menu)             |
| Move a shape up and down in the text                   | [Order in the text](moving.md#changing-the-order-in-the-text)            |
| Move a view up and down among the views                | [The order of the views](what-a-view-shows.md#the-order-of-the-views)    |
| Fix where a line meets a box                           | [Fixed ends](fixed-views.md#where-a-line-meets-its-boxes)                |
| End a line on another line                             | [Ending a line on a line](reconnecting-lines.md#ending-a-line-on-a-line) |

### Text and properties

| New                                                                | Read                                                          |
| ------------------------------------------------------------------ | ------------------------------------------------------------- |
| A tour and five tutorials in **Help ▸ Tutorials**                  | [The app's tutorials](tutorials.md)                           |
| Edit labels with several lines on the canvas and in **Properties** | [Properties](element-properties.md)                           |
| Attach a note by dropping it, and edit all of it in **Properties** | [Annotating a view](annotating-a-view.md)                     |
| Rename and remove a theme                                          | [Themes](themes.md#renaming-and-removing-a-theme)             |
| Edit a scenario's title                                            | [The scenario's title](scenario-steps.md#the-scenarios-title) |
| Remove a scenario with its views                                   | [Removing a scenario](scenario-steps.md#removing-a-scenario)  |

An edit on the canvas now keeps comments and half-typed lines in the text.

### Language, import and export

| New                                                                  | Read                                                                                  |
| -------------------------------------------------------------------- | ------------------------------------------------------------------------------------- |
| `align`, `pin … first` and `pin … last` for every element with a tag | [Hints that pick by tag](../dsl/semantics.md#hints-that-pick-by-tag)                  |
| A component's interfaces as a list in its box                        | [Interfaces as lists](../dsl/provided-and-required-interfaces.md#interfaces-as-lists) |
| Export a PDF without the browser's print dialog                      | [Exporting](exporting.md#pdf)                                                         |
| Remove the properties that an import left                            | [Import properties](import-properties.md)                                             |
| PlantUML's state diagrams in UML's notation                          | [Import and export](import-export.md#plantuml)                                        |

## 0.0.30 to 0.0.32

29 December 2026.

- **Properties** chooses [what a view shows](what-a-view-shows.md#choosing-what-it-shows).
- **Properties** sets [a line's arrow](relationship-properties.md).

## 0.0.29

29 December 2026. A box that is moved into a container is
[placed by the layout](moving.md#where-the-box-is-placed).

## 0.0.27 and 0.0.28

29 December 2026. The largest change so far. The desktop app is now
[the web app in a window of its own](install.md#the-desktop-app), on macOS, Linux and Windows, and
the older apps for each system are gone.

### The canvas and VS Code

| New                                                          | Read                                                                     |
| ------------------------------------------------------------ | ------------------------------------------------------------------------ |
| The canvas, **Add shape** and **Properties** in VS Code      | [DiaDraw in VS Code](vscode.md)                                          |
| Notes, texts, boxes and legends in **Add shape**             | [Adding one](annotating-a-view.md#adding-one)                            |
| An arrow from a note                                         | [Drawing an arrow](annotating-a-view.md#drawing-an-arrow)                |
| Set a view's layout, direction and spacing in **Properties** | [Layouts](layouts.md#setting-the-layout-from-the-canvas)                 |
| Take a shape out of one view, or add it to one               | [What a view shows](what-a-view-shows.md#removing-a-shape-from-one-view) |
| Drop a box into any box that can hold one                    | [Moving a box into a container](moving.md#moving-a-box-into-a-container) |

### The language

| New                                                   | Read                                                         |
| ----------------------------------------------------- | ------------------------------------------------------------ |
| A model in several files                              | [Models in several files](../dsl/models-in-several-files.md) |
| Colours by name, with a warning for an unknown one    | [Colours](../dsl/styles-and-themes.md#colours)               |
| `labelAt`: a line's label at its start, middle or end | [Line style keys](../dsl/line-style-keys.md)                 |
| `kindText`: hide `[Container]` under a name           | [The look of one element](element-look.md)                   |
| A theme that draws as draw.io does, for its imports   | [The draw.io theme](themes.md#the-drawio-theme)              |
| A warning for a layout hint that can't be honoured    | [Hints still apply](layouts.md#hints-still-apply)            |

## 0.0.24 to 0.0.26

24 December 2026.

- A new look for the app and its dialogs, and one **Export** dialog for one view or all of them.
- A [title and a description](element-properties.md#the-models-title-and-description) for the model.
- Lines that leave one port no longer cross each other.

## 0.0.20 to 0.0.23

23 December 2026.

| New                                               | Read                                                                      |
| ------------------------------------------------- | ------------------------------------------------------------------------- |
| A check that a view keeps to one notation         | [Checking a view's notation](notation-check.md)                           |
| Guides that line a dragged box up with the others | [Alignment guides](alignment-guides.md)                                   |
| UML interfaces as a ball and a socket             | [Joining a socket to a ball](relationships.md#joining-a-socket-to-a-ball) |
| A sequence diagram from the view menu             | [Editing a sequence diagram's steps](scenario-steps.md)                   |
| Straight lines                                    | [Line routing](line-styles.md#routing)                                    |
| Lines that share a track, drawn side by side      | [Lines on one track](../dsl/routes.md#lines-on-one-track)                 |

## 0.0.17 to 0.0.19

20 and 21 December 2026.

| New                                                           | Read                                                                |
| ------------------------------------------------------------- | ------------------------------------------------------------------- |
| The menu bar and the toolbar, in place of a ribbon            | [A tour of the app](tour.md)                                        |
| **Add shape** searches every library, and opens with Shift+A  | [Adding a shape](tour.md#adding-a-shape)                            |
| The text marks what is selected on the canvas, and back       | [One diagram, two sides](tour.md#one-diagram-two-sides)             |
| **Present** shows a diagram full screen                       | [Presenting](panels.md#presenting)                                  |
| Predefined styles that a tag applies                          | [Predefined styles](../dsl/predefined-styles.md)                    |
| Move and delete notes, texts, boxes and legends on the canvas | [Moving one](annotating-a-view.md#moving-resizing-and-removing-one) |
| A drag along a row writes an `order`                          | [Placing by the neighbours](moving.md#placing-by-the-neighbours)    |
