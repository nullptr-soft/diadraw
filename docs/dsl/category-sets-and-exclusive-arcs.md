# Category sets and exclusive arcs

Two shapes are drawn from the lines [`in`](belonging-to-groups.md) them rather than round
elements: a category set and an exclusive arc. The er library's `er:category` and `er:arc` are
drawn this way, and a document's own kinds can be too:

```
kind specialization = group { shape category }
kind exclusive = group { shape arc }

model {
  customer = system "Customer"
  individual = system "Person"
  company = system "Company"
  byKind = specialization "kind"
  individual -> customer "P" in byKind
  company -> customer "C" in byKind

  account = system "Account"
  owner = exclusive "owner"
  account -> individual "held by" in owner
  account -> company "held by" in owner
}
```

## A category set

A **category set** (`category`) is a circle between the element its lines share and their other
ends:

| The lines share                                                                                 | What is drawn                                                                 |
| ----------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------- |
| Their target, a specialization: `individual -> customer`                                        | The supertype above the circle, with the subtypes below                       |
| Their source, a union (EER's category): `vehicleOwner -> individual`, `vehicleOwner -> company` | The supertypes above the circle, the one subtype below, and `∪` in the circle |

Each line runs between the circle and its other end, and one line, the stem, joins the circle to
the shared element. The shared element is the one most of the set's lines end on, a target before
a source.

| When                                                 | What is drawn                               |
| ---------------------------------------------------- | ------------------------------------------- |
| A line in the set does not end on the shared element | That line on its own, with a warning        |
| The set has no lines                                 | The set alone, with a warning               |
| The view leaves the shared element out               | No stem, and the set's lines run as written |

### Disjoint, overlapping and complete

The circle shows `d` for a disjoint set and `o` for an overlapping one, and the stem is double
when the set is complete. These are the facts `overlap` and `complete` that the set's kind
declares, as the er library's `er:category` does:

```
byKind = er:category "kind" complete true overlap overlapping   // draws o and a double stem
```

- A fact not written takes the kind's default, disjoint and partial for `er:category`.
- A kind that declares neither draws `d` and a single stem whatever the set states, with a warning
  that it has no such fact.
- A document's kind on `group` with `shape category` is such a kind. For the marks, build it on
  `er:category`.
- The set's name, its discriminator, is written beside the circle. A line's label is the
  discriminator's value for its subtype.

## An exclusive arc

An **exclusive arc** (`arc`) is drawn across its lines near the element they all end on, with a
dot on each: for each instance, one of the lines holds. It takes no room in the layout, and its
name is not drawn.

An arc whose lines share no element, or that has one line, is not drawn, with a warning.

## Both hold lines

| Written                                                                       | What happens                                                       |
| ----------------------------------------------------------------------------- | ------------------------------------------------------------------ |
| A line that ends on an arc                                                    | A warning                                                          |
| A line `in` the set it ends on                                                | A warning                                                          |
| An element inside or `in` an `er:category` or `er:arc`                        | An error: they can't contain other elements                        |
| The same, for a kind of your own on another base that has one of these shapes | A warning. One with elements inside it is drawn as their container |

## Rows, ports and connectors

- A line in a set can end on a row or a port. The stem then ends at that row's side of its table,
  or at the port.
- A line in a set drawn with `connector` reaches the circle by its connector at the end the set's
  lines share.

## In a fixed view

In a `fixed` view, a line in a set is routed to or from the circle. So the `to NX, NY` of a
`route` on such a line is relative to the circle's box. In a union, whose lines start at the
circle, that is the route's `from EX, EY`.

The stem is drawn straight.
