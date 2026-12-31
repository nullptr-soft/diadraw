# Notations

Some diagrams have more than one drawing for the same thing: an ER model can be drawn with crow's
feet, the Chen way or in IDEF1X. A library that offers several declares them (its manifest's
`notations`, see [Notations in the manifest](../libraries/notations.md)) and draws its kinds its
own way by default. A view picks another with `notation alias:name`:

```
import "er"

view lecture {
  include *
  notation er:chen
}
```

## What a notation changes

The notation changes how the library's kinds and relationship kinds are drawn in that view: shape,
size, style keys, and whether a line's multiplicities draw as crow's feet or text. It never changes
what the model says, so two views of one model can use two notations.

Kinds of other libraries and built-in kinds are drawn as usual. Without a `notation`, a view draws
the library's own way. The editors offer the notations of the document's libraries in a picker for
the current view.

## Elements drawn in other places

Some notations also draw the model's elements in other places:

| Notation             | What it draws in another place                                                                                                                                              |
| -------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `er:chen`            | Attributes as ovals round their entity, joined to it, and a line between two entities as a diamond between them                                                             |
| `er:idef1x`          | An entity's key attributes first, above a line                                                                                                                              |
| `er:barker`          | A subtype inside a supertype that has no attributes, with no category set                                                                                                   |
| `uml:interfacelists` | The interfaces a component provides and requires as [two lists of names in its box](provided-and-required-interfaces.md#interfaces-as-lists), in place of balls and sockets |

The document, the outline and the Properties panel keep the model as written. The canvas does not
move a box only the notation draws, such as a Chen diamond.

The draw.io export writes these views in the library's own drawing, since its cells are the
model's elements and lines. It says so in a note
([What only a notation draws](../libraries/notation-drawings.md#the-drawio-export)).

### Barker subtypes that stay lines

In `er:barker`, a supertype with attributes keeps its table. A subtype line stays a line in these
cases, and its set is then drawn with all its lines:

| The subtype line                 | That is                                                                                                                                                           |
| -------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Shows something of its own       | A label, a classifier, a tag, its own style, an end clause, a style block naming it, an element `on` it, or a line to or from it                                  |
| Cannot go inside its supertype   | Its subtype sits in a container the supertype is not in, already contains the supertype, has more than one line to a supertype, or is in a cycle of subtype lines |
| Has a line at one end            | It starts from a line or ends on one                                                                                                                              |
| Is in a set something else needs | The set has an element `on` it or in it, or a line to or from it, or another of its lines kept drawn                                                              |

## What is reported

A notation is always qualified by the library's alias, as its kinds and themes are. One `notation`
goes in a view.

| Written                              | Reported                                                                             |
| ------------------------------------ | ------------------------------------------------------------------------------------ |
| A bare name, as in `notation chen`   | An error that shows the spelling to write                                            |
| An alias no `import` declares        | A warning                                                                            |
| A notation the library does not have | A warning from `diadraw check`, `diadraw render`, the language server and the editor |
| A second `notation` in a view        | A warning, and the last one wins                                                     |

A view whose alias or notation is not known draws the library's own way. With a second `notation`,
one the library does not have does not count as the last: after `notation er:chen`, a
`notation er:chan` leaves the view drawn the Chen way.

## The notation check

The [notation check](../guide/notation-check.md) reads a view's `notation` only to break a tie
between the libraries the view draws the most boxes of.

## What the draw.io importer writes

| A page drawn with                                         | Gets                 |
| --------------------------------------------------------- | -------------------- |
| Chen's diamonds and ovals or EER's specialization circles | `notation er:chen`   |
| Barker's nested subtypes                                  | `notation er:barker` |

The importer writes the line when nothing on the page belongs to another notation (see
[ER diagrams and draw.io](../libraries/er-drawio.md)). A Chen oval keeps its draw.io place as a
`pin`, and an EER circle is a category set (see
[Category sets and exclusive arcs](category-sets-and-exclusive-arcs.md)).
