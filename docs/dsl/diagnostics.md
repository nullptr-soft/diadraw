# Diagnostics

Parsing never throws. A mistake gets a message, and the rest of the file is still read.
`diadraw check file.draw` prints the messages as `file:line:column: error|warning: message`:

```text
shop.draw:4:8: error: Unknown element "biling"; did you mean billing?
shop.draw:9:11: warning: Unknown style key "fil"; did you mean fill?
```

Lines and columns are 1-based. Columns count UTF-16 code units, as editors do.

This chapter has the errors. [Warnings](warnings.md) has the warnings and the notation check.

## How the parser recovers

The parser recovers from syntax errors on its own. A statement that does not parse is marked, and
input is skipped up to the end of its lines (see
[Lines and statements](syntax.md#lines-and-statements)). The rest of the file still lowers.

A line that starts a top-level statement (`view v {`, `style …`) inside a block ends that block.
A missing `}` then costs one message, and the next block still parses.

## Syntax errors

Each syntax error says what the parser expected and what it found:
`Expected an element kind after =, such as container, found "}"`. Skipped input is quoted once and
whole: `Unexpected text "Handles orders"`. A line gets one syntax error, for its first mistake.

### Habits from other languages

Habits from other languages get a hint that shows what to write:

| Written                                                                                          | The hint shows                                          |
| ------------------------------------------------------------------------------------------------ | ------------------------------------------------------- |
| A colon before a label: `a -> b: "calls"`                                                        | `a -> b "label"`                                        |
| A `#` comment                                                                                    | `//` and `/*`                                           |
| `fill #fff` in a style block                                                                     | The colour in quotes: `fill "#438dd5"`                  |
| `fill: "#fff"` in a style block                                                                  | The key and its value without a colon                   |
| Commas in a list: `include a, b`                                                                 | `include a b`                                           |
| `person a "A"`                                                                                   | `a = person "…"`                                        |
| `tech` or `technology`                                                                           | `classifier`                                            |
| A hyphen in a name: `my-app`                                                                     | `my_app`                                                |
| `<-` or `--` for an arrow                                                                        | `b -> a` for `a <- b`                                   |
| `a -> b -> c`                                                                                    | Each `->` on its own line                               |
| `a -> b` outside `model`                                                                         | That elements and relationships go inside `model { … }` |
| A view title: `view v "Title" {`                                                                 | `text "Title"` in the view                              |
| `layout layered right`                                                                           | `layout layered direction right`                        |
| A frame that ends with `end`                                                                     | Braces: `alt "ok" { … } else "failed" { … }`            |
| A clause other than the title and `description` in the head of `model`: `model "Shop" tag "x" {` | That the head takes a title and a description only      |
| A second string in the head of `model`: `model "Shop" "About" {`                                 | The `description` to write                              |
| A look written in an element's body: `a = process { fill "#f00" }`                               | A style rule: `style a { fill "#f00" }`                 |

### The line rules

A line that breaks [the line rules](syntax.md#lines-and-statements) says which:

| The line                                                  | The message says                                                                                                                        |
| --------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------- |
| Holds a second statement                                  | `a line holds one statement: start the next one on a line of its own`. In a list it names the word: `start layout on a line of its own` |
| Is indented under a statement that does not go on with it | To write the line at the statement's indentation                                                                                        |
| Is a clause written under its statement without an indent | `a clause goes on a line indented under its statement`                                                                                  |

### A look on a declaration

A `shape` or `style "…"` on a declaration is an error:

| Written on                                                                   | The error                                                                                                            |
| ---------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------- |
| An element, or a line with a name                                            | Names the block to write instead, `style ID { shape X k v … }`, reading the string's `k=v` and CSS-like `k: v` parts |
| A line without a name                                                        | Says to name the line first                                                                                          |
| A note, text, box or arrow                                                   | Shows the decoration's own block: `{ fontSize 18 bold true }`                                                        |
| The declarations of a file imported from draw.io when looks were still there | Is reported once, for all of them                                                                                    |

## Model errors

Model errors come from the core operations and from reference resolution, at the offending span.

### Names

- An unknown element, with the element the name likely misspells, or how to declare it.
- An unknown relationship in `route` and `connector`.
- A duplicate id.
- An element, line or scenario named after a kind.
- A line named after an element.

### Ports and containers

- A port outside an element, or with children of its own.
- An element inside, or `in`, one
  [that can't contain others](what-can-contain-other-elements.md).

### Removed spellings

| Written                                  | The error shows                         |
| ---------------------------------------- | --------------------------------------- |
| The removed `port http north` clause     | The child to write, and its style block |
| The removed `use` line                   | The `import` to write                   |
| An old name of a built-in library's kind | The new one                             |

### Imports

- A bad library name in an `import`.
- A repeated alias, or an alias `tag` or `relationship`.
- An `as` on a file's `import`.

The following are errors at the import's path (see
[Models in several files](models-in-several-files.md)):

- An `import` of a file that cannot be read, or that comes back to its own file.
- A name declared in two files.
- An error inside an imported file.

A name that the importing file declares as well is an error at its declaration there. An imported
element named after one of the importing file's kinds is an error at the import's path.

### Arrows in a view

An arrow in a view (`memo -> api`) is an error:

- When it is written with anything but `->`. For `<->` the error shows `{ startArrow classic }`.
- When both its ends are elements. The error shows the relationship to write.
- When it joins a thing to itself.
- When an end names another arrow, a line, or neither a decoration of the view nor an element.

An end that is an element the view does not draw is a warning (see
[Arrows](decoration-arrows.md)).
