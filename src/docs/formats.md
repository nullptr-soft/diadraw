# Libraries and formats

## Shape libraries

A library adds kinds, such as `uml:class` or `aws:lambda`, with their drawings, facts and themes. It
is a folder with a JSON _manifest_ and SVG drawings, built into a single JSON **bundle**. How to
write one is [described for users](../../docs/libraries.md#writing-a-library). The code is in the
`library` module, and dd::library::LibrarySet is the libraries one document uses.

**Finding them.** A document says `import "uml@^1.2"`. The version range follows npm's rules
([semver.cpp](../library/src/semver.cpp)): a range is a list of alternatives, each a list of
comparisons that must all hold. `^1.2` becomes `>= 1.2.0` and `< 2.0.0`. Libraries come from a list
of sources: those built in, those on disk, and those the app has loaded. A lockfile next to the
document records exact versions and hashes. The core never fetches anything from the network.

**Kinds built on kinds.** Looking up a kind follows its chain of bases and collects its shape, size,
compartments and defaults, where the nearest wins. A library could name a ring of bases by mistake,
so the walk is limited by the number of kinds. The answer is kept, because layout and drawing ask
for each element.

**Drawings are not trusted.** An SVG can carry scripts.
[svg_sanitize.cpp](../library/src/svg_sanitize.cpp) reads the drawing into tokens, keeps only
elements and attributes on a short list of allowed ones, and writes the result out again from
scratch. An _allowlist_ fails safely: whatever a future version of SVG invents is dropped until
someone allows it. Writing it again means that no trick with odd quoting survives. Ids get a prefix,
so that one drawing cannot replace another's.

## Importers

dd::io::import_diagram reads Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN and CMMN, and
dd::io::detect_format guesses which it is from the name and the text. They share a pattern:

1. Read the foreign text into something simple.
2. Give each thing to a dd::io::ModelBuilder. It makes safe, unique ids, and changes the model only
   through operations, so an imported model obeys the same rules as a written one.
3. Write down in a dd::io::ImportReport what could not be brought over. Nothing is dropped silently.

Then dd::dsl::print makes the text.

| Format          | Worth knowing                                                                                                                                                                                         |
| --------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| PlantUML        | Has a language of its own for macros, includes, variables and functions, which runs first (`preprocess.cpp`). Then each kind of diagram has a parser                                                  |
| Mermaid         | Class, state and C4 diagrams are close to PlantUML's, so they are rewritten a little and read by that parser                                                                                          |
| Structurizr     | Its text and its JSON are read into one structure (`structurizr_ir.hpp`), which then becomes the model                                                                                                |
| draw.io         | A drawing, not a model. Shapes are recognised as kinds where their style says so, and the page keeps its places in a `layout fixed` view. The original style is kept, so that exporting gives it back |
| BPMN, DMN, CMMN | XML with the meaning and the places in separate parts                                                                                                                                                 |

draw.io files come in many wrappings: plain XML, compressed text in XML, or hidden in a PNG or an
SVG. `drawio_file.cpp` unwraps them, and `codec.cpp` has the base64 and inflate that needs.

**Limits.** An include can include itself. `include_budget.hpp` counts files, bytes and depth across
one import. The XML reader never loads external files and never expands entities a file declares.

## Exporters

dd::io::export_drawio and dd::io::export_bpmn write views out. A thing that was imported from the
same format gets its original style and data back, so a file can make the round trip with little
loss.
