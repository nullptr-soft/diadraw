# Rendering

The renderer turns a resolved view and its geometry into a picture. SVG comes first, and every other
format is made from it, so that all of them show the same thing.

```
ResolvedView + Geometry  ->  render_svg  ->  SVG  ->  display list  ->  PDF
                                              |
                                              +-->  lunasvg  ->  PNG
```

## Drawing a scene

dd::render_svg is in [svg.cpp](../render/src/svg.cpp). `SceneBuilder` does the work for one view, in
this order:

1. Find out what the nodes need from each other: who holds whom, which rows belong to a table.
2. Measure the frame round everything.
3. Draw into four layers: the back (groups, containers), note connectors, lines, the front (nodes,
   decorations).
4. Put the layers together, back to front, with the arrowheads that were used.

The layers are why a line runs over a container's fill and under a box.

Shapes are functions from a box to SVG: dd::shape_svg has the basic ones, and a library's kind can
bring a drawing of its own (dd::draw_kind).

**Measuring and drawing belong together.** dd::create_measure tells layout how large a box must be,
and lives in the same file as the code that draws it, using the same functions to wrap text. If you
change how something is drawn, check whether its size changes as well.

**Stable output.** Numbers are rounded to two decimals and printed as JavaScript prints them, and
attributes always come in the same order. The same view gives the same bytes.

## Themes and styles

What colour a box has is decided in layers, each over the one before: the theme, the look of the
kind, the document's `style` blocks (see [Which style rule wins](model.md)), and the element's own
style. A theme is itself a set of style rules, and may extend another theme
([theme.cpp](../render/src/theme.cpp)).

A view can also ask for a **notation**, such as Chen's for an entity diagram. That changes more than
looks: a line becomes a diamond between two others, and attributes become ovals outside their
entity. dd::draw_in_notation rewrites the resolved view before layout, so layout sees the diamond as
one more node.

## Text from strangers

Colours, fonts and names in a document can hold anything, including quotes and tags. Text is escaped
where it is written, and a colour that is not a colour is replaced. `attribute_safe` makes a copy of
the theme with every value made safe, and the renderer draws with that copy only.

## The display list

A PDF writer does not want to read SVG. dd::draw::DisplayList is the picture as a flat list of
commands: paths, text, pictures, clips, each with its final transform and colours.
dd::draw::display_list_from_svg makes it from the renderer's own SVG. It is not a general SVG
reader: it knows what our renderer and the libraries' drawings use. Arcs become Bézier curves,
arrowheads are copied to the ends of lines, and styles are resolved. Art it cannot express, with
gradients or filters, is passed on as a picture for someone else to draw.

## PDF

[pdf_builtin.cpp](../export/src/pdf_builtin.cpp) writes PDF without a PDF library: one page of the
size of each diagram, real curves and real text that can be searched and copied.

- **Fonts.** Inter is embedded, but only the glyphs in use. dd::exporting::TrueTypeFace::subset
  copies those outlines into a new font file, along with any parts they are composed of, and keeps
  the glyph numbers so that text need not be renumbered. Without the font file, text falls back to
  Helvetica, which every reader has.
- **What cannot be drawn.** Emoji, Chinese or a gradient need a full text and graphics engine. The
  writer lists such things as dd::exporting::PdfPicture and asks the host for pixels. A browser is
  good at that. Without an answer, it draws the nearest it can.
- **Large pages.** Readers do not accept a side longer than 14,400 units, so a larger diagram is
  drawn smaller on a page with a larger unit.

## PNG

On native builds [lunasvg](https://github.com/sammycage/lunasvg) draws the SVG to pixels. In a
browser the browser does it. Both formats sit behind small interfaces (dd::exporting::Rasterizer,
dd::exporting::PdfWriter), chosen when DiaDraw is built.
