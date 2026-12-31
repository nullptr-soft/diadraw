# `name "text"` is a fact or a compartment's line by the kind

Main's compartments made `name "text"` a compartment's line, and kind facts made it a text fact
(`condition "paid"`, `alternate "AK1"`). The grammar cannot tell them apart, as it knows no
kinds, so both parse as one node and lowering decides with the kind's manifest.

- **Which one** (principles 2 and 4): on an element it is the fact when the kind (with the kinds
  it is built on) declares a fact of that name; otherwise the compartment's line when the kind
  has such a compartment, a document's kind's or one of a library lowering knows (built in or
  passed by the host); otherwise a fact when the kind declares facts, so a misspelt
  `alternat "AK1"` is the unknown-fact warning with `did you mean alternate?` and the kind's
  compartments, not a compartment error. A kind of a library lowering was not given keeps the
  compartment's line, as before facts: a binding that parses without its host's libraries does
  not turn a library's compartment lines into facts. A line has no compartments, so there it is a fact, unless the word is a
  compartment's and no fact of the line, which says it belongs on an element.
- **The manifest makes it one or the other**: `lib build` refuses a kind that declares a fact and
  a compartment of one name, with the kinds it is built on, and a shape that declares a fact
  named as a compartment of the kind it draws; a document's `kind` that declares a
  compartment named as a fact of its base is warned about, as `name "…"` would state the fact.
- **Hosts parse with their libraries**: `ParseOptions` carries the manifests a host resolved
  (`library::parse_options`), and the CLI, the editors' sessions, the language server, MCP and
  the web module pass them, so a library on disk's facts are read, resolved to ids and followed
  by a rename as a built-in library's are. A patch is parsed with the options its text was.
- **Reserved words**: an end's fact words (`navigable`, `not`, `composite`, `shared`, `owned`,
  `qualifier`) and `compartment` are clause keywords, so no fact takes their name; `attribute`
  and `method` are reserved for compatibility.
- **Facts go before `in`** (principle 5): `in` takes the names after it on its line, and an end's
  clause the end facts after it, so a fact with a word or a name written after either would be
  read as a group or an end fact (a text fact ends the list, as a compartment's line does). It is
  an error that says where to write it:
  `` `key` is a fact of er.attribute: write it before `in` ``. The printer and the patcher write
  facts before `in`, and completion offers none after it.
