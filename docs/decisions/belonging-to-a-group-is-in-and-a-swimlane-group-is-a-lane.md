# Belonging to a group is `in`, and a swimlane group is a lane

UML has groups that cut across the tree of elements: an activity's partitions, an interruptible
region, a generalization set. An action belongs to its partition and to its region at once, and
an activity's partitions can run in two dimensions. Nesting cannot say that, since an element has
one parent. `in finance europe` on an element or a line names the groups it belongs to, and the
element stays where it is declared.

- **Why a clause and not nesting** (principles 1 and 2): the tree is where an element is declared
  and what its id is; `in` is what it belongs to besides. `group "Build" { … }` stays what it was,
  a way to group declarations, and is not used for this: it nests, and it gives one group each.
- **A reference, as `on` is**: it resolves from the innermost scope out, declared before or
  after, and a rename rewrites it. Unlike `on`, it names elements only, never a line, and never a
  port, which holds nothing; a port is in no group either (its owner can be). It cannot name the
  element itself, what contains it or what it contains. On a line it is printed on the head,
  above the `source` and `target` lines, since it is about the whole line. Removing a group takes
  it off its members rather than removing them: a partition's actions still mean something
  without it.
- **The text reads back** (principles 4 and 5): after the first group, another clause's word or
  an end's fact (`tag`, `source`, `shared`) ends the list, as everywhere else in a declaration. So
  a top-level group named like that is written first. A nested one has a longer path with a `.`,
  which no clause goes on with, so after the first group the printer writes it by the shortest
  such path that reads back to it there (`g.source` from `p`), a rename by its full id, and it
  keeps its place. When an element in the member's scope takes every such path (`p.s.p.source`
  hides `p.source`), the model refuses the group after the first one and says to write it first:
  only one group can be first, so it is not moved there silently. Beside a top-level group named
  like a clause, which takes the first place, such a group cannot be written at all, and the model
  says to rename one of them. An edit elsewhere that would make an element's text read another
  group or another `on` (a rename or an added element that hides it) is refused when the text is
  written, rather than the text and the model silently disagreeing. A line needs no such check: a
  line the patch cannot keep is reprinted at the top level, where its groups are written by their
  full ids and read back. Only a message end reads `lost` and `found` as keywords (and `new`
  before a name), so an `in` list and `on` write such a name bare. When no name at all reads back
  to a group from the member's scope, the model refuses it in any place and says to rename it or
  what takes its name; an `on` the text could no longer write is refused when the text is
  written, the same way. The model refuses two top-level groups named like that, of which only
  one could be written, and a rename that would put a top-level one after the first group, which
  the text could not keep without rewriting the clause. The model keeps a top-level such
  group first, where the text writes it, so the model agrees with the text; undo keeps that order,
  so it may differ from the order a JSON model gave. Writing such a group second is an error that
  says to write it first when an element has that name; otherwise the clause's own message
  stands.
- **The group's shape decides how it is drawn**, not a new keyword: in a `layered` view a group
  drawn as `swimlane` is a lane, any other is a box around its members. So `kind partition = group
{ shape swimlane }` makes partitions lanes, and the uml library's kinds can say the same.
- **Lanes in the layered engine**: lanes sharing a member cross, and the lanes are 2-coloured: one
  colour runs across the flow (each lane a band of positions), the other along it (each lane a band
  of layers, kept apart by separator nodes in the layering). A lane's band is shifted whole, so
  the order the crossing minimisation found stays inside each lane. Lanes that cannot be
  2-coloured (three lanes that each share a member with the other two) cannot all be lanes: of
  two crossing lanes of one colour, the one declared later is drawn as a box round its members.
  The rule depends on the order the groups are declared, never on how a member lists them, and
  every member still sits inside each of its groups (principles 4 and 5).
- **Scenario steps**: a sequence diagram's remaining constructs are steps of the scenario, each a
  keyword of its own: `destroy`, `-> new`, `lost` and `found`, `[` and `]` gates, `coregion`,
  `continuation`, `invariant`, `time`, `duration`, `sent before got`, and the `seq`, `strict`,
  `neg`, `assert`, `ignore` and `consider` frames. Constraints name messages, so a message can be
  named (`sent = a -> b`); a name not found in the scenario, or an element's or a scenario's
  name, is an error.
  - **Why keywords of their own** (principle 2): each is a construct UML gives its own meaning,
    and none had a way to be written. `coregion` is not `par`: `par` frees whole messages on every
    lifeline they touch, and a coregion frees only the events on its one lifeline, so in
    `coregion over b { a -> b "1"  a -> b "2" }` a's sends keep their order, which `par` cannot
    say.
  - **A general ordering is `sent before got`**, not `order sent before got` as the proposal
    sketched: `order a b` is a view's placement hint, and one word for an order in space and one
    in time is what principle 3 rules out.
  - **`seq` beside `group`**: `group` is PlantUML's unlabelled frame with no operator; `seq` is
    UML's weak sequencing operator, which says the default out loud. Both stay, for import and
    for what a reader of a UML diagram expects; the owner is asked to confirm this in the pull
    request.
  - **Steps are checked in the order they are written** (principle 4), a frame's branches
    included: a step on a participant before `new` creates it or after `destroy`, a second
    `destroy`, a coregion message off its lifeline, and an `else` on `neg`, `assert`, `ignore` or
    `consider` are each an error, since each would otherwise draw something other than what was
    written. The model operations refuse the same, so what the canvas or a tool adds always
    prints and reads back.
  - **A message is not named after a word that starts a step** (principle 3): `activate before
got` would otherwise read as an activation or as an ordering, by which way the parser tries
    first. The words that start a step are reserved as message names, so each line has one
    reading, and an element cannot take a message's name in its scope either, since a
    constraint naming the message would read as the element.
  - **A step that ends in a single name has it on the line of the word before it** (principle
    5), as `new` does: `activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`
    and `sent before` with nothing after them are a syntax error, rather than taking the first
    word of the next line as the name and reporting a wrong message there. The error is placed
    where the name is missing, at the start of the next line, as every missing piece is. The
    steps that end in a list of participants (`note … over`, `ref … over`, `continuation`,
    `invariant`, `coregion over`) are not covered yet and are left for a follow-up.
  - **The PlantUML importer** writes `create`, `destroy`, `[-> a`, `a ->]`, `-> a` and `a ->` as
    `new`, `destroy`, gates, and found and lost messages, instead of the activation and
    self-message it wrote before. A step the language would refuse, such as a message after
    `destroy`, is dropped with a warning.
