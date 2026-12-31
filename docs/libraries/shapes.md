# Shapes and composites

A shape is a drawing with an id, under `shapes` in [the manifest](manifest.md):

```json
"shapes": {
  "gateway": {
    "label": "API gateway",
    "category": "Edge",
    "kind": "component",
    "svg": "shapes/gateway.svg",
    "keywords": ["api", "ingress"]
  },
  "queue": { "label": "Queue", "svg": "shapes/queue.svg", "kind": "queue" },
  "store": { "label": "Store", "base": "cylinder", "kind": "database" }
}
```

A style block gives a shape to an element:

```
style gw { shape team:gateway }
```

A shape that the library does not have is a warning. With `team:gatway` in that block:

```text
style gw: no shape "team:gatway" in its library
```

## The keys of a shape

| Key                    | What it says                                                                                                                              |
| ---------------------- | ----------------------------------------------------------------------------------------------------------------------------------------- |
| `svg`                  | The drawing: [A shape's svg](#a-shapes-svg)                                                                                               |
| `base`                 | A [base shape](../dsl/base-shapes.md) to draw, for a shape without a drawing of its own                                                   |
| `viewBox`              | The drawing's coordinates, for `svg` markup that has no `<svg>` element                                                                   |
| `width`, `height`      | The drawing's size. Without them it is the size that the SVG gives                                                                        |
| `labelPosition`        | `inside` draws the element's name over the drawing. Any other value, or none, puts it underneath. It is not the style key of that name    |
| `label`                | Its name in a list of shapes. Without it, the id in title case                                                                            |
| `category`, `keywords` | The group it is listed under, and more words to find it by: [The web editor](where-libraries-show-up.md#the-web-editor)                   |
| `kind`                 | The kind of element it draws, which makes the shape a kind too: [Kinds in the manifest](kinds.md#shapes-that-are-kinds-and-renamed-kinds) |
| `facts`                | The facts of that kind: [Facts in the manifest](facts.md#where-facts-are-declared)                                                        |

A shape with neither `svg` nor `base` draws as a box, and `lib build` warns at it. It does not
report a key that a shape, a composite or a part does not have.

A shape's `kind` names one of the library's own kinds when it has one by that name. Otherwise it
names a built-in kind. The same holds for a composite's.

## A shape's svg

| What `svg` holds                | How it is read                                                              |
| ------------------------------- | --------------------------------------------------------------------------- |
| Text with an `<svg` element     | The drawing itself                                                          |
| Other text that starts with `<` | Markup, put into an `<svg>` with the shape's `viewBox`, or with `0 0 48 48` |
| Anything else                   | The path of an SVG file in the library's folder                             |

`lib build` reads the drawing, sanitises it and puts it into the bundle
([Bundles and sanitising](bundles.md)). It stops at a drawing it cannot use:

```text
team-shapes: error: shapes.gateway.svg: Cannot read shapes/gatway.svg
team-shapes: error: shapes.gateway.svg: Not an SVG with a viewBox or size
```

## An open library

Some sets of icons have more names than a manifest can list. `open` takes any shape name, and
draws each as one base shape:

```json
"open": { "base": "image" }
```

Without a `base`, the shape is `image`. A shape that the library lists still draws as its own
entry says.

The `plantuml-` libraries that come with DiaDraw are open: each takes the names of one of
PlantUML's icon sets. They also write a `kind` under `open`, which nothing reads today.

A name of an open library is a shape, not a kind. `x = icons:anything "X"` is a warning that says
to write the kind and a style block.

## Composites

A composite is a shape drawn from other shapes. A document names it as it names a shape.

```json
"composites": {
  "gateway_with_queue": {
    "width": 120,
    "height": 48,
    "parts": [
      { "shape": "gateway", "x": 0, "y": 0, "width": 48, "height": 48 },
      { "shape": "queue", "x": 72, "y": 0, "width": 48, "height": 48 }
    ]
  }
}
```

| Key                             | What it says                                                                              |
| ------------------------------- | ----------------------------------------------------------------------------------------- |
| `width`, `height`               | The composite's box. Both are needed                                                      |
| `parts`                         | The shapes it is drawn from, each with `shape`, `x`, `y`, `width` and `height` in the box |
| `kind`                          | The kind of the element that a list of shapes adds for it                                 |
| `label`, `category`, `keywords` | As a shape's                                                                              |

A part's `shape` is a shape of this library, or `dep:shape` of a
[dependency](manifest.md#dependencies). It cannot be a composite. A composite cannot have a
shape's id either.

A part needs a shape with an `svg`. A part whose shape has only a `base`, such as the example's
`store`, is left out of the drawing, and nothing reports it.
