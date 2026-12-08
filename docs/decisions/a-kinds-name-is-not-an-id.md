# A kind's name is not an id

The DSL consistency review found that one word could mean two things. With an element
`database` beside other databases, `include database` picked the element alone and
`style database` styled the element and every database, with a warning. A kind declared in the
file, a library's alias and the word `relationship` had the same clash, and a line could take an
element's id.

- **No element, line or scenario is named after a kind,** at any level of nesting, since a scoped
  view reads `shop.database` as `database`. A kind's name is a built-in kind, `relationship`,
  `async`, a kind the file declares, a kind an element or a line is written with, and the alias
  of a library the file uses. A library's own kinds need nothing more, because they are always
  written with the alias. Each clash is an error at the name that says the word is a kind and
  the item needs another name. A line named after an element is an error too, where it was a
  warning, so every name in a model belongs to one thing; such a line is read with the id its
  ends give it (`a->b`), so no model holds a line and an element of one id, `style x` and
  `route x` reach the element, and every operation's undo applies. `is_kind_name` holds the rule
  for the editor, which refuses such a rename (and a Kind field that names an element, a line or
  a scenario), and for the importers, which give such an element another id (`queue1`) where
  they used to leave its look out.
- **A kind's name picks that kind and every kind built on it,** in `include`, `exclude` and `style`
  alike: `kind store = container` is reached by `style container`, a library shape that names its
  kind (`bpmn.user_task`, built on `bpmn.task`) by its kind's block, and `kind ping = async` by
  `style relationship async`. Any other name picks the one element, line or scenario that has it.
  `kind_lineage` lists a kind and what it is built on, through the declared kinds and, where a
  caller has the libraries, through them. The earlier choice, that a block picks the kind as written
  only, kept a block's reach from depending on declarations elsewhere; one rule for every selector
  word is worth that.
- **Of two blocks for kinds in one chain, the nearer kind's wins:** `style store` over
  `style container` for a store, whatever their order. Blocks of the same rank keep the later one.
- **Two sample ids changed:** `queue` in the support ticket flow (now `triage`) and `decision` in
  the claim collaboration (now `verdict`). A word added to the built-in kinds later breaks every
  file that uses it as an id, which is one more reason to keep the base set small and add
  notations as libraries.
