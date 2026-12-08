# A relationship kind's rule starts with `relationship`

`style async { … }` and `style uml.inherits { … }` restyled a relationship kind with the same bare
word an element kind or an element's id takes, so the reader of a style block had to know which
kinds were relationships to tell what a rule reached.

- **A rule for a relationship kind is `style relationship <kind> { … }`.** It reaches the kinds
  built on it, as an element kind's rule does, and it can take a tag
  (`style relationship async tag "legacy"`). The selector says what it styles (principle 3) and a
  relationship's rules all start with the same word (principle 2).
- **The bare spelling is an error that shows the new one.** No old spelling is kept: the files
  are few and the error says what to write.
- **A line's name stays a bare selector** (`style calls { … }`), as an element's id does: a name
  picks one item, and `relationship` before a name that is not a kind is a warning.
- **A library's relationship kind is checked against the library,** as its element kinds are: a
  kind the library does not have is a warning with the closest one, and an element kind after
  `relationship` is a warning too. The core checks the built-in libraries; the command line, the
  language server, MCP and the C interface check a library on disk once it is resolved, with the
  same checks and the bare spelling an error too. The desktop apps show no library warnings yet.
- **No kind, element, line or scenario may be called `tag`,** as none may be called
  `relationship`: both words are keywords in a selector, so no rule could name it. Nor may a
  library's alias, or no rule could name the library's kinds.
