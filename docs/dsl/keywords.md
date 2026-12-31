# Keywords

Every word the DSL gives a meaning, what it does, and the chapter that explains it. The rest of a
document is names: the ids you choose, and the names the DSL and its libraries define, such as
kinds (`container`, `port`, `uml:class`), layout algorithms, style keys and their values, and
themes. Besides those come strings in quotes and numbers.

Keywords are contextual: a word is a keyword where the grammar expects one, and an ordinary name
elsewhere, so `layout = container "Layout"` is fine (see
[Contextual keywords](syntax.md#contextual-keywords)).

In a list of names every word is a name, but for the word that ends the list, and for `tag` where
the list picks elements (`include`, `exclude`, `align`, and `pin … first` or `last`): see [What ends with its line](line-ends.md).

## Top-level statements

Each starts a statement at the top level, unless its row says where it goes.

| Keyword       | What it does                                                                                                                                                                                     |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `import`      | brings in [a library](library-element-kinds.md) (`import "uml"`) or [another `.draw` file](models-in-several-files.md) (`import "people.draw"`)                                                  |
| `as`          | in `import`: the [alias a library's kinds are written with](library-element-kinds.md) (`import "flowchart" as fc`, then `fc:decision`)                                                           |
| `model`       | the block that declares elements, lines, groups and scenarios; may take a title and `description` ([Semantics](semantics.md))                                                                    |
| `view`        | [a picture of the model](views-and-scenarios.md#views-and-selectors): what it includes, its layout and its hints                                                                                 |
| `style`       | [a block of look keys](styles-and-themes.md) for the elements or lines its selector picks; also in a theme's block                                                                               |
| `theme`       | picks a theme (`theme dark`), at the top level or in a view, or declares [a theme of your own](your-own-themes.md) with a block                                                                  |
| `extends`     | in a `theme` declaration: [the theme a declared theme starts from](your-own-themes.md#what-it-extends) (`theme brand extends dark { … }`)                                                        |
| `kind`        | declares [an element kind of your own](your-own-kinds.md), on a base or none (`kind phase = process { … }`)                                                                                      |
| `compartment` | in a `kind` block: declares [a compartment](compartments-and-ends.md#compartments-of-your-own-kinds) the kind's elements draw, with a title and options; its name becomes the word for its lines |

## In the model

Each is a clause after a declaration, unless its row says where it goes.

| Keyword       | What it does                                                                                                                                                          |
| ------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `classifier`  | [a short line beside the label](README.md#classifiers): what the element is or is built with; repeats                                                                 |
| `tag`         | a free label that [style rules](styles-and-themes.md) and [selectors](views-and-scenarios.md#views-and-selectors) pick; repeats; also in a selector                   |
| `description` | longer text about the element or the model; also after `model`. A line's `description` is ignored, with a warning ([Semantics](semantics.md))                         |
| `prop`        | [a property](libraries-and-facts.md), name and value in quotes (`prop "owner" "team-a"`); repeats                                                                     |
| `group`       | in the model: [a named group of elements](containers.md#parent-and-child-and-membership) (`group "Build" { … }`); in a scenario, [a plain frame](scenarios.md#frames) |
| `in`          | [the groups an element or a line belongs to](belonging-to-groups.md), besides its parent (`in build test`)                                                            |
| `on`          | [the element or line this one is attached to](attached-elements.md#on) (a boundary event on its task)                                                                 |
| `scenario`    | after `name =`: declares [a scenario](scenarios.md), the steps a sequence view draws (`login = scenario "Log in" { … }`)                                              |

An element's [compartment lines](compartments-and-ends.md) are written with the
compartment's name (`attribute`, `method`, `slot`, …), and a library kind's
[facts](kind-facts.md) with the fact's name. These are words of the kind, not
of the DSL.

A [`port`](ports-and-groups.md) is a kind (`http = port` inside its owner), not a keyword,
and `north`, `south`, `east` and `west` are values of the `side` style key.

### Line end keywords

These follow `source` or `target`, on that word's line, which is the line's declaration or a line
under it. [A relationship's ends](relationship-ends.md) explains them all.

| Keyword        | What it says about that end                                         |
| -------------- | ------------------------------------------------------------------- |
| `source`       | starts the facts about the line's first end, and its role name      |
| `target`       | the same for the second end                                         |
| `multiplicity` | how many, in quotes (`multiplicity "0..*"`)                         |
| `navigable`    | the other end reaches this one (an open arrowhead)                  |
| `not`          | before `navigable`: it does not (a cross)                           |
| `composite`    | this end is the whole and owns the parts (a filled diamond)         |
| `shared`       | this end holds the other, which lives on its own (a hollow diamond) |
| `owned`        | the end is owned by the element at the other end (a dot)            |
| `qualifier`    | a key, in quotes, that picks the other end's element; repeats       |

`relationship` names every line in a style selector (`style relationship { … }`), and a library's
[line kinds](relationship-kinds.md) are written between `-[` and `]->`
(`a -[uml:realizes]-> b`).

## View statements

Each starts a statement in a view's block, unless its row says what it follows.
[Semantics](semantics.md) explains the layout and the hints, the rows from `layout` to `order`.

| Keyword      | What it does                                                                                                                                                                                         |
| ------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `of`         | after `view`: [the element or scenario the view is scoped to](views-and-scenarios.md#views-and-selectors); in `layout of`, `left of`, `right of`                                                     |
| `include`    | [the elements to draw](views-and-scenarios.md#views-and-selectors): names, `*`, `**`, or a kind and `tag`                                                                                            |
| `exclude`    | [the elements to leave out](views-and-scenarios.md#what-exclude-removes), picked the same way                                                                                                        |
| `layout`     | the algorithm: `layered` (default), `tree`, `grid`, `radial`, `force`, `fixed` or `sequence`                                                                                                         |
| `direction`  | after `layout` or `layout of`: which way it flows, `right`, `left`, `down` or `up`                                                                                                                   |
| `spacing`    | after `layout`: the gap between boxes                                                                                                                                                                |
| `pin`        | places an element next to another (`pin a below b`), at a point (`pin a at 10, 20`), or in the first or last layer (`pin a b first`, `pin tag "db" last`); see also [Freeform diagrams](freeform.md) |
| `at`         | after `pin`, `box` or a decoration: a position, `x, y`; also `time … at` in a scenario                                                                                                               |
| `size`       | an element's width and height in this view (`size a 200, 80`); in a pin's or a decoration's line, its own                                                                                            |
| `rotate`     | turns an element, in degrees clockwise                                                                                                                                                               |
| `route`      | a line's bend points (`via`) and where it leaves and enters its boxes (`from`, `to`); see also [Routes](routes.md)                                                                                   |
| `via`        | after `route`: the bend points                                                                                                                                                                       |
| `from`, `to` | after `route`: where the line leaves and enters its boxes; also `duration … from … to` in a scenario                                                                                                 |
| `align`      | puts elements, or what `tag "db"` picks, in one layer, across the flow (no axis), or on one line, `horizontally` or `vertically`                                                                     |
| `order`      | the order of elements in a row or layer; in a sequence view, the lifelines' order                                                                                                                    |
| `connector`  | draws a line as [a pair of labelled connectors](connectors.md), or off-page at one end                                                                                                               |
| `notation`   | draws the view in [a library's notation](notations.md) (`notation er:chen`)                                                                                                                          |
| `autonumber` | in a scenario's view: [numbers the messages](scenarios.md#numbering-the-messages)                                                                                                                    |
| `note`       | [a note in the view](decorations-and-connectors.md), beside an element or at a point; in a scenario, a note over lifelines                                                                           |
| `text`       | [free text](decorations-and-connectors.md) in the view                                                                                                                                               |
| `box`        | [a frame drawn `around` elements](decorations-and-connectors.md), or at a point                                                                                                                      |
| `around`     | after `box`: [the elements it frames](decorations-and-connectors.md)                                                                                                                                 |
| `legend`     | [a key to what the view draws](decorations-and-connectors.md#legend)                                                                                                                                 |

Placement and direction words, after `pin`, a decoration or `direction`:

| Keyword                      | Meaning                                                                         |
| ---------------------------- | ------------------------------------------------------------------------------- |
| `below`, `above`             | under or over the element named after it                                        |
| `left`, `right`              | with `of`, beside it (`left of b`); after `direction`, the way the layout flows |
| `up`, `down`                 | after `direction`: the way the layout flows                                     |
| `horizontally`, `vertically` | after `align`: the axis                                                         |
| `first`, `last`              | ending a `pin`'s line: the first or the last layer, in a `layered` view         |

In a selector, `*` is every element in scope and `**` adds the scoped element's outline and
[its neighbours](views-and-scenarios.md#the-scope-and-its-neighbours).

## In a scenario

Each step goes on a line of its own inside the scenario's block. [Scenarios](scenarios.md) has
them all.

| Keyword                                                                                                           | What it does                                                                            |
| ----------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------- |
| `activate`, `deactivate`                                                                                          | starts or ends a participant's activation bar                                           |
| `new`                                                                                                             | after a message's arrow: the message creates its target                                 |
| `destroy`                                                                                                         | ends a participant's lifeline with a cross                                              |
| `lost`, `found`                                                                                                   | a message's end that is outside the diagram (a lost or found message)                   |
| `note … over`, `note … left of`, `right of`                                                                       | a note over lifelines, or beside one                                                    |
| `over`                                                                                                            | after a note, `ref`, `continuation`, `invariant` or `coregion`: the lifelines it covers |
| `divider`                                                                                                         | a horizontal line across the diagram, with an optional label                            |
| `delay`                                                                                                           | a gap that marks time passing                                                           |
| `ref`                                                                                                             | a frame that refers to another interaction                                              |
| `continuation`                                                                                                    | a continuation over lifelines                                                           |
| `invariant`                                                                                                       | a state invariant on one lifeline                                                       |
| `coregion`                                                                                                        | messages on one lifeline that may come in any order                                     |
| `time … at`                                                                                                       | a time constraint at a message                                                          |
| `duration … from … to`                                                                                            | a duration constraint between two messages                                              |
| `before`                                                                                                          | one message comes before another (`m1 before m2`)                                       |
| `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group`, `seq`, `strict`, `neg`, `assert`, `ignore`, `consider` | combined fragments (frames) round steps                                                 |
| `else`                                                                                                            | the next section of a frame (`alt`, `par`, …)                                           |

A message is not named after a word that starts a step.

## Removed spellings

These removed keywords and clauses are read only for the error that shows what to write
instead. Other old spellings, such as `note over a b "text"`, get errors of their own, which
the chapters list. Old property keys are in [Removed property keys](removed-property-keys.md).

| Removed                                                                                  | Write instead                                                                                                          |
| ---------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------- |
| `use "uml" as u`                                                                         | [`import "uml" as u`](library-element-kinds.md)                                                                        |
| `shape …` or `style "…"` on a declaration, `style "…"` on a decoration or a view's arrow | a [`style` block](styles-and-themes.md) that names it or its tag; `shape` stays a key of a `kind` and of a style block |
| `node phase { … }` in a theme                                                            | `style phase { … }` in [the theme's block](your-own-themes.md#removed-spellings) (`node default` is `style *`)         |
| `edge`, `edgeText` in a theme                                                            | [`style relationship { stroke … }`](your-own-themes.md#removed-spellings), and its `fontColor`                         |
| `port http north` in an element                                                          | [`http = port`](ports-and-groups.md#the-removed-clause) inside it, and `style a.http { side north }`                   |

## Values

`true` and `false` are the values of a style key or a fact that is on or off
(`style * { kindText false }`). The other values (colours, numbers, shape and layout names) are
listed with the keys they go with in [Styles and themes](styles-and-themes.md).
