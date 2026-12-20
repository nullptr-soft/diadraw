# Formatting the text

**Format Document** tidies the text of the diagram you have open: it indents every line by how
deep it sits in `{ … }` blocks and evens out the spaces between words, so hand-typed or pasted text
reads like the rest. On macOS choose **Edit ▸ Format Document**; on Windows choose
**Edit ▸ Format Document**; on Linux choose **Format Document** in the menu; in the web app choose
**Format source** in the **⋯** menu beside the **Source** heading, or in the text's right-click
menu. Everywhere the shortcut is ⇧⌥F (Shift+Alt+F), as in VS Code, where
**Format Document** works on `.draw` files too.

Formatting changes only whitespace:

- each line is indented by the indent size for every `{` it is inside, and a line that continues
  a statement from the line above one step more;
- words are one space apart, with one space around `=` and arrows, after a comma and before a
  `//` comment, and none before a comma;
- spaces at the ends of lines go (except after a string that is not closed yet), two or more
  blank lines become one, and blank lines right after a `{` or right before a `}` go.

Nothing else changes: statements stay in the order you wrote them, comments stay where they are,
and, unless you turn on [Wrap Properties](#wrap-properties), lines are never joined or split.
Text that has mistakes in it is formatted too. The lines inside a `"""` block string move along
with the line it starts on, so the description reads the same afterwards.

```
model {
customer=person "Customer"
   shop = system "Shop" {
  web = container "Web app"   classifier "React"
      }
customer->shop.web "places order"   // the main flow
}
```

becomes

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
  }
  customer -> shop.web "places order" // the main flow
}
```

Formatting is one change, so a single **Undo** (⌘Z, or Ctrl+Z) takes it back.

## Indent size

The indent size is how many spaces each level of indentation takes: 2 unless you choose another. On
macOS and Windows choose it in **Edit ▸ Indent Size**, on Linux in **Indent Size** in the menu, and
in the web app in **Indentation** in the **⋯** menu beside the **Source** heading. The app remembers it for every diagram. In VS Code,
formatting follows the editor's own tab size.

## Wrap properties

An element or a relationship with many properties, such as one imported from draw.io, makes a
long line of text. **Wrap Properties** puts each property on a line of its own, lined up under the
kind after `=`, or one indentation step in for a relationship that has no name:

```
n1_0 = process "1.0"
       shape ellipse
       tag "blue ellipse"
       prop "drawio.id" "4"
```

It wraps the element declarations and relationships in `model`, nothing else. Their properties
are `classifier`, `shape`, `tag`, `description`, `style`, `prop`, `in`, `on` and the facts their
kind has, such as `trigger` or `condition`. A class's compartment lines (`attribute …`,
`method …`) and a relationship's ends (`source …`, `target …`) always get lines of their own
when Wrap Properties is on: one indentation step in, as `diadraw format` writes them, or lined up
with the other properties when those are wrapped too.

It has five choices:

- **Never**, the default: line breaks stay where you wrote them.
- **Longer Than 80**, **Longer Than 100** and **Longer Than 120**: a statement that would be longer
  than that many characters on one line gets one property per line, and a shorter one is put back
  on one line.
- **Always**: every statement with two or more properties gets one property per line, and one
  with a single property stays on one line.

A statement keeps its own line breaks when a comment or a `"""` block string sits among its
properties, and when moving them would change how DiaDraw reads it. In text with mistakes, a
mistake can stop wrapping in the whole `model { … }` block it affects until it is fixed. A `//`
comment at the end of a statement does not count towards its length.

On macOS and Windows choose it in **Edit ▸ Wrap Properties**, on Linux in **Wrap Properties** in
the menu, and in the web app in **Wrap properties** in the **⋯** menu beside the **Source** heading. Like the indent size, the app remembers
it for every diagram. **Never** and VS Code's **Format Document**, which does not wrap, keep the
lines but indent each wrapped property one step in, as any line that continues a statement.

`diadraw format` on the command line is a different tool: it rewrites the file in DiaDraw's one
canonical layout from the diagram itself, so it puts statements in its own order and drops
comments.
