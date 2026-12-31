# Lines and statements

DiaDraw is line-oriented. Where a statement ends is told by lines and their indentation, never by
the words that come next. So a line means the same thing whatever is written around it, whether a
person wrote it or the canvas did, and an error stays on the line that has it.

This page explains each rule with examples. The short form is in
[Lexical rules and grammar](syntax.md#lines-and-statements).

In this page a _line_ is a line of text. Elsewhere in the docs a relationship is often called a
line too, because it is drawn as one.

| Rule | In short                                                                                                                                                                      |
| ---- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 1    | [A statement ends with its line.](#1-a-statement-ends-with-its-line) Blank lines and lines holding only comments don't end it                                                 |
| 2    | [A line indented deeper continues the statement.](#2-a-deeper-line-continues-the-statement) Any other line starts a new statement. A tab and a space each count as one column |
| 3    | [A `{` opens a block, and each line inside it is a statement of its own.](#3-blocks) A line that starts with `{` continues the statement above it, at any indentation         |
| 4    | [A line holds one statement.](#4-one-statement-to-a-line) The exception is a look's `key value` entries                                                                       |
| 5    | [A block string is one string.](#5-a-block-string-is-one-string)                                                                                                              |
| 6    | [Lists, an end's facts and the steps that end in a name end with their line.](#6-what-ends-with-its-line) On its line, every word after `include` or `exclude` is a name      |

## 1. A statement ends with its line

Each statement starts on a line of its own, and the end of that line ends it:

```
model {
  customer = person "Customer"
  shop = system "Shop"
  customer -> shop "places orders"
}
```

There are three statements in the `model` block, one to a line. Nothing more is needed between
them: no `;`, no comma, no keyword.

Because the line ends the statement, a clause written on the next line, at the same indentation,
is not part of it. It is read as a statement of its own, and the error says how to fix it:

```
model {
  api = container "API"
  db = database "Orders"
  api -> db "reads"
  classifier "SQL"          // error: a clause goes on a line indented under its statement
}
```

A blank line, or a line that holds only a comment, is not a statement and doesn't end one,
whatever the comment's indentation. The statement goes on at the next line that has words on it,
if that line is indented deeper (rule 2):

```
model {
  api = container "API"
    // what it does

    description "Takes orders"
}
```

## 2. A deeper line continues the statement

A line indented deeper than the line its statement starts on continues that statement. That is how
a statement with many clauses is written over several lines:

```
model {
  web = container "Web app"
    classifier "React"
    description "Serves the shop's pages"
    tag "public"
  db = database "Orders"
}
```

`classifier`, `description` and `tag` are indented under `web = …`, so they are clauses of `web`.
`db = …` is back at the statement's indentation, so it starts a new statement.

The depth is compared with the line where the statement _starts_, not with the line above. Every
continuation line only has to be deeper than the first line, so these lines may line up however
you like:

```
import "uml"

model {
  order = uml:class "Order"
     attribute "id: UUID"
       attribute "total: Money"
    method "pay()"
}
```

The other side of this rule: a line indented under a statement always goes on with it. A line
that was meant as a statement of its own, but is indented by accident, is read as part of the
statement above. It is then an error, which says to write it at the statement's indentation:

```
model {
  api = container "API"
    db = database "Orders"  // error: a line indented under a statement goes on with it
}
```

### Tabs and spaces

A tab counts as one column, and so does a space. An editor may draw a tab as wide as four spaces,
but the rules still count one column for it.

So in this text, where the first line inside the block is indented with one tab and the second
with two spaces, the second line is the deeper one. `→` stands for a tab and `·` for a space:

```
model {
→api = container "API"
··db = database "Orders"  // error: … goes on with it … (a tab counts as one column, as a space does)
}
```

Indent with tabs or with spaces, not both. When the lines an error compares mix them, the error
says so: "a tab counts as one column, as a space does". [Format source](../guide/formatting.md)
indents every line the same way.

## 3. Blocks

A `{` opens a block, and the block goes on to the matching `}`. Each line inside a block is a
statement of its own, whatever its indentation compared with the line of the `{`:

```
model {
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders"
  }
}
```

`web` and `db` are indented under `shop = …`, but they are inside its block, so they are statements
of their own, not clauses of `shop`.

Blocks can be nested at most 500 levels deep, the `model` block included.

Inside the block, rules 1 and 2 apply again. Each statement there may go on over lines indented
deeper than its own first line:

```
model {
  shop = system "Shop" {
    web = container "Web app"
      classifier "React"
    db = database "Orders"
  }
}
```

`classifier "React"` is a clause of `web`, and `db` starts the next statement in the block.

### Clauses go before the block

A statement's clauses come before its `{`. They may go over lines indented under the statement,
and the `{` may then start a line of its own:

```
model {
  shop = system "Shop"
    description "Sells things"
  {
    web = container "Web app"
  }
}
```

After the block's `}`, the statement is over: a line indented under it is an error.

### A `{` on a line of its own

The `{` usually goes at the end of its statement's line. It may also start a line of its own,
which then continues the statement above at any indentation. The canvas writes a block this way
when a comment ends the statement's line:

```
model {
  shop = system "Shop"   // the store
  {
    web = container "Web app"
  }
}
```

A line that starts with `{` is the only line that continues a statement without being indented
deeper.

### A statement on the `{` line

A short block may be written on one line. The statement after the `{` ends with that line:

```
model {
  shop = system "Shop" { web = container "Web app" }
}
```

Unless the next line starts with `{` (which opens that statement's own block), a line indented under
it is a statement of its own in the same block, not one of its clauses. To give the statement
clauses on more lines, start it on a line of its own. A clause under it is an error:

```
model {
  shop = system "Shop" { web = container "Web app"
    description "Serves pages" }   // error: a statement after a { on its line ends with that line
}
```

## 4. One statement to a line

A line holds one statement. A second statement on the same line is an error:

```
model {
  api = container "API" db = database "Orders"   // error: a line holds one statement
}
```

The one exception is a look: a `style` block, a `kind` block, a decoration's `{ … }` and the
entries of a `theme` block. Their entries are `key value` pairs, not statements, so several may
share a line:

```
style tag "draft" { fill "#ffffff" dashed true }
```

A theme's `style` rules are statements, though, so each takes a line of its own inside the theme:

```
theme paper {
  background "#fdfdf8"
  style * { fill "#ffffff" stroke "#333333" }
  style tag "external" { fill "#eeeeee" }
}
```

A `style` rule after a theme entry or another style rule on the same line is an error: "a style rule
goes on a line of its own".

## 5. A block string is one string

A block string, between `"""` and `"""`, is one string. Its lines are part of the string, not lines
of the statement, so their indentation doesn't matter to the line rules. The statement goes on
after the closing `"""`:

```
model {
  api = container "API" description """
Takes orders
  and payments
"""
    tag "core"
}
```

`tag "core"` is indented under `api = …`, so it is a clause of `api`.

The indentation the string's lines share is dropped from the text, and the rest is kept: see
[Block strings](syntax.md#block-strings). A block string without its closing `"""` is an error:
`Unclosed block string: end it with """`.

## 6. What ends with its line

Inside a statement, these end with their line: a list of names, an end's facts, a step that ends
in a name, and the name after `on`.

[What ends with its line](line-ends.md) has each of them, with examples and the errors. It also
has the rule for
[words after `include` or `exclude`](line-ends.md#every-word-after-include-or-exclude-is-a-name).

## Formatting

[Format source](../guide/formatting.md), which VS Code calls Format Document, follows these rules,
and never moves a line from one statement to another. [Formatting](syntax.md#formatting) says how
it indents a line that continues a statement, a line that starts with `{` and a comment.

Text that has mistakes in it is formatted too. Where indenting it would change what it says, every
line keeps the indentation you gave it.

## The errors, in short

| What was written                                                           | What the error says                                   |
| -------------------------------------------------------------------------- | ----------------------------------------------------- |
| A clause at the statement's indentation                                    | a clause goes on a line indented under its statement  |
| A statement indented under another, or a line indented under a block's `}` | a line indented under a statement goes on with it     |
| Two statements on one line                                                 | a line holds one statement                            |
| A `style` rule after a theme entry or another style rule on its line       | a style rule goes on a line of its own                |
| A clause under a statement written after `{` on its line                   | a statement after a { on its line ends with that line |
| A block nested more than 500 levels deep                                   | Blocks can be nested at most 500 levels deep          |
| A block string without its closing `"""`                                   | Unclosed block string: end it with """                |
| Indentation that mixes tabs and spaces (with one of the above)             | a tab counts as one column, as a space does           |

The errors of rule 6 are in [What ends with its line](line-ends.md#the-errors-in-short).

More about the diagnostics is in [Diagnostics](diagnostics.md).
