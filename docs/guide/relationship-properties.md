# A relationship's properties on the canvas

A relationship is more than an arrow with a label. Its kind picks a notation, each end can have a
role and a multiplicity, and tags, classifiers and properties say more about it:

```diadraw example
import "uml"

model {
  order = uml:class "Order"
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1"
    target "lines" multiplicity "1..*" navigable
}

view main {
  include order line
  layout layered direction right spacing 150
}
```

You can write all of that in the text, or select the line on the canvas and fill it in. The
[Properties panel](panels.md#the-properties-panel) then shows the relationship. Its title is the
line's label, or the line as you would write it when it has none, such as `web -> db`.

[Editing properties on the canvas](element-properties.md) covers an element's fields, and how a
field [is applied](element-properties.md#applying-a-change) and
[lands in your text](element-properties.md#what-happens-to-your-text).

## The four sections

| Section              | What it holds                                                       | Starts |
| -------------------- | ------------------------------------------------------------------- | ------ |
| **General**          | The two ends, the label and the arrow                               | Open   |
| **Connection style** | The line's own look                                                 | Open   |
| **Ends**             | Each end's role, multiplicity and marks                             | Folded |
| **Advanced**         | The kind, the name, groups, classifiers, tags, facts and properties | Folded |

## General

| Field            | Writes              | How to fill it in                                                                                              |
| ---------------- | ------------------- | -------------------------------------------------------------------------------------------------------------- |
| **From**, **To** | Nothing             | They show the two ends. To change one, [drag the end](reconnecting-lines.md#reconnecting-a-line) on the canvas |
| **Label**        | The label in quotes | Any text. Shift+Enter starts a new line. Left empty, the line has no label                                     |
| **Arrow**        | `->` or `<->`       | **One way**, or **Both ways** with an arrowhead at each end                                                    |

Picking the arrow applies it at once. It keeps the line's kind, so `->>` becomes `<-[async]->`,
and everything else on the line.

The line's own style can hide the arrowhead at the source, with `startArrow none`. A note under
**Arrow** then says so, and its button, **Use automatic marker**, takes that key out.

## Connection style

The controls here write the style block that names the line.
[Line ends and line styles](line-styles.md#picking-them-in-the-app) lists them.

A line needs a name before it can have a style block. Styling a line without a name names it
first, as DiaDraw names a line that a route needs:

| The line has         | Its name                                   |
| -------------------- | ------------------------------------------ |
| A label              | Up to four words of it: `writes_orders_to` |
| No label             | Its ends: `a_b`                            |
| A name that is taken | The same name with `2`, `3`, … after it    |

The line's `route` follows the new name. Type a **Name** of your own first to choose it. While a
style block names the line, clearing **Name** is refused, and the status line says why.

## Ends

Each end has six fields. These are the source's, and the target's write the same on `target`.

| Field                   | Writes                         | How to fill it in                                                           |
| ----------------------- | ------------------------------ | --------------------------------------------------------------------------- |
| **Source role**         | `source "…"`                   | The role the source plays, such as `owner`                                  |
| **Source multiplicity** | `source multiplicity "…"`      | The text at that end, such as `1` or `0..*`                                 |
| **Source navigable**    | `navigable` or `not navigable` | Pick one: an open arrowhead, a cross, or **unspecified**                    |
| **Source aggregation**  | `shared` or `composite`        | Pick one: a hollow or a filled diamond at this end, or **unspecified**      |
| **Source owned**        | `owned`                        | **owned (dot)** draws the ownership dot, and **unspecified** writes nothing |
| **Source qualifiers**   | One `qualifier "…"` per line   | One per line, such as `id: UUID`                                            |

A pop-up applies at once, and the other fields apply as an element's do. A role or a
multiplicity left empty leaves that end bare.

The pop-ups show only what the line itself writes, not what its kind presets. `uml:composes`
presets a composite source, and its **Source aggregation** still says **unspecified**. A kind's
preset can also own an end that says **unspecified**.

## Advanced

**Advanced** starts with the [predefined styles](styles-and-themes.md#predefined-styles), as an
element's does.

| Field                  | Writes                       | How to fill it in                                                                   |
| ---------------------- | ---------------------------- | ----------------------------------------------------------------------------------- |
| **Kind**               | The kind in the arrow        | `async`, `uml:inherits`, …, from the field's list. Left empty, the line has no kind |
| **Name (optional id)** | `name =` before the line     | An identifier such as `checkout`. Left empty, it shows the derived id, greyed       |
| **In groups**          | `in …`                       | The full ids of the groups the line belongs to, comma-separated                     |
| **Classifiers**        | One `classifier "…"` each    | [Chips](element-properties.md#chips-and-rows), such as `HTTPS` and `JSON`           |
| **Tags**               | One `tag "…"` each           | Chips, such as `async` and `legacy`                                                 |
| **Facts**              | One `name value` clause each | One per line, the facts the line's kind declares, such as `identifying true`        |
| **Properties**         | One `prop "…" "…"` per key   | A row for each key                                                                  |

The hint under **Facts** lists the facts of the line's kind. A `bpmn:association` says its
direction there: `towards both`.

## Naming a relationship

**Name** is the relationship's id when you gave it one, and empty when the id is derived from the
ends (see [Named relationships](relationship-ids.md#named-relationships)).

| You            | The text                            |
| -------------- | ----------------------------------- |
| Type a name    | `name = ` goes in front of the line |
| Clear the name | That is deleted again               |

The line stays selected under its new id. Its `route` takes the new name or, when you clear the
name, the line's ends, so hand-made bend points are kept. Naming the line in

```
model {
  …
  web -> db "writes"
}

view main {
  route web -> db via 200, 80
}
```

`calls` changes two places:

```
  calls = web -> db "writes"
  …
  route calls via 200, 80
```

Naming or unnaming a line can change the derived ids of other lines between the same two
elements, since their `#2`, `#3` count the unnamed lines before them. No route uses those ids, so
nothing that was routed by hand loses its route.

### Names that are refused

The field is outlined in red while it holds a name it cannot take, and the status line says why.

| Refused                                                                                                                                                       | Why                                         |
| ------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------- |
| A name that is not an identifier, or that another relationship already has                                                                                    | A name is one word, and it names one line   |
| Clearing the name of a line that a view routes or draws as connectors, when other lines join the same ends                                                    | Its route could not say which line it means |
| Clearing the name of such a line that ends on a line named like [an element inside the view's container](reconnecting-lines.md#where-an-element-has-the-name) | The same reason                             |
| Giving a line such a name while the view routes or connects an unnamed line that ends on it                                                                   | Name that other line first                  |
| Clearing the name while a style block names the line                                                                                                          | The line keeps a name while it has a style  |

## Things to know

| About                       | What to know                                                                                                     |
| --------------------------- | ---------------------------------------------------------------------------------------------------------------- |
| One line at a time          | With several items selected, the panel only says how many. Double-clicking a line still edits its label in place |
| `shape` and `description`   | Relationships ignore them. The panel does not offer them, and the text reports them with a warning               |
| Renaming or deleting a line | Its own style block goes along                                                                                   |
| Where it is available       | The web app and the desktop app                                                                                  |
