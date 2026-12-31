# Your own themes

A document declares a theme with a body, and picks it like a built-in one:

```
theme brand extends dark {
  background "#101418"
  fontFamily "IBM Plex Sans, sans-serif"
  style * { fill "#1e293b" }
  style person { fill "#08427b" stroke "#052e56" fontColor "#ffffff" }
  style tag "external" { fill "#444444" }
  style relationship { stroke "#9aa5b1" fontColor "#cbd5e1" }
}

theme brand
```

## What it extends

`extends` names a built-in theme, another declared theme or a library's. Without it the theme
starts from `default`. Each theme changes only what it sets.

Libraries ship themes too (see [The manifest](../libraries/manifest.md)). With
`import "acme-brand@^1" as acme`, `theme acme:corporate` picks one and
`theme mine extends acme:corporate { … }` builds on it.

## Theme keys

| Key                        | What it sets                                                                       |
| -------------------------- | ---------------------------------------------------------------------------------- |
| `background`               | The background                                                                     |
| `fontFamily`               | The font                                                                           |
| `fontSize`                 | The text size where no rule sets one. A rule's `fontSize` wins for what it reaches |
| `smallFontSize`            | The size of small text, such as a line's label                                     |
| `boundary`, `boundaryText` | Container and group frames, and their text                                         |
| `surface`                  | Activations and hollow arrowheads                                                  |
| `dividerFill`              | The fill behind a divider's label in a sequence diagram                            |
| `labelText`                | Labels outside a shape                                                             |

`background`, `boundary`, `boundaryText`, `surface`, `dividerFill` and `labelText` take
[a colour](styles-and-themes.md#colours), as a style block's colour keys do.

## Rules

Everything else in a theme is `style` rules, written as the document's are:

| Rule                                                           | What it styles                  |
| -------------------------------------------------------------- | ------------------------------- |
| `style *`                                                      | Every element                   |
| `style person`, `style uml:class`                              | A kind, a library's too         |
| `style tag "external"`                                         | A tag                           |
| `style relationship`                                           | Every line                      |
| `style relationship uml:inherits`                              | A relationship kind             |
| A tag after `*`, a kind, `relationship` or a relationship kind | Those of them that have the tag |
| `style note`                                                   | The note decorations too        |

A theme serves any document, so its rules name kinds and tags, and it colours what the document
draws:

| In a rule                                               | What happens                                 |
| ------------------------------------------------------- | -------------------------------------------- |
| An element's id or a line's name                        | An error                                     |
| `shape`                                                 | An error                                     |
| `labelAt`, or a line's `align` and `verticalAlign`      | A warning: where labels go is the document's |
| A kind no element, declaration, library or built-in has | A warning, as in the document                |

A theme's rules are indented. A `style` at the start of a line ends a theme whose `}` is missing,
as it does in the document.

## Where its rules come

A theme is the lowest layer of a drawing's look, and only its tag rules, but `external`'s, go
higher. [Which style wins](which-style-wins.md#where-a-themes-rules-come) has the order, and what
it means for a label outside its shape.

## Removed spellings

`node kind { … }`, `edge` and `edgeText` were the spelling before rules. Each is an error that says
which rule to write:

| Was                   | Write                                |
| --------------------- | ------------------------------------ |
| `node default { … }`  | `style * { … }`                      |
| `node external { … }` | `style tag "external" { … }`         |
| `node person { … }`   | `style person { … }`                 |
| `edge`                | `style relationship { stroke … }`    |
| `edgeText`            | `style relationship { fontColor … }` |

## What is reported

| Written                     | What happens |
| --------------------------- | ------------ |
| An unknown key              | A warning    |
| An unknown `extends` target | A warning    |
| A name declared twice       | An error     |
| A built-in theme's name     | An error     |
| An `extends` cycle          | An error     |

A theme that cannot be resolved draws as `default`.
