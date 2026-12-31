# ER diagrams and draw.io

The draw.io importer reads the shapes of draw.io's Entity Relation palette as kinds of
[the er library](er.md). [The export](#the-export) writes most imported shapes back as they were
drawn, with your edits.

## Which pages are ER pages

The importer reads the shapes this way only on an entity relation page. One of these marks makes
a page one:

- A crow's foot, or an identifying relationship.
- A weak or associative entity.
- A key or a multivalued attribute.
- The palette's stacked Entity, a list with a header.
- A table whose rows mark a key: `PK`, `FK` or a numbered `AK1`.
- One of [EER's circles](#eers-circles), when the page has nothing of another library's.

A table alone is not enough, as kanban boards and T-charts are tables too. An underlined or double
ellipse counts only when plain lines tie it to a labelled box or a diamond, as flowcharts draw
double ellipses too.

| The page also has                                          | It is read as                |
| ---------------------------------------------------------- | ---------------------------- |
| UML's shapes, a class box with members or a «keyword»      | UML, and the import says so  |
| A double diamond beside a terminator, and no other ER mark | A flowchart, with a decision |
| A terminator beside any other ER mark but EER's circles    | An ER page                   |

A terminator stands here for any symbol that only flowcharts draw. Other shapes on an ER page keep
their kinds. IDEF1X's composed dots, a page of IDEF1X tables and arcs are not read.

## Tables and lists

| In draw.io                               | Is read as                                                           |
| ---------------------------------------- | -------------------------------------------------------------------- |
| A table with a header                    | An `er:entity`                                                       |
| A row of it                              | An `er:attribute`, named by its name cell                            |
| The row's key column                     | Facts: `PK` is `key`, `FK1` is `foreign`, `AK1` is `alternate "AK1"` |
| Any further cell                         | The attribute's classifier                                           |
| A line of the stacked Entity             | An `er:attribute`                                                    |
| A List's item, or a text cell in a table | An `er:attribute`                                                    |

The look of a name says a fact too:

| The name is                      | The fact       |
| -------------------------------- | -------------- |
| Underlined                       | `key true`     |
| Underlined, with a dotted line   | `partial true` |
| Dashed, in a List or a text cell | `derived true` |

The lines of an Entity cell that holds several attributes have no look of their own.

A row keeps the text of its key column as `prop "drawio.key"` when that says more than its facts
do, as `FK1` does.

## Boxes, diamonds and ellipses

| In Chen's notation                                               | Is read as                                         |
| ---------------------------------------------------------------- | -------------------------------------------------- |
| A labelled box with lines                                        | An `er:entity`                                     |
| A diamond                                                        | An `er:relationship`, `identifying` when double    |
| An ellipse tied by one plain line to an entity or a relationship | Its `er:attribute`                                 |
| An ellipse tied to an attribute                                  | A part of that attribute                           |
| An underlined ellipse, or one with a dotted underline            | An attribute with `key`, or with `partial`         |
| A dashed or a double ellipse                                     | An attribute with `derived`, or with `multivalued` |

- The plain line that ties an ellipse says whose attribute it is, so it is not read as a line.
- The double box of a weak entity stays as drawn and states no fact, since an entity is weak by its
  identifying relationship.
- A diamond stays an element even when only two entities take part in it, so no name or attribute of
  it is lost.

## Lines

| A line                                                          | Is read as                                             |
| --------------------------------------------------------------- | ------------------------------------------------------ |
| Between an entity and a relationship                            | `er:participates`, from the entity to the relationship |
| Between entities or attributes, or any other with a crow's foot | `er:relates`, with each end's multiplicity             |

An `er:relates` line stays solid or dashed as drawn. `identifying` is never guessed, as draw.io's
lines are solid by default.

### Chen's labels

A multiplicity says how many of its end's element take part for one of the other end. So each of
Chen's labels goes to the end it counts, wherever it is drawn:

| Drawn on the line                       | Is read as                                                                   |
| --------------------------------------- | ---------------------------------------------------------------------------- |
| A ratio: `1`, `N` or `M`                | The entity's end, as written                                                 |
| A pair: `(1,1)` or `(4,N)`              | The relationship's end, as a range: `1` or `4..*`                            |
| A double line                           | Total participation: `1..*` at the relationship's end, unless a pair says it |
| A single line                           | Nothing about the relationship's end                                         |
| A range, such as `1..N`                 | The end it is written at, as `1..*`                                          |
| Another label at the relationship's end | The entity's role, or a part of the line's label. The import says how many   |

## Subtypes

### EER's circles

A small circle marked `d`, `o`, `U` or `∪` is read as an `er:category`. It has plain or double
lines to one labelled box above it and others below, or for a union to several above and one
below.

| In draw.io                        | Is read as                                                                   |
| --------------------------------- | ---------------------------------------------------------------------------- |
| `o` in the circle                 | `overlap overlapping`                                                        |
| A double line to the supertype    | `complete true`                                                              |
| The label of the supertype's line | The set's name. Its other labels are the set's description                   |
| A line to a subtype               | An `er:subtype` line from it to the supertype, `in` the set, with its labels |
| A subset mark, `⊂` or `⊃`         | Nothing of its own: the line's kind says it. The import says so              |

In a union the parts change places. The line to the one subtype gives the set's name and
`complete true`, and each line to a supertype is an `er:subtype` line.

A set's id comes from its supertype, or from a union's subtype, as in `EMPLOYEESet`.

### Barker's nested boxes

An unlabelled box that holds a labelled `mxgraph.er.anchor` and other boxes is Barker's supertype.
It is read as an entity with the anchor's name. Each box inside is an entity beside it, with an
`er:subtype` line to it.

## The view's notation

| The page has                                                                     | Its view gets        |
| -------------------------------------------------------------------------------- | -------------------- |
| Chen's diamonds, tied ellipses or EER's circles, and nothing of a table notation | `notation er:chen`   |
| Barker's nested subtypes, and no table or Chen shape                             | `notation er:barker` |

A table, a crow's foot and a line straight between two entities are of a table notation. On a page
in Chen's notation, each attribute keeps its place as a `pin`.

## The export

| The shape                                | In draw.io                                                                                                                 |
| ---------------------------------------- | -------------------------------------------------------------------------------------------------------------------------- |
| Imported from draw.io                    | As it was drawn, with your edits, but for [Chen's ellipses](#imported-chen-shapes) and [subtypes](#subtypes-in-the-export) |
| An entity or a relationship from DiaDraw | A box with a line of text for each attribute                                                                               |
| A line from DiaDraw                      | Crow's feet at its ends, or a label as [below](#multiplicities)                                                            |

An entity written in DiaDraw loses its attributes' types and key marks in draw.io. Imported again,
it is a plain box and no `er:entity`. An attribute that you add to an imported entity is a line of
text too, without its type and facts.

A view with a `notation` is written as if it had none, and the export
[says so in a note](notation-drawings.md#the-drawio-export). Imported shapes keep their own look, so
Chen's boxes, diamonds and ellipses come back as such, but for EER's circles.

### Rows of an imported table

| Part of the row | What is written                                                                        |
| --------------- | -------------------------------------------------------------------------------------- |
| The key column  | The text kept from draw.io while it says the row's facts, or else their marks: `PK,FK` |
| The name        | Bold and underlined for a key, as draw.io's palette has it                             |

Foreign keys keep their numbers.

### Multiplicities

A line drawn in DiaDraw has a crow's foot at each end with a multiplicity, on a page in Chen's
notation too. On an imported line, an end drawn with a crow's foot gets the new one when you edit
its multiplicity. A multiplicity at any other end is a label, and so is one that no crow's foot
draws.

- At a relationship's end the label is a `(min,max)` pair, so that it comes back at that end.
- A many alone, `*` or `N`, is written `(0,N)` there, and comes back as `0..*`.
- A double line becomes single when that end's least is no longer 1 or more.

### Imported Chen shapes

An imported Chen shape keeps its look, and the look follows the facts that you edit:

- An ellipse is written back as a row inside its owner, without its line, place and size. The
  owner's box grows to hold it.
- An ellipse's underline and dashes are its own style's, or its facts'.
- The second outline of a double ellipse or a double diamond follows its fact alone.

An ellipse inside its owner no longer marks an ER page. Imported again, the page is read as one only
when it has another mark, such as a double diamond.

### Subtypes in the export

EER's circles and Barker's nested boxes are not written back as they were drawn:

- A set is an ellipse with its name, and no line ends on it. Its `complete` and `overlap` are lost.
- Each subtype is a box of its own, with a plain line straight to its supertype.

Imported again, neither is read as subtypes. A set written in DiaDraw is written the same way. An
`er:arc` is only its name, as text: its curve and dots are lost.

### Underlines and dashes

The underline of a key or a partial key and the dashes of a derived attribute are written only
on cells that came from draw.io:

- Both, on an ellipse, a text cell, a List's item and a one-line Entity cell.
- The underline alone, on a table's row.
