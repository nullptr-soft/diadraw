// The Mermaid importer: flowcharts and the other diagram types.

#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "diadraw/dsl/print.hpp"
#include "diadraw/io/import.hpp"
#include "helpers.hpp"

namespace dd::io::mermaid_test {

using test::contains;

namespace {

    /// The import's text, which must read back without a diagnostic.
    std::string imported(const ImportResult& r)
    {
        std::string text = dsl::print(r.model);
        test::parse_clean(text);
        return text;
    }

    bool dropped(const ImportResult& r, std::string_view message)
    {
        for (const auto& d : r.report.dropped) {
            if (contains(d.message, std::string(message))) {
                return true;
            }
        }
        return false;
    }

} // namespace

TEST(Mermaid, ReadsShapesLabelsAndChainsOnOneLine)
{
    ImportResult r = import_mermaid("flowchart LR\n"
                                    "  A([Begin]):::c --> B{Ok?} -- yes --> C[(Store)] -.-> D\n"
                                    "  B -->|no| E & F\n");
    EXPECT_TRUE(r.report.dropped.empty());
    EXPECT_EQ(r.model.elements.size(), 6u);
    EXPECT_EQ(r.model.relationships.size(), 5u);
    const std::string text = dsl::print(r.model);
    EXPECT_TRUE(contains(text, "A = start \"Begin\"")) << text;
    EXPECT_TRUE(contains(text, "B = decision \"Ok?\"")) << text;
    EXPECT_TRUE(contains(text, "C = database \"Store\"")) << text;
    EXPECT_TRUE(contains(text, "\"yes\"")) << text;
    EXPECT_TRUE(contains(text, "\"no\"")) << text;
}

TEST(Mermaid, ReadsALinkLabelBetweenUnicodeBlanks)
{
    // JavaScript's \s, as in Mermaid: no-break spaces round an inline label are blanks.
    ImportResult r = import_mermaid("flowchart LR\n  A --\xC2\xA0go\xC2\xA0--> B\n");
    EXPECT_TRUE(r.report.dropped.empty());
    ASSERT_EQ(r.model.relationships.size(), 1u);
    EXPECT_TRUE(contains(imported(r), "\"go\"")) << imported(r);
}

TEST(Mermaid, MalformedUtf8EndsAStatementWithoutCrashing)
{
    // A truncated sequence at the end of a line, after a link or a class, reads as one byte.
    for (const char* text : { "flowchart TD\nA --\xE0\xBE\n", "flowchart TD\nA:::\xE1\x81\n",
             "flowchart TD\nA -->|x\xF0|B\n" }) {
        SCOPED_TRACE(text);
        ImportResult r = import_mermaid(text);
        EXPECT_TRUE(r.model.elements.contains("A")) << dsl::print(r.model);
    }
}

TEST(Mermaid, ReadsKeywordsOnlyAtTheStartOfALine)
{
    // A keyword later in a line is text: a link label, a node or an unread rest, never a header,
    // a subgraph or styling.
    ImportResult r
        = import_mermaid("flowchart LR\n"
                         "  A -- click me --> B\n"
                         "  C --> D subgraph X\n"
                         "  E --> graph TD\n"
                         "  F --> G junk --> H\n"); // a link starts where the last node ends
    ASSERT_EQ(r.report.dropped.size(), 3u);
    EXPECT_TRUE(contains(r.report.dropped[0].message, "rest of the line: subgraph X"))
        << r.report.dropped[0].message;
    EXPECT_TRUE(contains(r.report.dropped[1].message, "rest of the line: TD"))
        << r.report.dropped[1].message;
    EXPECT_TRUE(contains(r.report.dropped[2].message, "rest of the line: junk --> H"))
        << r.report.dropped[2].message;
    EXPECT_EQ(r.model.groups.size(), 0u);
    EXPECT_EQ(r.model.relationships.size(), 4u);
    const std::string text = dsl::print(r.model);
    EXPECT_TRUE(contains(text, "\"click me\"")) << text;
    EXPECT_TRUE(contains(text, "E -> graph")) << text;
}

TEST(Mermaid, ReadsFrontMatterDirectivesAndComments)
{
    ImportResult r = import_mermaid("---\n"
                                    "title: Sign in\n"
                                    "config:\n"
                                    "  theme: dark\n"
                                    "---\n"
                                    "%%{init: {\"flowchart\": {\n"
                                    "  \"curve\": \"basis\"}}}%%\n"
                                    "%% a comment\n"
                                    "flowchart LR;\n"
                                    "  A --> B %% after a link\n"
                                    "  accTitle: The title\n");
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_TRUE(dropped(r, "Accessibility")) << r.report.dropped[0].message;
    EXPECT_EQ(r.model.relationships.size(), 1u);
    const std::string text = imported(r);
    EXPECT_TRUE(contains(text, "view Sign_in")) << text;
    EXPECT_TRUE(contains(text, "direction right")) << text;
}

TEST(Mermaid, ReadsASequenceDiagramAsAScenario)
{
    ImportResult r = import_mermaid("sequenceDiagram\n"
                                    "  title Checkout\n"
                                    "  autonumber\n"
                                    "  actor U as User\n"
                                    "  participant W as Web shop\n"
                                    "  participant db@{ \"type\": \"database\" } as Orders\n"
                                    "  U->>+W: Place order\n"
                                    "  W->>db: insert\n"
                                    "  db-->>W: id\n"
                                    "  alt paid\n"
                                    "    W-->>U: Confirmed\n"
                                    "  else failed\n"
                                    "    W-)U: Retry\n"
                                    "  end\n"
                                    "  rect rgb(0, 0, 255)\n"
                                    "    Note over U,W: inside a highlight\n"
                                    "  end\n"
                                    "  create participant P as Payments\n"
                                    "  W->>P: charge\n"
                                    "  destroy P\n"
                                    "  P-->>W: done\n"
                                    "  W-->>-U: thanks\n");
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_TRUE(dropped(r, "Highlighted regions")) << r.report.dropped[0].message;
    const std::string text = imported(r);
    for (const char* line : { "U = person \"User\"", "W = component \"Web shop\"",
             "db = database \"Orders\"", "Checkout = scenario {", "U -> W \"Place order\"",
             "activate W", "db --> W \"id\"", "alt \"paid\" {", "} else \"failed\" {",
             "W ->> U \"Retry\"", "note \"inside a highlight\" over U W", "W -> new P \"charge\"",
             "P --> W \"done\"", "destroy P", "deactivate W", "layout sequence", "autonumber" }) {
        EXPECT_TRUE(contains(text, line)) << line << "\n" << text;
    }
    // The destroy comes after the message P sends.
    EXPECT_LT(text.find("P --> W"), text.find("destroy P")) << text;
}

TEST(Mermaid, ReportsWhatASequenceDiagramCannotSay)
{
    ImportResult r = import_mermaid("sequenceDiagram\n"
                                    "  A<<->>B: both ways\n"
                                    "  A-xB: cross\n"
                                    "  else\n"
                                    "  end\n"
                                    "  link A: Dashboard @ https://example.com\n"
                                    "  box Purple Team\n"
                                    "  participant C\n"
                                    "  end\n"
                                    "  A->>C: hi\n"
                                    "  destroy C\n"
                                    "  C->>A: bye\n"
                                    "  C->>A: after\n"
                                    "  loop never closed\n"
                                    "  A->>B: inside\n");
    for (const char* message :
        { "drawn one way", "a cross at the end", "\"else\" outside a frame", "Unmatched \"end\"",
            "links and properties", "Participant boxes", "after C is destroyed", "not closed" }) {
        EXPECT_TRUE(dropped(r, message)) << message;
    }
    const std::string text = imported(r);
    EXPECT_TRUE(contains(text, "loop \"never closed\" {")) << text;
    EXPECT_FALSE(contains(text, "\"after\"")) << text;
}

TEST(Mermaid, ReadsAClassDiagramAsUmlClasses)
{
    ImportResult r = import_mermaid("classDiagram\n"
                                    "  direction LR\n"
                                    "  namespace Shapes {\n"
                                    "    class Shape~T~ {\n"
                                    "      <<interface>>\n"
                                    "      +String name\n"
                                    "      +area() double\n"
                                    "    }\n"
                                    "    class Circle[\"Round circle\"]\n"
                                    "  }\n"
                                    "  class Colour {\n"
                                    "    <<enumeration>>\n"
                                    "    RED\n"
                                    "  }\n"
                                    "  <<abstract>> Animal\n"
                                    "  Animal : +int age\n"
                                    "  Shape <|.. Circle\n"
                                    "  Animal <|-- Duck\n"
                                    "  Order \"1\" *-- \"1..*\" LineItem : contains\n"
                                    "  Order ..> Colour\n"
                                    "  note for Duck \"can fly\"\n"
                                    "  note \"on its own\"\n"
                                    "  class Duck:::highlight\n"
                                    "  style Duck fill:#f9f\n");
    EXPECT_TRUE(dropped(r, "Style classes")) << r.report.dropped.size();
    EXPECT_TRUE(dropped(r, "Styling and interaction are not imported: style"));
    EXPECT_EQ(r.report.dropped.size(), 2u);
    const std::string text = imported(r);
    for (const char* line : { "use \"uml@^1\"", "group \"Shapes\" {",
             "Shape = uml:class \"Shape<T>\" classifier \"interface\"",
             "attribute \"+String name\"", "method \"+area() double\"",
             "Circle = uml:class \"Round circle\"", "Colour = uml:enumeration", "literal \"RED\"",
             "Animal = uml:class classifier \"abstract\"", "attribute \"+int age\"",
             "Circle -[uml:realizes]-> Shape", "Duck -[uml:inherits]-> Animal",
             "Order -[uml:associates]-> LineItem \"contains\"",
             "source multiplicity \"1\" composite", "target multiplicity \"1..*\"",
             "Order -[uml:depends]-> Colour", "note \"can fly\"", "note \"on its own\"",
             "direction right" }) {
        EXPECT_TRUE(contains(text, line)) << line << "\n" << text;
    }
}

TEST(Mermaid, ReadsALollipopAsAnInterfaceTheClassProvides)
{
    ImportResult r = import_mermaid("classDiagram\n"
                                    "  class Shop\n"
                                    "  Pay ()-- Shop\n"
                                    "  Shop --() Audit\n");
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped.front().message;
    const std::string text = imported(r);
    for (const char* line : { "Pay = uml:interface", "Audit = uml:interface",
             "Shop -[uml:provides]-> Pay", "Shop -[uml:provides]-> Audit" }) {
        EXPECT_TRUE(contains(text, line)) << line << "\n" << text;
    }
}

TEST(Mermaid, ReadsAStateDiagramAsUmlStates)
{
    ImportResult r = import_mermaid("stateDiagram-v2\n"
                                    "  [*] --> Idle\n"
                                    "  Idle : waiting\n"
                                    "  state \"Processing order\" as Processing\n"
                                    "  Idle --> Processing : submit\n"
                                    "  state Processing {\n"
                                    "    [*] --> Validate\n"
                                    "    Validate --> [*]\n"
                                    "  }\n"
                                    "  state check <<choice>>\n"
                                    "  Processing --> check\n"
                                    "  state split <<fork>>\n"
                                    "  check --> split : ok\n"
                                    "  split --> A\n"
                                    "  state merge <<join>>\n"
                                    "  A --> merge\n"
                                    "  merge --> [*]\n"
                                    "  note right of Idle : the start\n");
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped.front().message;
    const std::string text = imported(r);
    for (const char* line : { "start1 = uml:initial", "Idle = uml:state description \"waiting\"",
             "Processing = uml:state \"Processing order\" {", "uml:final", "check = uml:decision\n",
             "split = uml:fork\n", "merge = uml:join\n",
             "-[uml:transition]-> Processing \"submit\"", "note \"the start\"" }) {
        EXPECT_TRUE(contains(text, line)) << line << "\n" << text;
    }
    EXPECT_FALSE(contains(text, "endArrow open")) << text;
}

TEST(Mermaid, ReadsAnErDiagramAsTheErLibrarysKinds)
{
    ImportResult r = import_mermaid("erDiagram\n"
                                    "  CUSTOMER ||--o{ ORDER : places\n"
                                    "  ORDER ||--|{ LINE-ITEM : \"contains\"\n"
                                    "  CUSTOMER }|..|{ ADDRESS : uses\n"
                                    "  p[Person] {\n"
                                    "    string name PK\n"
                                    "    string email UK\n"
                                    "    string phone UK\n"
                                    "    string customer FK, UK \"the customer\"\n"
                                    "    varchar(255) note\n"
                                    "    this is not an attribute\n"
                                    "  }\n"
                                    "  p one or more optionally to zero or one CUSTOMER : is\n");
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_TRUE(dropped(r, "Could not read the attribute: this is not an attribute"));
    const std::string text = imported(r);
    for (const char* line :
        { "use \"er@^1\"", "CUSTOMER = er:entity", "LINE_ITEM = er:entity \"LINE-ITEM\"",
            "p = er:entity \"Person\" {", "name = er:attribute classifier \"string\" key true",
            "email = er:attribute classifier \"string\" alternate \"AK1\"",
            "phone = er:attribute classifier \"string\" alternate \"AK2\"",
            "foreign true alternate \"AK3\" description \"the customer\"",
            "er:attribute \"note\" classifier \"varchar(255)\"",
            "CUSTOMER -[er:relates]-> ORDER \"places\" identifying true",
            "ORDER -[er:relates]-> LINE_ITEM \"contains\" identifying true",
            "CUSTOMER -[er:relates]-> ADDRESS \"uses\"\n", "p -[er:relates]-> CUSTOMER \"is\"\n",
            "target multiplicity \"0..*\"", "target multiplicity \"1..*\"",
            "source multiplicity \"1..*\"", "target multiplicity \"0..1\"" }) {
        EXPECT_TRUE(contains(text, line)) << line << "\n" << text;
    }
}

TEST(Mermaid, ReadsC4DiagramsAsThePlantUmlImportReadsC4)
{
    ImportResult r = import_mermaid("C4Dynamic\n"
                                    "  title Sign in\n"
                                    "  ContainerDb(db, \"Customer Database\", \"SQL\")\n"
                                    "  Container_Boundary(api, \"API Application\") {\n"
                                    "    Component(ctl, \"Sign In Controller\", \"Spring MVC\")\n"
                                    "  }\n"
                                    "  Person(user, \"User\")\n"
                                    "  Rel(user, ctl, \"Signs in\")\n"
                                    "  RelIndex(2, ctl, db, \"select\")\n"
                                    "  UpdateRelStyle(user, ctl, $textColor=\"blue\")\n");
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_TRUE(dropped(r, "Styling is not imported: UpdateRelStyle"));
    const std::string text = imported(r);
    for (const char* line : { "db = database \"Customer Database\"",
             "ctl = component \"Sign In Controller\"", "Sign_in = scenario \"Sign in\" {",
             "user -> api.ctl \"Signs in\"", "api.ctl -> db \"select\"" }) {
        EXPECT_TRUE(contains(text, line)) << line << "\n" << text;
    }
}

TEST(Mermaid, ReadsAMindmapAsATree)
{
    ImportResult r = import_mermaid("mindmap\n"
                                    "  root((Ideas))\n"
                                    "    Origins\n"
                                    "      Long history\n"
                                    "      ::icon(fa fa-book)\n"
                                    "    Tools\n"
                                    "      id1[Pen and paper]\n"
                                    "      id2{{Mermaid}}\n");
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_TRUE(dropped(r, "Icons and styling"));
    EXPECT_EQ(r.model.elements.size(), 6u);
    const std::string text = imported(r);
    for (const char* line : { "Ideas -> Origins", "Origins -> Long_history", "Ideas -> Tools",
             "Tools -> Pen_and_paper", "Tools -> Mermaid", "shape circle", "shape rect",
             "shape hexagon", "direction right" }) {
        EXPECT_TRUE(contains(text, line)) << line << "\n" << text;
    }
}

TEST(Mermaid, ReadsARequirementDiagramAsClassesWithTheirFields)
{
    ImportResult r = import_mermaid("requirementDiagram\n"
                                    "  requirement login {\n"
                                    "    id: 1\n"
                                    "    text: Users sign in.\n"
                                    "  }\n"
                                    "  element \"sign-in page\" {\n"
                                    "    type: page\n"
                                    "  }\n"
                                    "  \"sign-in page\" - satisfies -> login\n"
                                    "  login <- verifies - test\n");
    EXPECT_TRUE(r.report.dropped.empty());
    const std::string text = imported(r);
    for (const char* line : { "login = uml:class classifier \"requirement\"", "attribute \"id: 1\"",
             "attribute \"text: Users sign in.\"",
             "uml:class \"sign-in page\" classifier \"element\"",
             "-[uml:depends]-> login classifier \"satisfy\"",
             "test -[uml:depends]-> login classifier \"verify\"" }) {
        EXPECT_TRUE(contains(text, line)) << line << "\n" << text;
    }
}

TEST(Mermaid, ReadsAnArchitectureDiagramAsComponentsInGroups)
{
    ImportResult r = import_mermaid("architecture-beta\n"
                                    "  group api(cloud)[API]\n"
                                    "  service db(database)[Database] in api\n"
                                    "  service server(server)[Server] in api\n"
                                    "  service web(internet)[Web]\n"
                                    "  db:L -- R:server\n"
                                    "  web:R --> L:server\n"
                                    "  db{group}:B <-- T:web\n");
    ASSERT_EQ(r.report.dropped.size(), 3u);
    EXPECT_TRUE(dropped(r, "An edge from a group"));
    EXPECT_TRUE(dropped(r, "A group's icon"));
    EXPECT_TRUE(dropped(r, "The sides edges leave from"));
    const std::string text = imported(r);
    for (const char* line :
        { "group \"API\" {", "db = database \"Database\"", "server = component \"Server\"",
            "db -> server", "web -> server", "web -> db", "shape cloud" }) {
        EXPECT_TRUE(contains(text, line)) << line << "\n" << text;
    }
}

TEST(Mermaid, RefusesChartsAndTextWithoutAHeader)
{
    for (const char* source :
        { "pie title Pets\n  \"Dogs\" : 386\n", "gantt\n  title Plan\n", "xychart-beta\n" }) {
        ImportResult r = import_mermaid(source);
        ASSERT_EQ(r.report.dropped.size(), 1u) << source;
        EXPECT_TRUE(contains(r.report.dropped[0].message, "diagrams are not supported"))
            << r.report.dropped[0].message;
        EXPECT_TRUE(r.model.elements.empty());
    }
    ImportResult r = import_mermaid("A --> B\n");
    ASSERT_EQ(r.report.dropped.size(), 2u);
    EXPECT_TRUE(dropped(r, "Not a Mermaid diagram: A --> B"));
    EXPECT_TRUE(dropped(r, "No Mermaid diagram header"));
}

TEST(Mermaid, ReadsNestedGenericsFlowchartElkAndAMarkedFile)
{
    ImportResult c = import_mermaid("classDiagram\n"
                                    "  class Grid {\n"
                                    "    +List~List~int~~ cells\n"
                                    "  }\n"
                                    "  note for Grid \"a ~ b\"\n");
    const std::string text = imported(c);
    EXPECT_TRUE(contains(text, "attribute \"+List<List<int>> cells\"")) << text;
    EXPECT_TRUE(contains(text, "note \"a ~ b\"")) << text;
    EXPECT_EQ(import_mermaid("flowchart-elk TD\n  A --> B\n").model.relationships.size(), 1u);
    ImportResult marked
        = import_mermaid("\xEF\xBB\xBF---\ntitle: Marked\n---\nflowchart LR\n  A --> B\n");
    EXPECT_TRUE(marked.report.dropped.empty()) << marked.report.dropped.front().message;
    EXPECT_TRUE(contains(imported(marked), "view Marked")) << imported(marked);
}

TEST(Mermaid, ReportsLateDeclarationsAndOpenBodies)
{
    ImportResult req = import_mermaid("requirementDiagram\n"
                                      "  page - satisfies -> login\n"
                                      "  requirement login {\n"
                                      "    id: 1\n"
                                      "  }\n");
    EXPECT_TRUE(contains(imported(req), "login = uml:class classifier \"requirement\""))
        << imported(req);
    ImportResult arch = import_mermaid("architecture-beta\n"
                                       "  service a(server)[A] in g\n"
                                       "  service a(server)[A again]\n"
                                       "  group g[Group]\n");
    EXPECT_TRUE(dropped(arch, "An id declared twice"));
    EXPECT_TRUE(dropped(arch, "A group declared after it is used"));
    ImportResult er = import_mermaid("erDiagram\n"
                                     "  A {\n"
                                     "    int x\n"
                                     "    int x PK\n");
    EXPECT_TRUE(dropped(er, "An attribute named twice"));
    EXPECT_TRUE(dropped(er, "not closed"));
    ImportResult cls = import_mermaid("classDiagram\n  class A {\n    +int x\n");
    EXPECT_TRUE(dropped(cls, "A class body is not closed"));
    EXPECT_TRUE(contains(imported(cls), "attribute \"+int x\"")) << imported(cls);
    ImportResult state = import_mermaid(
        "stateDiagram-v2\n  state S {\n    [*] --> A\n    --\n    [*] --> B\n  }\n");
    EXPECT_TRUE(dropped(state, "Concurrent regions"));
    ImportResult seq = import_mermaid("sequenceDiagram\n  autonumber 10 5\n  A->>B: hi\n");
    EXPECT_TRUE(dropped(seq, "Numbering starts at 1"));
}

TEST(Mermaid, ReadsWhatTheSecondReviewRoundFound)
{
    // Floating class notes are one line each: what follows them is still read.
    ImportResult cls = import_mermaid("classDiagram\n  note \"n1\"\n  note \"n2\"\n  class Foo\n");
    EXPECT_TRUE(contains(imported(cls), "remark1 = note \"n1\"")) << imported(cls);
    EXPECT_TRUE(contains(imported(cls), "remark2 = note \"n2\"")) << imported(cls);
    EXPECT_TRUE(contains(imported(cls), "Foo = ")) << imported(cls);

    // Attribute names in other scripts: UTF-8 bytes are not blanks.
    ImportResult er
        = import_mermaid("erDiagram\n  Счёт {\n    string Рост PK\n    date à_payer\n  }\n");
    EXPECT_TRUE(er.report.dropped.empty()) << er.report.dropped[0].message;
    EXPECT_TRUE(contains(imported(er), "Рост")) << imported(er);
    EXPECT_TRUE(contains(imported(er), "à_payer")) << imported(er);

    // Lines whose names Mermaid would not read are reported, not turned into participants.
    for (const char* line : { "-->>B: x", "A->>+-B: y", "A->>B->>C: hi", "A->>B,C;D: x",
             "A=B->>A: x", "note over : text" }) {
        ImportResult seq = import_mermaid(std::string("sequenceDiagram\n  ") + line + "\n");
        EXPECT_FALSE(seq.report.dropped.empty()) << line;
    }
    ImportResult as = import_mermaid("sequenceDiagram\n  participant X AS Ex\n  X->>X: hi\n");
    EXPECT_TRUE(contains(imported(as), "X = component \"Ex\"")) << imported(as);
    ImportResult one = import_mermaid("sequenceDiagram\n  autonumber 1 1\n  A->>B: hi\n");
    EXPECT_TRUE(one.report.dropped.empty());

    // Every SysML keyword, containment reported and without one, and a block given twice.
    ImportResult req = import_mermaid(
        "requirementDiagram\n"
        "  requirement a {\n    id: 1\n  }\n"
        "  element a {\n    type: sim\n  }\n"
        "  a - derives -> b\n  a - refines -> c\n  a - copies -> d\n  a - contains -> e\n");
    const std::string text = imported(req);
    for (const char* k : { "deriveReqt", "refine", "copy" }) {
        EXPECT_TRUE(contains(text, k)) << k << "\n" << text;
    }
    EXPECT_FALSE(contains(text, "classifier \"contains\"")) << text;
    EXPECT_TRUE(contains(text, "id: 1")) << text;
    EXPECT_TRUE(dropped(req, "containment"));
    EXPECT_TRUE(dropped(req, "A name declared twice keeps its first block"));

    // A junction has no name; a group given twice is reported as such.
    ImportResult arch = import_mermaid(
        "architecture-beta\n  group g(cloud)[G]\n  group g(cloud)[G2]\n  junction j1\n");
    EXPECT_TRUE(contains(imported(arch), "j1 = process \"\"")) << imported(arch);
    EXPECT_TRUE(dropped(arch, "A group declared twice"));
    EXPECT_FALSE(dropped(arch, "declared after it is used"));

    // Front matter after a directive is not front matter, in detection as in the import.
    EXPECT_EQ(detect_format(
                  "a.txt", "%%{init: {}}%%\n---\ntitle: x\n---\nsequenceDiagram\n  A->>B: hi\n"),
        std::nullopt);
    EXPECT_EQ(detect_format("a.txt", "---\ntitle: x\n---\nsequenceDiagram\n  A->>B: hi\n"),
        std::optional<Format>(Format::Mermaid));
}

// A long line with no statement on it, or with many dashes, is read in time linear in its length
// and without recursing once per character: no pattern tries every split of it.
TEST(Cost, MermaidLongLinesImportInLinearTime)
{
    struct Case {
        const char* header;
        std::string (*line)(int n);
    };
    const Case cases[] = {
        { "sequenceDiagram",
            [](int n) {
                std::string s;
                for (int i = 0; i < n; ++i) {
                    s += "a-";
                }
                return s + "b";
            } },
        { "sequenceDiagram", [](int n) { return "a" + std::string(n, ' ') + "x"; } },
        { "erDiagram", [](int n) { return "A" + std::string(n, ' ') + "x"; } },
        { "erDiagram",
            [](int n) {
                std::string s = "a";
                for (int i = 0; i < n / 4; ++i) {
                    s += "1--1a";
                }
                return s + "\"";
            } },
        { "requirementDiagram",
            [](int n) {
                std::string s;
                for (int i = 0; i < n / 4; ++i) {
                    s += "a-b->c";
                }
                return s + "{";
            } },
    };
    for (const auto& c : cases) {
        auto source = [&](int n) { return std::string(c.header) + "\n" + c.line(n) + "\n"; };
        (void)import_mermaid(source(40000)); // returns: no recursion per character
        auto seconds = [&](int n) {
            const std::string text = source(n);
            return test::fastest_seconds([&] { (void)import_mermaid(text); }, 3);
        };
        const double small = seconds(2000), large = seconds(8000);
        EXPECT_LT(large, 9 * small + 0.005)
            << c.header << ": " << small << " s for 2000, " << large << " s for 8000";
    }
}

// Many statements: each reader grows with the number of lines, not its square.
TEST(Cost, MermaidDiagramsImportInLinearTime)
{
    const std::vector<std::pair<std::string, std::string (*)(int)>> cases {
        { "classDiagram",
            [](int i) { return "C" + std::to_string(i) + " <|-- C" + std::to_string(i + 1); } },
        { "sequenceDiagram", [](int i) { return "A->>B: m" + std::to_string(i); } },
        { "erDiagram",
            [](int i) {
                return "E" + std::to_string(i) + " ||--o{ E" + std::to_string(i + 1) + " : r";
            } },
        { "stateDiagram-v2",
            [](int i) { return "S" + std::to_string(i) + " --> S" + std::to_string(i + 1); } },
    };
    for (const auto& [header, line] : cases) {
        auto seconds = [&](int n) {
            std::string text = header + "\n";
            for (int i = 0; i < n; ++i) {
                text += "  " + line(i) + "\n";
            }
            return test::fastest_seconds([&] { (void)import_mermaid(text); }, 3);
        };
        const double small = seconds(200), large = seconds(800);
        EXPECT_LT(large, 9 * small + 0.01)
            << header << ": " << small << " s for 200, " << large << " s for 800";
    }
}

// A chain of links on one line is read link by link. Each pattern is anchored where the last
// node ends; a search that tried every later position of the line made the work grow with the
// square of the line's length (16 times for four times the links), where it should grow 4 times.
TEST(Cost, MermaidChainOfLinksImportsInLinearTime)
{
    auto chain = [](int n, std::string_view link) {
        std::string line = "flowchart LR\n  N0";
        for (int i = 1; i <= n; ++i) {
            line += std::string(link) + "N" + std::to_string(i);
        }
        return line + "\n";
    };
    for (std::string_view link : { " --> ", " -- step --> ", " -.-> " }) {
        ImportResult r = import_mermaid(chain(3, link));
        EXPECT_EQ(r.model.relationships.size(), 3u) << link;
        auto seconds = [&](int n) {
            const std::string source = chain(n, link);
            return test::fastest_seconds(
                [&] { EXPECT_FALSE(import_mermaid(source).model.relationships.empty()); }, 5);
        };
        const double small = seconds(200), large = seconds(800);
        EXPECT_LT(large, 9 * small + 0.005)
            << "\"" << link << "\": " << small << " s for 200, " << large << " s for 800";
    }
}

TEST(Mermaid, ReadsSubgraphsAsGroupsWithTheirOwnDirection)
{
    ImportResult r = import_mermaid("flowchart TB\n"
                                    "  c1 --> a2\n"
                                    "  subgraph one [First]\n"
                                    "    direction LR\n"
                                    "    a1 --> a2\n"
                                    "    subgraph inner\n"
                                    "      i1 --> i2\n"
                                    "    end\n"
                                    "  end\n"
                                    "  subgraph two\n"
                                    "    direction bt\n"
                                    "    b1 --> b2\n"
                                    "  end\n"
                                    "  one --> two\n");
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped.front().message;
    const std::string text = dsl::print(r.model);
    EXPECT_TRUE(contains(text, "one = group \"First\" {")) << text;
    EXPECT_TRUE(contains(text, "inner = group {")) << text;
    EXPECT_TRUE(contains(text, "two = group {")) << text;
    // A node is in the subgraph that names it, also after a line above named it.
    EXPECT_TRUE(r.model.elements.contains("one.a2")) << text;
    EXPECT_TRUE(r.model.elements.contains("one.inner.i1")) << text;
    // A line to a subgraph's id ends on the subgraph.
    EXPECT_TRUE(contains(text, "one -> two")) << text;
    EXPECT_FALSE(r.model.elements.contains("one.one")) << text;
    // Each direction is the view's `layout of`; `inner` says none and keeps the way `one` flows.
    const View* view = r.model.views.find("main");
    ASSERT_TRUE(view);
    EXPECT_EQ(view->layout.direction, Direction::Down);
    EXPECT_EQ(view->hints,
        (std::vector<LayoutHint> {
            DirectionHint { "one", Direction::Right }, DirectionHint { "two", Direction::Up } }));
    EXPECT_TRUE(contains(text, "layout of one direction right")) << text;
}

TEST(Mermaid, ReportsADirectionItCannotPlace)
{
    ImportResult r = import_mermaid("flowchart LR\n"
                                    "  direction TB\n"
                                    "  subgraph s\n"
                                    "    direction sideways\n"
                                    "    a --> b\n"
                                    "  end\n");
    ASSERT_EQ(r.report.dropped.size(), 2u);
    EXPECT_EQ(r.report.dropped[0].line, 2);
    EXPECT_TRUE(contains(r.report.dropped[0].message, "outside a subgraph"))
        << r.report.dropped[0].message;
    EXPECT_EQ(r.report.dropped[1].line, 4);
    EXPECT_TRUE(contains(r.report.dropped[1].message, "Unknown direction \"sideways\""))
        << r.report.dropped[1].message;
    ASSERT_TRUE(r.model.views.find("main"));
    EXPECT_TRUE(r.model.views.find("main")->hints.empty());
}

TEST(Mermaid, NamesSubgraphsByTheirIdsAndTitles)
{
    ImportResult r = import_mermaid("flowchart TB\n"
                                    "  subgraph one [The \"first\" one]\n"
                                    "    a1\n"
                                    "  end\n"
                                    "  subgraph two [\"Quoted\"]\n"
                                    "    b1\n"
                                    "  end\n"
                                    "  subgraph two\n" // the same id again: a second subgraph
                                    "    c1\n"
                                    "  end\n"
                                    "  subgraph a\n" // a subgraph named as a node inside it
                                    "    a --> d\n"
                                    "  end\n"
                                    "  subgraph empty\n"
                                    "    direction RL\n"
                                    "  end\n"
                                    "  one --> b1\n");
    const std::string text = dsl::print(r.model);
    EXPECT_TRUE(contains(text, "one = group \"The \\\"first\\\" one\" {")) << text;
    EXPECT_TRUE(contains(text, "two = group \"Quoted\" {")) << text;
    EXPECT_TRUE(contains(text, "two_2 = group \"two\" {")) << text;
    EXPECT_TRUE(r.model.elements.contains("two_2.c1")) << text;
    EXPECT_TRUE(contains(text, "one -> two.b1")) << text;
    EXPECT_FALSE(r.model.elements.contains("one1")) << text;
    // `a` is the subgraph, and its line to `d` ends on it.
    EXPECT_TRUE(contains(text, "a -> a.d")) << text;
    // An empty subgraph has nothing to flow, so its direction is left out, and the report says so.
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_EQ(r.report.dropped[0].line, 15);
    EXPECT_TRUE(contains(r.report.dropped[0].message, "holds nothing"))
        << r.report.dropped[0].message;
    const View* view = r.model.views.find("main");
    ASSERT_TRUE(view);
    EXPECT_TRUE(view->hints.empty());
}

TEST(Mermaid, NotesASubgraphWhoseDirectionMermaidWouldIgnore)
{
    ImportResult r = import_mermaid("flowchart TB\n"
                                    "  subgraph in\n"
                                    "    direction LR\n"
                                    "    a --> b\n"
                                    "  end\n"
                                    "  subgraph out\n"
                                    "    direction LR\n"
                                    "    c --> d\n"
                                    "  end\n"
                                    "  b --> x\n");
    ASSERT_EQ(r.report.notes.size(), 1u);
    EXPECT_TRUE(contains(r.report.notes[0], "Subgraph \"in\" keeps its direction"))
        << r.report.notes[0];
    const View* view = r.model.views.find("main");
    ASSERT_TRUE(view);
    EXPECT_EQ(view->hints.size(), 2u);
}

} // namespace dd::io::mermaid_test
