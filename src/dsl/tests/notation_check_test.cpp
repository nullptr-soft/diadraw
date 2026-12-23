// The notation check: what a view draws that is not of the notation most of it is drawn in.

#include "diadraw/dsl/notation_check.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/library/builtin.hpp"
#include "helpers.hpp"

namespace notation_check_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    using Lines = std::vector<std::string>;

    /// The check's warnings, as `line:column message`; the text must parse without any of its own.
    Lines checked(std::string_view source)
    {
        ParseResult parsed = parse(source);
        EXPECT_TRUE(parsed.diagnostics.empty()) << testing::PrintToString(test::summary(parsed));
        Lines out;
        for (const auto& d : notation_warnings(parsed, source)) {
            EXPECT_EQ(d.severity, Severity::Warning);
            out.push_back(
                std::to_string(d.line) + ":" + std::to_string(d.column) + " " + d.message);
        }
        return out;
    }

} // namespace

TEST(NotationCheck, AnElementOfAnotherLibraryOnAC4ViewWarnsAtItsKind)
{
    EXPECT_EQ(checked(R"(use "uml@^1"
model {
  customer = person "Customer"
  shop = system "Shop"
  web = container "Web"
  order = uml:class "Order"
  db = database "Orders"
  n = note "A note"
}
view context { include * }
)"),
        (Lines { "6:11 \"order\" is of kind uml:class, but view \"context\" draws mostly c4 kinds "
                 "(3 of 4 counted "
                 "elements)" }));
}

TEST(NotationCheck, TheLibraryIsNamedWhateverItsAlias)
{
    EXPECT_EQ(checked(R"(use "flowchart@^1" as f
use "c4@^1" as arch
model {
  a = f:predefined "A"
  b = f:preparation "B"
  c = arch:browserapp "C"
}
)"),
        (Lines { "6:7 \"c\" is of kind arch:browserapp, but view \"default\" draws mostly "
                 "flowchart kinds (2 of 3 "
                 "counted elements)" }));
}

TEST(NotationCheck, OnlyC4sBuiltInKindsBelongToANotation)
{
    // A process, a decision, a note, a database and a queue belong to no notation.
    EXPECT_EQ(checked(R"(use "uml@^1"
model {
  a = process "A"
  b = decision "B"
  db = database "DB"
  q = queue "Q"
  n = note "N"
  i = uml:initial "Start"
}
)"),
        Lines { });
    EXPECT_EQ(checked(R"(use "uml@^1"
model {
  a = uml:class "A"
  b = uml:class "B"
  c = container "C"
}
)"),
        (Lines { "5:7 \"c\" is of kind container, but view \"default\" draws mostly uml kinds (2 "
                 "of 3 counted "
                 "elements)" }));
}

TEST(NotationCheck, ADeclaredKindIsOfTheNotationItIsBuiltOn)
{
    EXPECT_EQ(checked(R"(use "uml@^1"
kind service = container {}
kind entity = uml:class {}
model {
  a = service "A"
  b = service "B"
  c = entity "C"
}
)"),
        (Lines { "7:7 \"c\" is of kind entity, but view \"default\" draws mostly c4 kinds (2 of 3 "
                 "counted elements)" }));
}

TEST(NotationCheck, AViewWithNoNotationAheadIsNotChecked)
{
    // A tie of two, and of three.
    EXPECT_EQ(checked(R"(use "uml@^1"
model {
  a = container "A"
  b = uml:class "B"
}
)"),
        Lines { });
    EXPECT_EQ(checked(R"(use "uml@^1"
use "bpmn@^1"
model {
  a = container "A"
  b = uml:class "B"
  c = bpmn:task "C"
}
)"),
        Lines { });
}

TEST(NotationCheck, AViewsNotationStatementBreaksATieOnly)
{
    EXPECT_EQ(checked(R"(use "er@^1"
use "uml@^1"
model {
  a = uml:class "A"
  c = er:entity "C"
}
view v {
  include *
  notation er:chen
}
)"),
        (Lines { "4:7 \"a\" is of kind uml:class, but view \"v\" draws as many er kinds as any "
                 "other (its `notation "
                 "er:chen` breaks the tie)" }));
    // A notation of none of the tied libraries leaves the tie.
    EXPECT_EQ(checked(R"(use "er@^1"
use "uml@^1"
model {
  a = uml:class "A"
  c = container "C"
}
view v {
  include *
  notation er:chen
}
)"),
        Lines { });
    // It does not outvote the elements: a view of containers with one entity drawn the Chen way.
    EXPECT_EQ(checked(R"(use "er@^1"
model {
  a = container "A"
  b = container "B"
  c = er:entity "C"
}
view v {
  include *
  notation er:chen
}
)"),
        (Lines { "5:7 \"c\" is of kind er:entity, but view \"v\" draws mostly c4 kinds (2 of 3 "
                 "counted elements)" }));
}

TEST(NotationCheck, OneWarningPerElementNamesEveryViewItIsOffIn)
{
    // `b` is off in both views; in `flow` the uml classes are ahead, so the container is off.
    EXPECT_EQ(checked(R"(use "uml@^1"
model {
  a = container "A"
  c = container "C"
  b = uml:class "B"
  d = uml:class "D"
  e = uml:class "E"
}
view one { include a c b }
view two { include a c b }
view flow { include b d e a }
)"),
        (Lines { "3:7 \"a\" is of kind container, but view \"flow\" draws mostly uml kinds (3 of 4 "
                 "counted elements)",
            "5:7 \"b\" is of kind uml:class, but views \"one\" and \"two\" draw mostly c4 "
            "kinds" }));
}

TEST(NotationCheck, ALineOfAnotherLibraryWarnsAtItsArrow)
{
    EXPECT_EQ(checked(R"(use "uml@^1"
kind mine = uml:realizes {}
model {
  a = container "A"
  b = container "B"
  a -[uml:inherits]-> b
  a -> b "calls"
  pay = a -[mine]-> b
}
)"),
        (Lines { "6:5 The line a -> b is of kind uml:inherits, but view \"default\" draws mostly "
                 "c4 kinds (2 of 2 "
                 "counted elements)",
            "8:11 The line \"pay\" is of kind mine, but view \"default\" draws mostly c4 kinds (2 "
            "of 2 counted "
            "elements)" }));
}

TEST(NotationCheck, ALineIsCheckedWhereTheViewDrawsIt)
{
    // Lifted to the systems that hold its ends; not drawn at all inside one box.
    EXPECT_EQ(checked(R"(use "uml@^1"
model {
  s = system "S" {
    a = container "A"
    c = container "C"
    a -[uml:depends]-> c
  }
  t = system "T" {
    b = container "B"
  }
  s.a -[uml:inherits]-> t.b
}
view context { include s t }
)"),
        (Lines { "11:7 The line s.a -> t.b is of kind uml:inherits, but view \"context\" draws "
                 "mostly c4 kinds (2 of "
                 "2 counted elements)" }));
}

TEST(NotationCheck, ALineLiftedToAPairThatHasOneIsNotDrawn)
{
    // The view draws one line from s to t, the first: the `uml:inherits` is not drawn there.
    EXPECT_EQ(checked(R"(use "uml@^1"
model {
  s = system "S" {
    a = container "A"
    c = container "C"
  }
  t = system "T" {
    b = container "B"
  }
  s.c -> t.b "reads"
  s.a -[uml:inherits]-> t.b
}
view context { include s t }
)"),
        Lines { });
}

TEST(NotationCheck, AnOutlineIsNotCounted)
{
    // `include **` draws the uml package as an outline round its class: the outline is not counted
    // against the view, and the class (a neighbour) is counted and checked as any box.
    EXPECT_EQ(checked(R"(use "uml@^1"
model {
  shop = system "Shop" {
    web = container "Web"
    api = container "API"
  }
  p = uml:package "P" {
    k = uml:class "K"
  }
  shop.web -> p.k "uses"
}
view v of shop { include ** }
)"),
        (Lines { "8:9 \"p.k\" is of kind uml:class, but view \"v\" draws mostly c4 kinds (3 of 4 "
                 "counted elements)" }));
}

TEST(NotationCheck, AScenarioOnTheBoxesChecksItsBoxesNotItsLines)
{
    // It draws the scenario's messages, not the `uml:inherits` between b and c.
    EXPECT_EQ(checked(R"(use "uml@^1"
model {
  a = person "A"
  b = container "B"
  c = container "C"
  d = uml:class "D"
  b -[uml:inherits]-> c
  login = scenario {
    a -> b "logs in"
    b -> d "reads"
  }
}
view boxes of login {
  include a b c d
  layout layered
}
)"),
        (Lines { "6:7 \"d\" is of kind uml:class, but view \"boxes\" draws mostly c4 kinds (3 of 4 "
                 "counted elements)" }));
}

TEST(NotationCheck, ASequenceViewIsNotChecked)
{
    EXPECT_EQ(checked(R"(use "uml@^1"
model {
  a = person "A"
  b = container "B"
  c = uml:class "C"
  login = scenario {
    a -> b "logs in"
    b -> c "reads"
  }
}
view seq of login { layout sequence }
)"),
        (Lines { }));
}

TEST(NotationCheck, AShapeOfAnotherLibraryWarnsWhereItIsGiven)
{
    EXPECT_EQ(checked(R"(use "uml@^1"
use "c4@^1"
style a { shape c4:person }
model {
  a = uml:class "Ä"
  b = uml:class "B"
  c = uml:interface "C"
}
)"),
        (Lines { "3:11 \"a\" is drawn as c4:person, but view \"default\" draws mostly uml kinds (3 "
                 "of 3 counted "
                 "elements)" }));
    // By a declared kind.
    EXPECT_EQ(checked(R"(use "uml@^1"
use "c4@^1"
kind fancy = uml:class { shape c4:person }
model {
  a = fancy "A"
  b = uml:class "B"
}
)"),
        (Lines { "3:32 \"a\" is drawn as c4:person, but view \"default\" draws mostly uml kinds (2 "
                 "of 2 counted "
                 "elements)" }));
    // A base shape belongs to no notation.
    EXPECT_EQ(checked(R"(use "uml@^1"
style a { shape cloud }
model {
  a = uml:class "A"
  b = uml:class "B"
}
)"),
        Lines { });
}

TEST(NotationCheck, AnElementsOwnShapeWarnsAtItsClause)
{
    // Only a draw.io import writes a shape on a declaration; without its `drawio.id` it is an
    // error, so this one is checked from the model the import would give.
    const std::string source = R"(use "uml@^1"
use "c4@^1"
model {
  a = uml:class "A" shape c4:person prop "drawio.id" "2"
  b = uml:class "B"
}
)";
    ParseResult parsed = parse(source);
    ASSERT_TRUE(parsed.diagnostics.empty()) << testing::PrintToString(test::summary(parsed));
    Element a = *parsed.model.elements.find("a");
    a.properties.erase("drawio.id");
    parsed.model.elements.set("a", std::move(a));
    const auto warnings = notation_warnings(parsed, source);
    ASSERT_EQ(warnings.size(), 1u);
    EXPECT_EQ(warnings[0].line, 4);
    EXPECT_EQ(warnings[0].column, 21);
    EXPECT_EQ(warnings[0].message,
        "\"a\" is drawn as c4:person, but view \"default\" draws mostly uml kinds (2 of 2 counted "
        "elements)");
}

TEST(NotationCheck, ADrawioImportsLookIsDrawios)
{
    EXPECT_EQ(checked(R"(use "uml@^1"
use "c4@^1"
model {
  a = uml:class "A" shape c4:person prop "drawio.id" "2"
  b = uml:class "B"
}
)"),
        Lines { });
}

TEST(NotationCheck, ColumnsCountUtf16AfterOtherText)
{
    // `Ä` is two bytes and one UTF-16 unit: the `shape` entry is at column 25, not 26.
    EXPECT_EQ(checked(R"(use "uml@^1"
use "c4@^1"
style a { fontColor "Ä" shape c4:person }
model {
  a = uml:class "A"
  b = uml:class "B"
}
)"),
        (Lines { "3:25 \"a\" is drawn as c4:person, but view \"default\" draws mostly uml kinds (2 "
                 "of 2 counted "
                 "elements)" }));
}

TEST(NotationCheck, AddingKeepsTheDiagnosticsInOrder)
{
    const std::string source = R"(use "uml@^1"
model {
  a = container "A"
  b = container "B"
  c = uml:class "C"
  d = container "D" { x = nosuchkind "X" }
}
)";
    ParseResult parsed = parse(source);
    ASSERT_EQ(parsed.diagnostics.size(), 1u); // the unknown kind
    add_notation_warnings(parsed, source);
    ASSERT_EQ(parsed.diagnostics.size(), 2u);
    EXPECT_LT(parsed.diagnostics[0].span.from, parsed.diagnostics[1].span.from);
    EXPECT_EQ(parsed.diagnostics[0].line, 5);
}

/// The check's cost grows with the elements, the lines and the style blocks, each times the
/// views, and no faster: n containers, each with a style block giving it a UML shape and a UML
/// line to the next, in views of all of them; then four times the elements, and four times the
/// views.
TEST(Cost, TheNotationCheckIsLinearInElementsAndInViews)
{
    auto document = [](int n, int views) {
        std::string s = "use \"uml@^1\"\n";
        for (int i = 0; i < n; ++i) {
            s += "style e" + std::to_string(i) + " { shape uml:class }\n";
        }
        s += "model {\n";
        for (int i = 0; i < n; ++i) {
            s += "  e" + std::to_string(i) + " = container \"E\"\n";
        }
        for (int i = 0; i + 1 < n; ++i) {
            s += "  e" + std::to_string(i) + " -[uml:depends]-> e" + std::to_string(i + 1) + "\n";
        }
        s += "}\n";
        for (int v = 0; v < views; ++v) {
            s += "view v" + std::to_string(v) + " { include * }\n";
        }
        return s;
    };
    auto seconds = [](const std::string& source) {
        const ParseResult parsed = parse(source);
        return test::fastest_seconds([&] { (void)notation_warnings(parsed, source); });
    };
    const double base = seconds(document(100, 2));
    const double more_elements = seconds(document(400, 2));
    const double more_views = seconds(document(100, 8));
    EXPECT_LT(more_elements, 9 * base + 0.002)
        << base << " s for 100, " << more_elements << " s for 400 elements";
    EXPECT_LT(more_views, 9 * base + 0.002)
        << base << " s for 2, " << more_views << " s for 8 views";
}

} // namespace notation_check_test
