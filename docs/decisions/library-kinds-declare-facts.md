# Library kinds declare facts

What a BPMN event is triggered by, whether a task loops or which flow is the default one are
`prop "bpmn.*"` strings the core reads by name. A library kind can now declare them as `facts` in
its manifest (a list of `values`, or a type: `bool`, `text`, `element`, `elements`; an optional
`default`), and a declaration states each as a clause: `trigger message`, `condition "paid"`,
`party buyer party seller`.

- **Why** (principles 1, 2 and 6): as for members, a key in a string is invisible to the language.
  A fact is a clause the editor completes, checks against the kind and patches alone, and an
  element fact is a reference a rename follows. The library, not the core, says which facts a
  kind has, so a library on disk adds its own without a change to the grammar.
- **One value a clause; an `elements` fact repeats** (principle 5): `party buyer party seller`,
  as `tag` and `classifier` repeat. An edit of one value touches one clause. The parser reads a
  bare `name value` as a fact without a manifest; `name "text"` it cannot tell from a
  compartment's line, which lowering decides by the kind (below).
  A fact's name is any identifier that is not a clause
  keyword or a style key. On a line of its own facts are read as long as the line
  goes on with clauses, as other clauses are, so a wrapped `party a party b` and a clause the
  editor appends after it both parse; a line that reads as a statement is one (`b person "B"`,
  and `b person` when no fact is close to `b`, are a declaration missing its `=`). A name that
  ends its line after a head is a fact cut short, which says what value it needs.
- **Facts are not looks** (principles 1 and 3): a style key is never a fact name (`lib build`
  refuses one), and a style key written as a clause is always the error that points to a style
  rule, whichever library the kind is from. That is why the BPMN choreography's participants are
  `party`, not `participant`, the lifeline head's style key. Every style key is reserved for
  every item, an element's and a line's alike, as a style rule takes the keys of both lists: a
  line fact `bold` would be a fact in `r = a -> b bold true` and a look in `style r { bold true }`.
  The cost: a style key the core adds later makes a
  library fact of that name invalid, so a new style key checks the libraries in use first.
- **Unknown facts and values are warnings, missing elements errors** (principle 4): the warning
  lists the facts or the values the kind takes, with the closest one, and the element still
  lowers. Lowering checks the facts of the built-in libraries and of the libraries a host passes
  it (`ParseOptions`, in the next section). A `prop` whose key is a fact of such a kind warns with
  the clause to write (principle 2). Lowering
  looks for `prop` clauses only when a library the document uses declares facts, so a kind that
  takes its facts from a dependency's kind misses this hint; it is only a hint, and checking
  every item's `prop` clauses cost BPMN imports a tenth of their parse time.
- **A plain line's facts** come from the manifest's `plainRelationship`, of the library its source
  element's kind is from: `review -> done default true` is a default flow without a kind on the
  line. Requiring a kind on every line that states a fact would make `-[bpmn.flow]->` a second
  spelling of the plain sequence flow (principle 2) and cost words (principle 7). Taking the
  source's library means reversing a line between two libraries can change its facts; the
  message for an unknown fact on a plain line says where its facts come from.
- **Not done**: the BPMN importer and export writing and
  reading them, and the `prop "bpmn.*"` keys becoming errors that show the clause are separate
  changes that build on this one. The WinUI app's inspector got its Facts field with the
  inspector itself.
