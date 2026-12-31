# Relationship kinds in the manifest

A library adds kinds of line under `relationships`. A document writes one in an arrow, with the
library's alias ([Relationship kinds](../dsl/relationship-kinds.md)):

```json
"relationships": {
  "calls": {
    "label": "Calls",
    "description": "A request that waits for its answer",
    "style": { "endArrow": "block" },
    "facts": { "cached": { "type": "bool", "default": false } },
    "factStyles": { "cached": { "dashed": "1" } }
  }
}
```

```
import "team-shapes@^0.1" as team

model {
  web = system "Web"
  api = system "API"
  web -[team:calls]-> api "orders" cached true
}
```

The line has a block arrowhead, and it is dashed because it states `cached`.

## The keys of a relationship kind

| Keys                              | What they say, and where they are explained                                                              |
| --------------------------------- | -------------------------------------------------------------------------------------------------------- |
| `label`, `description`            | Its name where kinds of line are listed, and a line about it. Without a `label`, the id in title case    |
| `style`                           | How the line is drawn: [The drawing](#the-drawing)                                                       |
| `facts`, `factStyles`, `twoWay`   | What a line may state, and what a fact draws: [Facts](#facts)                                            |
| `ends`                            | What the kind says of its two ends: [Preset ends](#preset-ends)                                          |
| `endArrows`, `sourceArrows`       | What a multiplicity draws at an end: [Arrowheads for multiplicities](#arrowheads-for-multiplicities)     |
| `row`                             | The compartment that can name the line's target: [A line that is also a row](#a-line-that-is-also-a-row) |
| `connects`                        | The kinds of element it joins: [Lines drawn on the canvas](#lines-drawn-on-the-canvas)                   |
| `targetFacts`, `participationEnd` | What a notation draws from the line: [What a notation reads](#what-a-notation-reads)                     |

`lib build` does not report a key that it does not know on a relationship kind, such as a misspelt
`styel`. It warns at one inside `style`, `facts`, `connects`, an end and an end arrow.

## The drawing

`style` holds [style keys for lines](../dsl/line-style-keys.md), each with a string for its value:
`"style": { "dashed": "1", "endArrow": "none" }`. A style block for the kind goes over it:
`style relationship team:calls { … }`.

| In `style`                          | What `lib build` says                           |
| ----------------------------------- | ----------------------------------------------- |
| A key that a line does not have     | A warning                                       |
| `labelAt`, `align`, `verticalAlign` | A warning: where a label goes is the document's |
| A value that is not a string        | An error                                        |

## Facts

`facts` declares what a line of the kind may state, as a kind's `facts` does for its elements
([Facts in the manifest](facts.md)). The other two keys work with them:

| Key          | What it says                                                                              |
| ------------ | ----------------------------------------------------------------------------------------- |
| `factStyles` | The style keys that a fact adds to the line when the line states it and it is not `false` |
| `twoWay`     | The fact clause that says the line points to both ends                                    |

`twoWay` is for a kind whose direction is a fact. The bpmn library's `association` has it:

```json
"association": {
  "twoWay": "towards both",
  "facts": { "towards": { "values": ["none", "target", "both"], "default": "none" } }
}
```

A document then writes `-[bpmn:association]-> … towards both`, and `<-[bpmn:association]->` is a
warning that shows that spelling. `lib build` checks that `twoWay` names a fact of the kind with a
`values` list, and one of those values.

## Preset ends

`ends` says what the kind states about its `source` and `target` ends. The uml library's
`composes` is an association whose source is the whole:

```json
"composes": { "ends": { "source": { "aggregation": "composite" } } }
```

| Key of an end  | What it holds                                |
| -------------- | -------------------------------------------- |
| `role`         | The role of the end's element                |
| `multiplicity` | How many there are at the end                |
| `navigable`    | Whether the other end reaches this one       |
| `aggregation`  | `shared` or `composite`                      |
| `owned`        | Whether the other end's element owns the end |
| `qualifiers`   | The keys that pick the other end's element   |

A line's own `source …` and `target …` go over what its kind presets.
[A relationship's ends](../dsl/relationship-ends.md) says what each fact means and how it is
drawn.

## Arrowheads for multiplicities

`endArrows` says what a multiplicity draws at either end, in place of its text. The er library's
`relates` draws crow's feet with it:

```json
"endArrows": {
  "1": { "arrow": "ERmandOne" },
  "0..*": { "arrow": "ERzeroToMany" }
}
```

Each entry is a multiplicity and an object of these keys:

| Key     | What it says                                                                                 |
| ------- | -------------------------------------------------------------------------------------------- |
| `arrow` | The [arrowhead](../dsl/line-style-keys.md#the-ends) to draw at an end with that multiplicity |
| `fill`  | `false` draws the arrowhead hollow                                                           |
| `text`  | What is written in place of the multiplicity. `""` writes nothing                            |

- An entry with an `arrow` and no `text` writes nothing: the arrowhead says it.
- A multiplicity without an entry is written as text.
- An end with a diamond or an arrowhead of its own keeps that, and its multiplicity is written as
  text.
- `sourceArrows` holds the same for the source end, where it goes over `endArrows`.

The Properties panel offers the multiplicities that draw an arrowhead in a line's end fields.

## A line that is also a row

`row` names a compartment of the line's source that can name the line's target too. The uml
library's `provides` has `"row": "provided"`: a component can list an interface by name, and have
a line to it.

| With a `row`                                                      | What happens                                |
| ----------------------------------------------------------------- | ------------------------------------------- |
| A view draws the line, and the source lists the target's name     | The row is left out, so the name shows once |
| The source lists the name of an element that no such line goes to | A warning that shows the line to write      |
| A notation draws the target's kind as rows (`listed`)             | The line is drawn as a row of its source    |

The warning is for a name that an element of a kind of this library writes, and that an element
of a `listed` kind has. `lib build` checks that a kind of the library declares the compartment.
[Provided and required interfaces](../dsl/provided-and-required-interfaces.md) shows `row` at work,
and [What only a notation draws](notation-drawings.md#interfaces-as-lists) explains `listed`.

## Lines drawn on the canvas

`connects` says which line a pair of elements gets when it is drawn on the canvas:

```json
"connects": [{ "source": ["entity", "associative"], "target": ["relationship"] }]
```

- Each pair has a `source`, a `target` or both, and each side lists kinds. A side that is left out
  takes any element.
- A name is a kind of this library when it has one of that name. Otherwise it is a built-in kind,
  such as `port`.
- The first pair that takes the two ends wins, in the order of the libraries and of each manifest.
- A pair that takes the ends only the other way round turns the line round.

A line between elements that no pair takes is a plain line.

## What a notation reads

Two keys say nothing in the library's own drawing. A notation of the library draws from them
([What only a notation draws](notation-drawings.md)):

| Key                | What it says                                                                            |
| ------------------ | --------------------------------------------------------------------------------------- |
| `targetFacts`      | A fact that the line gives its target when the line states another                      |
| `participationEnd` | `source` or `target`: the end that counts the relationship that an entity takes part in |

With the er library's `"targetFacts": { "identifying": "weak" }`, the target of an identifying
line is drawn as `weak`. A notation's `factStyles` say how. `lib build` takes such a fact for a
fact of every kind.

The er library's `participates` has `"participationEnd": "target"`. A notation with
`participation` draws Chen's participation at that end. The draw.io export reads the key too, for
a line kept from a draw.io import ([ER diagrams and draw.io](er-drawio.md#multiplicities)).

A notation's entry for a relationship kind can set `style`, `endArrows`, `sourceArrows` and
`factStyles`. `participation`, `node` and `nest` are a notation's alone, and `lib build` reports
them on a relationship kind.

## Plain lines

`plainRelationship` declares the facts of a plain line, `->` or `<->`, whose source is an element
of a kind of this library:

```json
"plainRelationship": {
  "facts": { "condition": { "type": "text" } }
}
```

A BPMN sequence flow is such a line: `a -> b condition "paid"`.
