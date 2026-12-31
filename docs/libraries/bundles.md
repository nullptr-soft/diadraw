# Bundles and sanitising

A bundle is a whole library in one JSON file: the manifest with every drawing and fragment put
into it. `diadraw lib build` writes the bundle, and the `.ddlib` that `diadraw lib pack` writes is
the same bundle, gzipped. [The diadraw lib commands](commands.md) lists both commands.

## What lib build does

1. It checks the manifest, and stops at an error ([The manifest](manifest.md)).
2. It reads the SVG of each shape and of each part, sanitises it and puts it into the bundle.
3. It puts each fragment's text into the bundle, and checks that the fragment parses.
4. It checks the licence ([Licences](licences.md)).

The bundle opens with `"format": "diadraw-library"` and `"formatVersion": 1`. The manifest's own
keys follow.

## What sanitising keeps

An SVG file can hold scripts and links to other sites. So sanitising reads each drawing into a
list of allowed elements and attributes, and writes it back in one escaped form. Everything that
is not on the list goes.

| In the drawing                                                                              | What happens to it                     |
| ------------------------------------------------------------------------------------------- | -------------------------------------- |
| Shapes, groups, gradients, patterns, clip paths, masks, markers, text and filter primitives | Kept                                   |
| Scripts, `<style>` elements, `foreignObject` and animation                                  | Removed, with what is inside them      |
| Event handlers, such as `onclick`                                                           | Removed                                |
| The `style` attribute                                                                       | Keeps presentation properties only     |
| A quoted CSS string                                                                         | Kept in a font family only             |
| A reference inside the drawing: `#id` or `url(#id)`                                         | Kept                                   |
| A PNG, JPEG, GIF or WebP image embedded in an `<image>`                                     | Kept                                   |
| Every other URL                                                                             | Removed                                |
| An `<a>` link                                                                               | The link goes, and what it wraps stays |

## Ids

`lib build` puts the library's name and the shape's id before every id in a shape's drawing. A
part's ids get the library's name, `part` and the part's id. So two icons on one page do not
clash.

## Sanitised again when drawn

A bundle may come from anyone, so DiaDraw does not trust that it was sanitised. It sanitises each
drawing again when it draws it, on every platform.

| What                   | When the drawing is drawn                                              |
| ---------------------- | ---------------------------------------------------------------------- |
| The drawing's ids      | Get a second prefix, `lib-<alias>-<shape>-`                            |
| The library's `colors` | Only plain colours are kept: `#rgb` to `#rrggbbaa`, or a colour's name |

`colors` holds two lists, `fill` and `stroke`: the colours in the library's drawings that stand
for an element's fill and for its stroke.
