# Formatting the text

**Format source** tidies the text of the diagram you have open. It indents every line by how
deep it sits in `{ … }` blocks and evens out the spaces between words, so hand-typed or pasted
text reads like the rest.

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

## Where to find it

| In                              | Choose                                                                                                                           |
| ------------------------------- | -------------------------------------------------------------------------------------------------------------------------------- |
| The web app and the desktop app | **Edit ▸ Format source**, or **Format source** in the **⋯** menu beside the **Source** heading or in the text's right-click menu |
| VS Code                         | **Format Document**, which works on `.draw` files too                                                                            |
| All of them                     | The shortcut ⇧⌥F (Shift+Alt+F). In VS Code on Linux it is Ctrl+Shift+I                                                           |

Its three settings are in the **⋯** menu beside the **Source** heading, and the app remembers
them for every diagram. In VS Code, open **Settings** and search for `diadraw.format`.

| Setting              | Choices                                   | Unless you choose | In VS Code                                                   |
| -------------------- | ----------------------------------------- | ----------------- | ------------------------------------------------------------ |
| **Indentation**      | 2, 3, 4 or 8 spaces                       | 2 spaces          | The editor's own tab size, up to 8 spaces                    |
| **Wrap properties**  | Never, Longer Than 80, 100 or 120, Always | Never             | **Wrap Properties**: `never`, `80`, `100`, `120` or `always` |
| **Group statements** | On or off                                 | Off               | **Group Statements**                                         |

## What it changes

Formatting changes only whitespace.

| What                              | After formatting                                                                                         |
| --------------------------------- | -------------------------------------------------------------------------------------------------------- |
| A line                            | Indented by the indent size for every `{` it is inside                                                   |
| A line that continues a statement | One step more than the line its statement starts on                                                      |
| A comment on a line of its own    | Indented as the line below it, or before a `}` as the block's statements                                 |
| A `{` that starts a line          | Indented as its statement                                                                                |
| Words                             | One space apart: one around `=` and arrows, after a comma and before a `//` comment, none before a comma |
| The end of a line                 | Its spaces go, except after a string that is not closed yet                                              |
| Blank lines                       | Two or more become one, and those right after a `{` or right before a `}` go                             |

Which lines continue a statement is read from the text as you wrote it, by the
[line rules](../dsl/lines.md). A line indented deeper than the line its statement starts on
stays one step deeper, so formatting never moves a line from one statement to another.

Nothing else changes:

- Statements stay in the order you wrote them, unless you turn on
  [Group statements](#group-statements).
- Comments stay where they are.
- Lines are never joined or split, unless you turn on [Wrap properties](#wrap-properties).
- The lines inside a `"""` block string move along with the line it starts on, so the
  description reads the same afterwards.

Text that has mistakes in it is formatted too. Where indenting it would change what it says,
every line keeps the indentation you gave it.

## Indent size

The indent size is how many spaces each level of indentation takes. The **Tab** key in the text
uses it too:

| Key                                       | In the text                                                                            |
| ----------------------------------------- | -------------------------------------------------------------------------------------- |
| **Tab**                                   | Writes spaces up to the next indentation stop, or indents the selected lines one level |
| **Shift+Tab**                             | Takes a level off                                                                      |
| **Tab** while the completion list is open | Accepts the selected item                                                              |
| **Esc**, then **Tab**                     | Moves the focus out of the text                                                        |

## Wrap properties

An element or a relationship with many properties, such as one imported from draw.io, makes a
long line of text. **Wrap properties** puts each property on a line of its own, lined up under
the kind after `=`, or one indentation step in for a relationship that has no name:

```
n1_0 = process "1.0"
       tag "blue ellipse"
       prop "drawio.id" "4"
```

| Choice                                                       | A statement gets one property per line                                                               |
| ------------------------------------------------------------ | ---------------------------------------------------------------------------------------------------- |
| **Never**, the default                                       | Never: line breaks stay where you wrote them                                                         |
| **Longer Than 80**, **Longer Than 100**, **Longer Than 120** | When it would be longer than that many characters on one line. A shorter one is put back on one line |
| **Always**                                                   | When it has two or more properties. One with a single property stays on one line                     |

It wraps the element declarations and relationships in `model`, nothing else. Their properties
are `classifier`, `tag`, `description`, `prop`, `in`, `on` and the facts their kind has, such as
`trigger` or `condition`.

A class's compartment lines (`attribute …`, `method …`) and a relationship's ends (`source …`,
`target …`) always get lines of their own when wrapping is on. They go one indentation step in,
as `diadraw format` writes them, or line up with the other properties when those are wrapped
too.

Some statements are not wrapped as you might expect:

- A statement keeps its own line breaks when a comment or a `"""` block string sits among its
  properties, and when moving them would change how DiaDraw reads it.
- In text with mistakes, a mistake can stop wrapping in the whole `model { … }` block it
  affects until it is fixed.
- A `//` comment at the end of a statement does not count towards its length.
- **Never** keeps the lines but indents each wrapped property one step in, as any line that
  continues a statement.

## Group statements

**Group statements** puts the statements of every `model { … }` block, and of every element's
`{ … }` block in it, in groups: the elements first (with `group` blocks), then the
relationships, then the scenarios. One blank line goes between two groups.

```
model {
  customer = person "Customer"
  customer -> shop "places order"
  shop = system "Shop"
}
```

becomes

```
model {
  customer = person "Customer"
  shop = system "Shop"

  customer -> shop "places order"
}
```

Within a group, the statements keep the order you wrote them and the blank lines you put between
them. The rest follows these rules:

- A statement takes its comments along: those between it and the statement before it, and a
  comment at the end of its last line.
- Comments after the last statement of a block stay at its end.
- Views, styles and themes are not grouped, and nor is the order of the blocks in the file.

The diagram stays the same, so a block keeps its order when grouping it would change the
drawing. That is when a relationship would move past an element whose own `{ … }` block has
relationships: DiaDraw draws relationships in the order of the text, so the later one goes on top.

The element's own block is still grouped. A block that does not parse, that has two statements
on one line, or whose `}` follows a statement on its line, keeps its order too.

## On the command line

`diadraw format` is a different tool. It rewrites the file in DiaDraw's one canonical layout
from the diagram itself, so it puts statements in its own order and drops comments.
