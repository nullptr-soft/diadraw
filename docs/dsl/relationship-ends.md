# A relationship's ends

`source` and `target` say what a line says about each of its ends, as UML says it of an
association's ends. The keyword takes an optional role, then the end's facts, in any order, all on
the keyword's line:

```
import "uml"

model {
  order = uml:class "Order"
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1" composite qualifier "id: UUID"
    target "lines" multiplicity "1..*" navigable
}
```

## The facts

| Fact               | What it says, and how it is drawn                                                                                              |
| ------------------ | ------------------------------------------------------------------------------------------------------------------------------ |
| `"role"`           | the role the end's element plays, right after the keyword; drawn beside the end                                                |
| `multiplicity "…"` | how many there are at the end: `1`, `0..1`, `1..*`; drawn beside the end, across the line, or as a crow's foot on an `er` line |
| `navigable`        | the other end reaches this one; an open arrowhead                                                                              |
| `not navigable`    | it does not; a cross                                                                                                           |
| `composite`        | the end's element is the whole, and owns the parts at the other end; a filled diamond                                          |
| `shared`           | the end's element holds the other, which lives on its own; a hollow diamond                                                    |
| `owned`            | the end is owned by the element at the other end; a dot                                                                        |
| `qualifier "…"`    | a key that picks the other end's element; repeats; a box against the end's element                                             |

### Which end a fact goes on

`composite` and `shared` go on the whole's end, where the diamond is drawn, and a qualifier on the
end whose box it is drawn against. The text says what the reader sees. An importer or exporter for
a UML tool, whose metamodel keeps aggregation on the other end, translates.

### Navigability

`navigable` has two spellings because an end has three states:

| The end says    | Drawn                        |
| --------------- | ---------------------------- |
| nothing         | what the line's look decides |
| `navigable`     | an arrowhead                 |
| `not navigable` | a cross                      |

`not navigable` is UML's own word for the third, and `not` takes nothing else.

`<->` draws an arrowhead at each end and says nothing about the ends. On an association, say which
end the other reaches with `navigable`.

## Writing an end

- An end is written once, with all its facts.
- The facts [end with the keyword's line](line-ends.md), so the next line always starts a clause
  or a statement of its own.
- The printer writes each end that says something on a line of its own under the line's head,
  its facts in the order of the table.

`source` and `target` are names elsewhere. A line that starts with either and is not indented
under a line starts a declaration or a line of its own (`source = queue "In"`, `target -> db`).

### Warnings and errors

| Written                                                        | What happens                                                                                 |
| -------------------------------------------------------------- | -------------------------------------------------------------------------------------------- |
| A fact said twice                                              | A warning, and the last one wins                                                             |
| An end that says nothing, or an empty text (`multiplicity ""`) | A warning                                                                                    |
| An end written twice                                           | A warning. The second clause's facts are added, and a fact both say takes the second's value |
| `composite` with `shared`, or `navigable` with `not navigable` | An error, and the last one wins                                                              |
| A fact cut short: `multiplicity` without its text, `not` alone | An error that shows what to write                                                            |
| A misspelt fact                                                | An error that shows what to write                                                            |
| A role written after the facts                                 | An error that shows what to write                                                            |
| A fact without its end (`a -> b composite`)                    | An error that shows what to write                                                            |
| `source` or `target` on an element                             | An error: an element has no ends                                                             |

The old `multiplicity "src" "tgt"` on a line is an error that shows the ends to write
(`source multiplicity "1" target multiplicity "*"`). Its values are still read, so the drawing
stays while the file is fixed. Changing an end in the Properties panel writes both ends in its
place.

## An end's look and the line's

An end's diamond, arrowhead or cross is part of the line's look, as its kind's drawing is. It goes
over the kind's look and the theme, and under the style blocks that name the line, so
`style pay { startArrow none }` still takes it off.

An end that says nothing of navigability or aggregation keeps the arrowhead the line's look gives
it.

## Kinds that preset an end

The uml library's `uml:associates` is an association, drawn as a plain line. `uml:composes` and
`uml:aggregates` are associations whose source end is preset to `composite` or `shared`. What
`a -[uml:composes]-> b` says is what `a -[uml:associates]-> b source composite` says.

A line's own facts go over its kind's, with a warning when one contradicts a built-in library's
kind (`-[uml:composes]-> … source shared`). A library declares the ends its kinds preset in their
manifest's `ends` (see
[Relationship kinds in the manifest](../libraries/relationships.md#preset-ends)).

## What the importers and exporters read

### draw.io

The importer reads a line as a `uml:associates` with ends when it has:

- a diamond or a cross at an end, or
- a multiplicity in a label at one of its ends and no arrowhead but an open one.

Numbered steps on a flowchart's arrows stay labels.

| On the draw.io line | The end says                             |
| ------------------- | ---------------------------------------- |
| A filled diamond    | `composite`                              |
| A hollow diamond    | `shared`                                 |
| A cross             | `not navigable`                          |
| An open arrowhead   | `navigable`                              |
| A label at the end  | the end's multiplicity, or else its role |

The line's own label is among them where it sits at an end, as draw.io's UML templates place it.

The arrowheads the ends read are then the ends' to say, so the line's style blocks keep only those
no end reads (a classic one, say, written out where draw.io draws it by default).

An end later made to say its navigability or aggregation where those blocks still set another
arrowhead, or a diamond's fill, is warned, since the line's blocks win.

The export writes the ends back as arrowheads, over an imported line's draw.io style, and as
labels at the ends.

### PlantUML

The importer reads a class diagram's associations as the draw.io importer reads a UML line's.
`*--`, `o--` and `x--` are `uml:associates` with ends, and so are `-->` and `--` between class
boxes or with a multiplicity. Class boxes are classes, objects, data types, enumerations, signals
and stereotypes.

### draw.io's Entity Relation palette

On a page of this palette the importer reads crow's feet and Chen's end labels as the
multiplicities of `er:relates` and `er:participates` lines instead (see
[ER diagrams and draw.io](../libraries/er-drawio.md)):

- crow's feet: `ERmandOne`, `ERone`, `ERzeroToOne`, `ERoneToMany`, `ERzeroToMany`, `ERmany`;
- Chen's end labels: `1`, `N`, `M`, `(1,1)`.

The export writes no label for a multiplicity its crow's foot already draws, and redraws the
crow's foot of an end edited since.
