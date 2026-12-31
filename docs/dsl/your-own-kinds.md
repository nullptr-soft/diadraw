# Your own kinds

A document declares a kind with a base, a shape and a look, and declares elements of it as of any
kind:

```
kind phase = process {
  shape ellipse
  fill "#fef3c7"
  strokeWidth 2
}

model {
  draft = phase "Draft"
  review = phase "In review"
}
```

| Written            | What it says                                                                              |
| ------------------ | ----------------------------------------------------------------------------------------- |
| `= base`           | The kind it is a kind of: built in, a library's (`acme:service`) or another declared kind |
| `shape`            | What its elements draw as when they set no `shape` of their own                           |
| `compartment name` | A [compartment](#compartments) its elements draw                                          |
| Any other key      | A style block's key, for [its look](#the-look)                                            |

A relationship kind is declared the same way, on `relationship` or on another relationship kind:
see [Relationship kinds](relationship-kinds.md#kinds-of-your-own).

## The base

Its elements draw as the base's do, in the base's theme colours, until the declaration says
otherwise. Without a base, a kind draws as a box in the theme's default colours.

A kind is built on its base, so a style block or a selector for a kind picks the kinds built on it
too: `style process { … }` and `include process` reach the phases. Of two blocks for kinds in one
chain, the one for the nearer kind wins: `style phase` over `style process`.

## The shape

`shape` takes a base shape or a library's `alias:shape`. An element sets a shape of its own in a
[`style` block](styles-and-themes.md#shape), and any block's `shape` wins over the kind's.

## The look

The other keys are a style block's.

- They draw over the theme, a theme's `style phase { … }` included.
- The document's style blocks draw over them.
- A kind's keys win over its base's.

[Which style wins](which-style-wins.md) has the whole order.

## Compartments

`compartment name` declares a compartment its elements draw, in the order written, after those of
its base (see [compartments](compartments-and-ends.md)). Its elements add lines to it
with its name: `compartment risk` lets `req = requirement "Login" risk "high"` be written.

It may have a title in quotes and a block of options, as in
`compartment risk "risks" { keepEmpty true }`: see
[a compartment's title and options](compartments-and-ends.md#a-compartments-title-and-options).

An element with compartment lines says its classifiers above its name, as a class does. So on a
library kind that draws its label under the name, it no longer draws that label
([`kindLabel`](../libraries/kind-text.md#what-the-label-replaces)).

A kind drawn as a `table` or a `row` takes no compartment lines, since its rows are elements
inside it. A compartment on one is a warning, and a line in one an error.

## What is reported

| Written                         | What happens |
| ------------------------------- | ------------ |
| A built-in kind's name          | An error     |
| A name declared twice           | An error     |
| A base that is not a kind       | A warning    |
| A kind that is a kind of itself | An error     |

`print` writes the declarations after the themes and before the style blocks. The app edits them in
[the diagram's properties](../guide/styles-and-themes.md#your-own-kinds).
