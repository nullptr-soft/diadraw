# A reference can start at the top level

A name resolves from the innermost block outwards, so inside `shop { … }` an element `shop.db`
hides a top-level `db`: no name written there reached it. A canvas edit that had to write such a
reference (a reconnect onto the top-level `db`, a rename or a move that gave an element the name,
a new element that took it) printed the whole file again or was refused.

- **A `.` before a name reads it from the top level,** wherever it is written: `.db` is the
  top-level `db` and `.shop.db` is `shop.db`, from any element's body, scenario or scoped view.
  Andriy chose the leading dot over `model.db` (December 2026): it is the shortest form, and the
  dot keeps its one meaning of a path through the elements, here starting at the root. `model`
  stays only the model block's keyword.
- **The `.` touches the name, and no name comes right before it.** `g.db` is one name and
  `g .db` is two, so an `in` list or a step's list of participants can hold an anchored name after
  another (`in g .db`). A space after the dot (`. db`) is not an anchor.
- **It works wherever an element is named:** a line's ends, `on`, `in`, a fact's element, a
  scenario's steps (`web -> .db`, `activate .db`) and a view's selectors, hints, routes and
  decorations. A style block names an element by its whole id, and takes no dot; nor does a
  theme, a notation, a shape or a line's kind, which name no element: each is an error that says
  so. A view's `of` is read from the top level already, so a dot there changes nothing.
- **It is written only where nothing shorter reaches the element** (principle 7). `name_in_scope`
  and the patcher's `reference_to` try the shortest tail of the id first and anchor the id only
  when every tail resolves to something else, or reads as a keyword where it stands (a clause's
  word after an `in` list's first group, `lost`, `found` and `new` in a step). A view prints an
  element by its whole id as before, anchored only when that id reads as another element from the
  view's scope (`.db` in a view of `shop` that has a `db`).
- **Edits that used to refuse or reprint now patch in place** (principle 5): a reconnect writes
  `web -> .db`; a rename, a move into a container and an added element write each reference their
  name would hide from the top level; and an `in` list writes a later group named like a clause
  (`source`) as `.source`. So `membership_problem` no longer refuses two top-level groups named
  like clauses or a group whose longer names are taken, a group renamed to a clause's word is no
  longer refused, and the model keeps an element's groups in the order given instead of moving a
  clause-named one first (`put_clause_word_first` is gone). A move is still refused when a view
  names a scenario inside the moved element.
- **No file written so far changes meaning.** A leading `.` was a syntax error before, and `a.b`
  and `a . b` read as they did; only `a .b`, a space before the dot and none after it, now reads
  as two names. No file in the repository and nothing DiaDraw writes had that spacing. A statement
  that starts with `.` starts a line (or follows a body's `{`), so `web -> g .db`, and
  `web -> g .db -> x`, is an error that shows `g.db`; in a list (`in g .db`) the two names are
  what the printer itself writes, so they read without a message. Before 1.0.0
  (principle 9) this is a change of spelling, recorded here.
