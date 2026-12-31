# PlantUML import

- **One model, a view per diagram.** Each `@start…`/`@end…` block of a file is imported into the
  same model as its own view. Element keys are prefixed per block, so two diagrams in a file do
  not merge their elements.
- **The preprocessor runs, the C4 library does not.** `!define`, `!definelong`, variables,
  `!function`/`!procedure` (defaults, named arguments), `!if`/`!ifdef`, `!include` (local files
  through a resolver), `!includesub` and the common builtins are executed, because real files
  build diagrams with them. C4-PlantUML macros are _not_ expanded: expanding them yields
  stereotyped rectangles and loses the meaning. Instead the C4 parser reads `Person(…)`,
  `Rel_D(…)` and the rest directly, using parameter names generated from a vendored copy of
  C4-PlantUML (MIT, commit recorded in `stdlib/C4-PlantUML/COMMIT`), so `$tags="…"` style named
  arguments land in the right place.
- **Nothing is fetched.** `!include <C4/…>` and the usual C4-PlantUML URLs resolve to the
  vendored copy. Icon libraries (AWS, Azure, GCP, Kubernetes, tupadr3, Office, …) are recognised
  by stdlib name, URL or relative path; their macro calls become elements with `icon` and
  `iconLibrary` properties and `shape image`; Google Cloud's are the gcp library's kinds
  ([PlantUML's and Structurizr's Google Cloud icons are the gcp kinds](plantumls-and-structurizrs-google-cloud-icons-are-the-gcp-kinds.md)),
  and AWS's the aws library's
  ([PlantUML's and Structurizr's AWS icons are the aws kinds](plantumls-and-structurizrs-aws-icons-are-the-aws-kinds.md)).
  Any other remote include is reported as unresolved.
- **Diagram type is detected from content**, like PlantUML: C4 macros, activity syntax (new and
  legacy), state, class, object, use case, deployment and component keywords are scored, and
  sequence wins only when its own constructs dominate (since `actor` or `database` appear in
  several types). Timing, network (`nwdiag`), gantt, JSON, YAML, salt and other block kinds are
  reported as unsupported; mindmap and WBS become trees.
- **UML in the model:** classifiers are elements of kind `class` or `object`, with
  `stereotype`, `uml.attributes` and `uml.methods` properties (one member per line) drawn as
  compartment boxes (now `attribute` and `method` clauses, see
  [Members and references are language](members-and-references-are-language.md)). Relationship kinds become arrowheads in the relationship style
  (generalisation hollow triangle, composition filled diamond, aggregation hollow diamond,
  dependency dashed open arrow); multiplicities are `uml.sourceMultiplicity` and
  `uml.targetMultiplicity` properties drawn at the ends (now a `multiplicity` clause). `class A extends B implements C` adds
  the relationships. Packages and namespaces become groups.
- **State and activity diagrams become flow graphs**: start and end dots, decisions, fork and join
  bars (a new `bar` base shape), with composite states as parent elements and partitions, swimlanes
  and groups as groups. Arrow labels, `then (yes)` and `is (no)` become relationship labels. An open
  arrow from one state to another is a `uml:transition`, a dashed one with `dashed` in its style. A
  line without a head, with one at both ends or with a multiplicity is not one. `<<choice>>`,
  `<<fork>>`, `<<join>>` and `<<end>>` are `uml:decision`, `uml:fork`, `uml:join` and `uml:final`
  without the stereotype, which the kind says, also when the state is declared after an arrow that
  names it. A state that already holds others stays a `uml:state`. The other stereotypes (history
  states, entry and exit points, pins, expansion nodes) are still plain shapes.
- **Directions become hints.** `-up->`/`-down->` arrows, C4 `Rel_U/D/L/R` and `Lay_*` become
  `pin` hints; `left to right direction` and `LAYOUT_LEFT_RIGHT()` set the view direction;
  `hide`/`remove` of an element leaves it out of the view. Hidden arrows (`-[hidden]->`) become
  pins without a relationship.
- **Styling is counted, not applied**, except C4 `AddElementTag` colours, border and shape,
  which become element styles. `skinparam`, `<style>` blocks, sprites, legends and themes are
  counted in the report (`unknownStyles`).
- **Never fail.** Every line that is not understood is reported with its line number and a
  `construct` name (for example `sequence:arrow`), which the coverage script counts.
