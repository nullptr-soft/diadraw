// The PlantUML importer: notes, stereotypes, members, UML keywords, ports, the preprocessor,
// sequence diagrams and C4-PlantUML.

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/io/plantuml.hpp"
#include "diadraw/library/builtin.hpp"
#include "helpers.hpp"
#include "io_test_helpers.hpp"

namespace plantuml_test {

using namespace dd;
using namespace dd::io;
using test::io_helpers::lines_in;

// Each stereotype is a classifier of its own, after the keyword's, and a later declaration of
// an element adds its stereotypes at the end.
// `note "text" as N` holds its text on the line: the lines after it are not its body.
TEST(PlantUml, AFloatingQuotedNoteIsOneLine)
{
    ImportResult r = import_plantuml("@startuml\nnote \"x\" as N1\nclass A\n@enduml\n");
    EXPECT_FALSE(r.model.elements.find("N1"));
    EXPECT_TRUE(r.model.elements.find("A"));
    ASSERT_EQ(r.model.views.size(), 1u);
    const auto& notes = r.model.views.begin()->decorations;
    ASSERT_EQ(notes.size(), 1u);
    EXPECT_EQ(notes[0].text, std::optional<std::string>("x"));
    EXPECT_FALSE(notes[0].reference);
}

// A sequence has no direction, so `left to right direction` gives its view none, and its view
// writes no `layout`: a scenario's view is a sequence without one.
TEST(PlantUml, ASequenceTakesNoDirection)
{
    ImportResult r
        = import_plantuml("@startuml\nleft to right direction\nAlice -> Bob : hi\n@enduml\n");
    ASSERT_EQ(r.model.views.size(), 1u);
    const View& v = *r.model.views.begin();
    EXPECT_EQ(v.layout.algorithm, "sequence");
    EXPECT_EQ(v.layout.direction, Direction::Down);
    const std::string text = dsl::print(r.model);
    EXPECT_EQ(text.find("layout"), std::string::npos) << text;
}

// A note is the view's: beside the element it is about, on the side PlantUML says, or attached by
// a link to a free note. A link between two notes, or a second link from one, is reported.
TEST(PlantUml, NotesBecomeTheViewsNotes)
{
    ImportResult r = import_plantuml(R"(@startuml
class A
class B
note left of A : about A
note bottom of B
  two
  lines
end note
note "free" as N1
N1 .. A
N1 .. B
note "other" as N2
N1 .. N2
@enduml)");
    for (const char* id : { "N1", "N2", "note1", "note2" }) {
        EXPECT_FALSE(r.model.elements.find(id)) << id;
    }
    EXPECT_TRUE(r.model.relationships.empty());
    ASSERT_EQ(r.model.views.size(), 1u);
    const auto& notes = r.model.views.begin()->decorations;
    ASSERT_EQ(notes.size(), 4u);
    EXPECT_EQ(notes[0].text, std::optional<std::string>("about A"));
    EXPECT_EQ(notes[0].reference, std::optional<std::string>("A"));
    EXPECT_EQ(notes[0].placement, Placement::LeftOf);
    EXPECT_EQ(notes[1].text, std::optional<std::string>("two\nlines"));
    EXPECT_EQ(notes[1].placement, Placement::Below);
    EXPECT_EQ(notes[2].reference, std::optional<std::string>("A"));
    EXPECT_FALSE(notes[3].reference);
    EXPECT_EQ(r.report.dropped.size(), 2u);
}

TEST(PlantUml, EachStereotypeIsAClassifier)
{
    ImportResult r = import_plantuml(R"(@startuml
abstract class Order <<entity>> <<JPA>>
Customer --> Order
class Customer <<aggregate>>
@enduml)");
    EXPECT_EQ(r.model.elements.find("Order")->classifiers,
        (std::vector<std::string> { "abstract", "entity", "JPA" }));
    EXPECT_EQ(
        r.model.elements.find("Customer")->classifiers, (std::vector<std::string> { "aggregate" }));
}

// UML's keywords with a kind of their own import as that kind, which draws the keyword: a
// declaration after a first use moves the element to it, and a `<<enumeration>>` on a class does
// too.
TEST(PlantUml, APlainLineBetweenClassifierBoxesIsAnAssociation)
{
    ImportResult r = import_plantuml(R"(@startuml
class Order
enum Status
class Amount <<dataType>>
signal Paid
stereotype Audited
Order -- Status
Order --> Amount
Order -- Paid
Order -- Audited
@enduml)");
    auto kind_to = [&](const char* target) {
        for (const auto& rel : r.model.relationships) {
            if (rel.target.element == target) {
                return rel.kind.value_or("");
            }
        }
        ADD_FAILURE() << "no line to " << target;
        return std::string();
    };
    EXPECT_EQ(kind_to("Status"), "uml:associates");
    EXPECT_EQ(kind_to("Amount"), "uml:associates");
    EXPECT_EQ(kind_to("Paid"), "uml:associates");
    EXPECT_EQ(kind_to("Audited"), "uml:associates");
}

TEST(PlantUml, MembersGoInTheCompartmentsTheKindHas)
{
    ImportResult r = import_plantuml(R"(@startuml
object order1 {
  id = 7
}
enum Colour {
  RED
  green()
}
class Dev <<device>> {
  +cpu: int
}
@enduml)");
    auto cell = [&](const char* id) { return r.model.elements.find(id); };
    ASSERT_TRUE(cell("order1") && cell("Colour") && cell("Dev"));
    EXPECT_EQ(lines_in(*cell("order1"), "slot"), (std::vector<std::string> { "id = 7" }));
    EXPECT_EQ(lines_in(*cell("Colour"), "literal"), (std::vector<std::string> { "RED" }));
    EXPECT_EQ(lines_in(*cell("Colour"), "method"), (std::vector<std::string> { "green()" }));
    // A «device» has no compartments: its members are dropped, with a note, not written as lines
    // the document could not read.
    EXPECT_TRUE(cell("Dev")->compartments.empty());
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_NE(r.report.dropped[0].message.find("a uml:device has no compartment for them"),
        std::string::npos);
    EXPECT_TRUE(dsl::parse(dsl::print(r.model)).diagnostics.empty()) << dsl::print(r.model);
}

// A titled compartment says what its lines are, so no member goes to one.
TEST(PlantUml, AUseCaseTakesNoMembers)
{
    const ImportResult r = import_plantuml(R"(@startuml
class Order
usecase U1
U1 : ep
@enduml)");
    const Element* u1 = r.model.elements.find("U1");
    ASSERT_TRUE(u1);
    EXPECT_TRUE(u1->compartments.empty());
    ASSERT_EQ(r.report.dropped.size(), 1U);
    EXPECT_NE(r.report.dropped[0].message.find("a uml:usecase has no compartment for them"),
        std::string::npos);
}

TEST(PlantUml, KeywordsWithAKindOfTheirOwnImportAsThatKind)
{
    ImportResult r = import_plantuml(R"(@startuml
class Order
Order --> Colour
enum Colour {
  RED
}
stereotype Audited
class Status <<dataType>> <<JPA>>
Order ..> Status : <<include>>
Order ..> Colour : uses
@enduml)");
    auto kind = [&](const char* id) {
        const Element* e = r.model.elements.find(id);
        EXPECT_TRUE(e) << id;
        return e ? e->kind : std::string();
    };
    EXPECT_EQ(kind("Colour"), "uml:enumeration");
    EXPECT_EQ(kind("Audited"), "uml:stereotype");
    EXPECT_EQ(kind("Status"), "uml:datatype");
    const Element* status = r.model.elements.find("Status");
    ASSERT_NE(status, nullptr);
    EXPECT_EQ(status->classifiers, (std::vector<std::string> { "JPA" }));
    std::vector<std::string> lines;
    for (const auto& rel : r.model.relationships) {
        lines.push_back(rel.kind.value_or("") + " " + rel.label.value_or(""));
    }
    EXPECT_NE(std::find(lines.begin(), lines.end(), "uml:includes "), lines.end())
        << ::testing::PrintToString(lines);
    EXPECT_NE(std::find(lines.begin(), lines.end(), "uml:depends uses"), lines.end())
        << ::testing::PrintToString(lines);
    const std::string text = dsl::print(r.model);
    EXPECT_TRUE(test::warnings(dsl::parse(text)).empty()) << text;
}

// Every keyword the uml library draws, on a class or on a dashed arrow, imports as its kind, and
// such an import prints as text the lowering has nothing to say about. (A class with two kinds'
// keywords keeps the second as a classifier, which the lowering points out.)
TEST(PlantUml, EveryUmlKeywordImportsAsItsKind)
{
    const Json* uml = library::builtin_bundle("uml");
    ASSERT_NE(uml, nullptr);
    const Json* kinds = uml->get("kinds");
    ASSERT_NE(kinds, nullptr);
    for (const auto& [id, kind] : kinds->as_object()) {
        const Json* keyword = kind.get("stereotype");
        if (!keyword || !library::is_uml_keyword_kind(id)) {
            continue;
        }
        for (const std::string prefix : { "class", "abstract class", "interface" }) {
            ImportResult r = import_plantuml(
                "@startuml\n" + prefix + " X <<JPA>> <<" + keyword->as_string() + ">>\n@enduml");
            const Element* x = r.model.elements.find("X");
            ASSERT_NE(x, nullptr) << id;
            EXPECT_EQ(x->kind, "uml:" + id) << prefix << " " << keyword->as_string();
            const std::string text = dsl::print(r.model);
            const auto warnings = test::warnings(dsl::parse(text));
            EXPECT_TRUE(warnings.empty()) << text << ::testing::PrintToString(warnings);
        }
    }
    // The class keyword's own word stays a classifier; English plurals map too.
    ImportResult abstract = import_plantuml(
        "@startuml\nabstract class M <<dataType>>\nA ..> M : <<applies>>\n@enduml");
    const Element* m = abstract.model.elements.find("M");
    ASSERT_NE(m, nullptr);
    EXPECT_EQ(m->kind, "uml:datatype");
    EXPECT_EQ(m->classifiers, (std::vector<std::string> { "abstract" }));
    ASSERT_EQ(abstract.model.relationships.size(), 1u);
    EXPECT_EQ(abstract.model.relationships.begin()->kind.value_or(""), "uml:applies");
    // A keyword that repeats the declaration's own is left out.
    ImportResult own = import_plantuml("@startuml\nenum Colour <<enumeration>>\n@enduml");
    ASSERT_NE(own.model.elements.find("Colour"), nullptr);
    EXPECT_TRUE(own.model.elements.find("Colour")->classifiers.empty());
    for (const auto& id : library::builtin_relationship_kind_ids("uml")) {
        const std::string_view keyword = library::uml_line_keyword(id);
        if (keyword.empty()) {
            continue;
        }
        for (const std::string& label :
            { "<<" + std::string(keyword) + ">>", "<< " + std::string(keyword) + " >>",
                "<<" + std::string(keyword) + "s>>", "<<" + js::to_upper(keyword) + "S>>" }) {
            ImportResult r
                = import_plantuml("@startuml\nclass A\nclass B\nA ..> B : " + label + "\n@enduml");
            ASSERT_EQ(r.model.relationships.size(), 1u) << label;
            EXPECT_EQ(r.model.relationships.begin()->kind.value_or(""), "uml:" + id) << label;
            EXPECT_FALSE(r.model.relationships.begin()->label) << label;
        }
    }
}

TEST(PlantUml, ReadsLollipopsAsInterfacesProvidedOrRequired)
{
    // A class's lollipop: `()` is provided, a half circle (`))`, `((`) required.
    ImportResult r = import_plantuml(R"(@startuml
class Shop
class Bank
Pay ()-- Bank
Shop --(( Pay
Log ))- Shop
Bank --() Audit : audits
@enduml)");
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped.front().message;
    std::vector<std::string> lines;
    for (const auto& rel : r.model.relationships) {
        lines.push_back(rel.source.element + " " + rel.kind.value_or("") + " " + rel.target.element
            + (rel.label ? " " + *rel.label : ""));
    }
    EXPECT_EQ(lines,
        (std::vector<std::string> { "Bank uml:provides Pay", "Shop uml:requires Pay",
            "Shop uml:requires Log", "Bank uml:provides Audit audits" }));
    for (const char* id : { "Pay", "Log", "Audit" }) {
        EXPECT_EQ(r.model.elements.find(id)->kind, "uml:interface") << id;
    }
}

TEST(PlantUml, ALollipopNamingAnInterfaceClassIsThatInterface)
{
    ImportResult r = import_plantuml(R"(@startuml
interface Pay
class Shop
class Order
Pay ()-- Shop
Order ()-- Shop
@enduml)");
    EXPECT_EQ(r.model.elements.find("Pay")->kind, "uml:interface");
    EXPECT_TRUE(r.model.elements.find("Pay")->classifiers.empty());
    ASSERT_EQ(r.model.relationships.size(), 1u);
    EXPECT_EQ(r.model.relationships.begin()->kind, std::optional<std::string>("uml:provides"));
    ASSERT_EQ(r.report.dropped.size(), 1u); // Order is a class
    EXPECT_EQ(r.report.dropped.front().line, std::optional<int>(6));
    // Declared after the lollipop, it is the same interface.
    ImportResult later
        = import_plantuml("@startuml\nclass Shop\nPay ()-- Shop\ninterface Pay\n@enduml\n");
    EXPECT_EQ(later.model.elements.find("Pay")->kind, "uml:interface");
    EXPECT_TRUE(later.model.elements.find("Pay")->classifiers.empty());
}

TEST(PlantUml, AComponentDiagramsInterfaceIsDrawnAsABall)
{
    ImportResult r = import_plantuml(
        "@startuml\n[Shop]\ninterface Pay\ninterface Log\n[Shop] -( Pay\nPay - [Bank]\n@enduml\n");
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped.front().message;
    EXPECT_EQ(r.model.elements.find("Pay")->kind, "uml:interface");
    EXPECT_EQ(r.model.elements.find("Log")->kind, "uml:interface"); // with no line too
    EXPECT_TRUE(r.model.elements.find("Log")->classifiers.empty());
    std::vector<std::string> lines;
    for (const auto& rel : r.model.relationships) {
        lines.push_back(
            rel.source.element + " " + rel.kind.value_or("-") + " " + rel.target.element);
    }
    EXPECT_EQ(
        lines, (std::vector<std::string> { "Shop uml:requires Pay", "Bank uml:provides Pay" }));
}

TEST(PlantUml, ReadsLinesToAnInterfaceCircleAsProvidedOrRequired)
{
    // A plain line provides it; a socket (`-(`) or a dashed use (`..>`) requires it, which way
    // round it is written.
    ImportResult r = import_plantuml(R"(@startuml
() Pay
() Log
[Bank] - Pay
Pay -- [Ledger]
[Shop] ..> Pay : <<use>>
[Shop] -( Log
Log )- [Till]
[Shop] --> [Bank]
[Shop] -( [Bank]
@enduml)");
    // An element that provides or requires one is a UML component; a socket elsewhere says nothing.
    EXPECT_EQ(r.model.elements.find("Shop")->kind, "uml:component");
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_EQ(r.report.dropped.front().line, std::optional<int>(10));
    std::vector<std::string> lines;
    for (const auto& rel : r.model.relationships) {
        lines.push_back(rel.source.element + " " + rel.kind.value_or("-") + " " + rel.target.element
            + (rel.label ? " " + *rel.label : ""));
    }
    EXPECT_EQ(lines,
        (std::vector<std::string> { "Bank uml:provides Pay", "Ledger uml:provides Pay",
            "Shop uml:requires Pay", "Shop uml:requires Log", "Till uml:requires Log",
            "Shop - Bank" }));
}

TEST(PlantUml, ALineTurnedToRunFromTheElementKeepsWhereItsArrowPutIt)
{
    // `Pay -up- [Ledger]` puts Ledger above Pay, whichever way the line now runs.
    ImportResult r = import_plantuml("@startuml\n() Pay\nPay -up- [Ledger]\n@enduml\n");
    const std::string text = dsl::print(r.model);
    EXPECT_NE(text.find("Ledger -[uml:provides]-> Pay"), std::string::npos) << text;
    EXPECT_NE(text.find("pin Pay below Ledger"), std::string::npos) << text;
}

TEST(PlantUml, PortsInAComponentArePortsOfIt)
{
    ImportResult r = import_plantuml(R"(@startuml
component API {
  port http
  portin admin
}
component Client
Client --> http
Client --> admin
@enduml)");
    const Element* http = r.model.elements.find("API.http");
    ASSERT_NE(http, nullptr);
    EXPECT_EQ(http->kind, "port");
    EXPECT_EQ(http->parent, std::optional<ElementId>("API"));
    const Element* admin = r.model.elements.find("API.admin");
    ASSERT_NE(admin, nullptr);
    EXPECT_EQ(admin->kind, "port");
    std::vector<std::string> ends;
    for (const auto& rel : r.model.relationships) {
        ends.push_back(rel.source.element + " -> " + rel.target.element);
    }
    EXPECT_EQ(ends, (std::vector<std::string> { "Client -> API.http", "Client -> API.admin" }));
    // What it writes reads back without errors.
    for (const auto& d : dsl::parse(dsl::print(r.model)).diagnostics) {
        EXPECT_NE(d.severity, dsl::Severity::Error) << d.message;
    }
}

TEST(PlantUml, ClassDiagramWithPreprocessor)
{
    const char* src = R"(@startuml
!define ENTITY(name) class name <<entity>>
!$prefix = "Shop"
ENTITY(Order)
class Customer {
  +name: String
  +orders(): List
}
Customer "1" --> "*" Order : $prefix places
@enduml)";
    ImportResult r = import_plantuml(src);
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
    ASSERT_EQ(r.model.elements.size(), 2u);
    const Element& order = *r.model.elements.find("Order");
    EXPECT_EQ(order.classifiers, (std::vector<std::string> { "entity" }));
    const Element& customer = *r.model.elements.find("Customer");
    EXPECT_EQ(customer.compartments,
        (std::vector<Compartment> {
            { "attribute", { "+name: String" } }, { "method", { "+orders(): List" } } }));
    EXPECT_FALSE(customer.properties.find("uml.methods"));
    ASSERT_EQ(r.model.relationships.size(), 1u);
    const Relationship& rel = *r.model.relationships.begin();
    EXPECT_EQ(rel.label, std::optional<std::string>("Shop places"));
    EXPECT_EQ(rel.source_end.multiplicity, std::optional<std::string>("1"));
    EXPECT_EQ(rel.target_end.multiplicity, std::optional<std::string>("*"));
    EXPECT_TRUE(rel.properties.empty());
}

TEST(PlantUml, SequenceWithFrames)
{
    const char* src = R"(@startuml
actor User
participant "Web App" as web
User -> web ++ : login
alt ok
  web --> User : token
else failed
  web --> User : error
end
return done
@enduml)";
    ImportResult r = import_plantuml(src);
    const View& v = *r.model.views.begin();
    EXPECT_EQ(v.layout.algorithm, "sequence");
    ASSERT_TRUE(v.scenario);
    const auto& steps = r.model.scenarios.find(*v.scenario)->steps;
    ASSERT_GE(steps.size(), 3u);
    const auto& frame = std::get<SequenceFrame>(steps[2]);
    EXPECT_EQ(frame.frame, FrameKind::Alt);
    ASSERT_EQ(frame.sections.size(), 2u);
    EXPECT_EQ(frame.sections[1].label, std::optional<std::string>("failed"));
    EXPECT_EQ(r.model.elements.find("web")->name, "Web App");
}

namespace {

    std::string repeated(std::string_view text, std::size_t times)
    {
        std::string out;
        for (std::size_t i = 0; i < times; ++i) {
            out += text;
        }
        return out;
    }

    /// The name of the class `$x` names when `lines` have run, and what the import reported.
    std::pair<std::string, std::vector<std::string>> value_of(const std::string& lines)
    {
        const ImportResult r
            = import_plantuml("@startuml\n" + lines + "\nclass \"$x\" as Named\n@enduml\n");
        std::vector<std::string> messages;
        for (const auto& d : r.report.dropped) {
            messages.push_back(d.message);
        }
        const Element* named = r.model.elements.find("Named");
        return { named ? named->name : "", messages };
    }

    using Messages = std::vector<std::string>;

} // namespace

TEST(PlantUml, AnExpressionNestsUpToALimit)
{
    const Messages too_deep { "Expression is nested too deep" };
    const std::pair<std::string, std::string> shapes[] {
        { "1 ? ", " : \"no\"" }, // the branch taken
        { "0 ? \"no\" : ", "" }, // the other one
        { "(", ")" },
        { "!!", "" },
        { "- -", "" },
        { "%string(", ")" },
    };
    for (const auto& [before, after] : shapes) {
        SCOPED_TRACE(before);
        const auto nested = [&](std::size_t levels) {
            return "!$x = " + repeated(before, levels) + "7" + repeated(after, levels);
        };
        const auto [fits, none] = value_of(nested(50));
        EXPECT_EQ(fits, before == "!!" ? "1" : "7");
        EXPECT_EQ(none, Messages { });
        EXPECT_EQ(value_of(nested(20'000)).second, too_deep);
    }
    // The line after it is read as ever.
    EXPECT_EQ(value_of("!$y = " + repeated("(", 20'000) + "\n!$x = \"next\"").first, "next");
}

TEST(PlantUml, AnExpressionsDepthCountsTheFunctionsItCalls)
{
    // Within the depth of calls and within each expression's own, but not together.
    std::string functions;
    for (int i = 0; i < 10; ++i) {
        functions += "!function $f" + std::to_string(i) + "()\n!return " + repeated("(", 60) + "$f"
            + std::to_string(i + 1) + "()" + repeated(")", 60) + "\n!endfunction\n";
    }
    functions += "!function $f10()\n!return \"done\"\n!endfunction\n!$x = ";
    EXPECT_EQ(value_of(functions + "$f8()"), (std::pair { std::string("done"), Messages { } }));
    EXPECT_EQ(value_of(functions + "$f0()").second, (Messages { "Expression is nested too deep" }));
}

// What a crafted file repeats 2^40 times stops at a limit.
const Messages kTooMuch { "Variables, macros and calls repeat too much; the rest is left out" };

TEST(PlantUml, FunctionsThatCallTheNextOneTwiceComeToAnEnd)
{
    std::string calls;
    for (int i = 0; i < 40; ++i) {
        const std::string next = "$f" + std::to_string(i + 1) + "()";
        calls += "!function $f" + std::to_string(i) + "()\n!return " + next + " + " + next
            + "\n!endfunction\n";
    }
    EXPECT_EQ(value_of(calls + "!function $f40()\n!return 1\n!endfunction\n!$x = $f0()").second,
        kTooMuch);
}

TEST(PlantUml, CallsAndExpressionsReachTheirLimitsTogether)
{
    // 49 procedures and functions, and as many levels of parentheses as fit in the last.
    std::string nested;
    for (int i = 0; i < 49; ++i) {
        const std::string next = std::to_string(i + 1);
        nested += "!procedure $p" + std::to_string(i) + "()\n!if 1\n$p" + next
            + "()\n!endif\n!endprocedure\n";
    }
    const auto last = [&](std::size_t levels) {
        return value_of(nested + "!procedure $p49()\n!global $x = " + repeated("(", levels) + "7"
            + repeated(")", levels) + "\n!endprocedure\n$p0()");
    };
    // A level of parentheses is two of the 400, and so is the value in them.
    EXPECT_EQ(last(199), (std::pair { std::string("7"), Messages { } }));
    EXPECT_EQ(last(200).second, (Messages { "Expression is nested too deep" }));
}

TEST(PlantUml, LongFunctionsAndProceduresCountTheirLines)
{
    EXPECT_EQ(value_of("!function $f() !return 1" + repeated("+1", 5'000) + "\n"
                  + repeated("!$x = $f()\n", 300))
                  .second,
        kTooMuch);
    EXPECT_EQ(value_of("!procedure $p()\n" + repeated("\n", 5'000) + "!endprocedure\n"
                  + repeated("$p()\n", 300))
                  .second,
        kTooMuch);
}

TEST(PlantUml, NothingIsLookedUpPastTheLimit)
{
    const auto start = std::chrono::steady_clock::now();
    const std::string function
        = "!function $f()\n!return 1\n'" + std::string(2'000'000, 'x') + "\n!endfunction\n";
    EXPECT_EQ(value_of(function + "!$x = " + repeated("$f() + ", 100'000) + "1").second, kTooMuch);
    // So is a long value, in an expression and in the text of a line.
    const std::string value = "!$y = \"" + std::string(2'000'000, 'x') + "\"\n";
    EXPECT_EQ(value_of(value + "!$x = " + repeated("$y + ", 100'000) + "1").second, kTooMuch);
    EXPECT_EQ(value_of(value + repeated("$y ", 100'000)).second, kTooMuch);
    // Looking for a text that nearly matches at each place.
    const std::string hay = "!$y = \"" + std::string(1'500'000, 'a') + "\"\n!$z = \""
        + std::string(700'000, 'a') + "b\"\n";
    EXPECT_EQ(value_of(hay + "!$x = %strpos($y, $z)").second, kTooMuch);
    // A call without its end is searched for to the end of the line.
    EXPECT_EQ(value_of(repeated("%upper(", 40'000)).second, kTooMuch);
    // About 9 s under the sanitizers; copying the function for each call takes minutes.
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(40));
}

TEST(PlantUml, PartsOfAFileCountOnlyForThemselves)
{
    PlantUmlOptions options;
    options.resolve
        = [](const std::string& path,
              const std::optional<std::string>&) -> std::optional<std::vector<IncludedFile>> {
        return std::vector<IncludedFile> { { path,
            std::string(60'000, '\n')
                + "!startsub S1\n!endsub\n!startsub S2\n!endsub\n!startsub S3\n!endsub\n" } };
    };
    const ImportResult r = import_plantuml("@startuml\n!includesub big!S1\n!includesub big!S2\n"
                                           "!includesub big!S3\n!procedure $p()\n"
            + repeated("\n", 5'000) + "!endprocedure\n" + repeated("$p()\n", 65)
            + "class A\n@enduml\n",
        options);
    ASSERT_EQ(r.report.dropped.size(), 1U);
    EXPECT_EQ(r.report.dropped[0].message, kTooMuch[0]);
}

TEST(PlantUml, ManyCallsInALargeDiagramStayWithinTheLimits)
{
    const std::string source = "!function $name($n) !return \"Service \" + $n\n"
                               "!procedure $service($n, $kind=\"service\")\n"
                               "!$x = $name($n)\n!endprocedure\n!$x = \"\"\n"
        + repeated("$service(\"orders and invoices\")\n", 5'000);
    EXPECT_EQ(value_of(source).second, Messages { });
}

TEST(PlantUml, RecursionIsReportedOnceForALine)
{
    EXPECT_EQ(value_of("!function $f()\n!return $f() + 1\n!endfunction\n!$x = $f()").second,
        (Messages { "Preprocessor recursion is too deep" }));
}

TEST(PlantUml, MacrosAreFoundInLinearTime)
{
    const auto start = std::chrono::steady_clock::now();
    std::string macros;
    for (int i = 0; i < 8'000; ++i) {
        macros += "!define N" + std::to_string(i) + " x\n";
    }
    EXPECT_EQ(value_of(macros + "' long\nclass \"" + repeated("word ", 40'000) + "\" as L").second,
        Messages { });
    const auto calls = value_of("!define P(x) x\nclass \"" + repeated("P(1) ", 40'000) + "\" as L");
    EXPECT_EQ(calls.second, kTooMuch);
    // About 3 s under the sanitizers; a search for each macro takes minutes.
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(40));
}

TEST(PlantUml, AVariableThatDoublesComesToAnEnd)
{
    EXPECT_EQ(value_of("!$x = \"ab\"\n" + repeated("!$x = $x + $x\n", 60)).second, kTooMuch);
}

TEST(PlantUml, MacrosThatDoubleComeToAnEnd)
{
    std::string macros;
    for (int i = 40; i > 0; --i) {
        const std::string next = "M" + std::to_string(i - 1);
        macros += "!define M" + std::to_string(i) + " " + next + " " + next + "\n";
    }
    // A name is a whole word, also next to itself.
    EXPECT_EQ(value_of("!define M ab\n!$x = \"M M,M $M xM Mx\"").first, "ab ab,ab $M xM Mx");
    EXPECT_EQ(value_of(macros + "!define M0 0123456789\nnote \"M40\" as N").second, kTooMuch);
}

// Arrows between states are transitions, whichever way they point, and a pseudostate is
// its kind, which says its stereotype.
TEST(PlantUml, AStateDiagramIsWrittenInTheUmlKinds)
{
    ImportResult r = import_plantuml("@startuml\n"
                                     "state check <<choice>>\n"
                                     "state split <<fork>>\n"
                                     "state merge <<join>>\n"
                                     "state done <<end>>\n"
                                     "state Paid <<slow>>\n"
                                     "[*] --> check : start\n"
                                     "check -up-> split\n"
                                     "merge <-- split\n"
                                     "merge -[#red]-> Paid\n"
                                     "Paid -[dashed]-> done\n"
                                     "Paid --> Paid : again\n"
                                     "@enduml\n");
    EXPECT_TRUE(r.report.dropped.empty());
    const std::string text = dsl::print(r.model);
    for (const char* line :
        { "  check = uml:decision\n", "  split = uml:fork\n", "  merge = uml:join\n",
            "  done = uml:final\n", "  Paid = uml:state classifier \"slow\"\n",
            "start1 -[uml:transition]-> check \"start\"\n", "check -[uml:transition]-> split\n",
            "split -[uml:transition]-> merge\n", "merge -[uml:transition]-> Paid\n",
            "Paid_done = Paid -[uml:transition]-> done\n",
            "Paid -[uml:transition]-> Paid \"again\"\n" }) {
        EXPECT_NE(text.find(line), std::string::npos) << line << "\n" << text;
    }
    EXPECT_EQ(text.find("endArrow"), std::string::npos) << text;
    // Only the dashed one has a look of its own.
    ASSERT_EQ(r.model.styles.size(), 1u) << text;
    EXPECT_EQ(r.model.styles[0].kind, "Paid_done");
    EXPECT_EQ(r.model.styles[0].style.size(), 1u);
    EXPECT_TRUE(r.model.styles[0].style.find("dashed"));
    EXPECT_TRUE(dsl::parse(text).diagnostics.empty()) << text;
}

// `state check <<choice>>` after an arrow that names it makes the state the arrow declared a
// choice.
TEST(PlantUml, AStateDeclaredAfterItsArrowsIsStillItsPseudostate)
{
    ImportResult r = import_plantuml("@startuml\n"
                                     "Idle --> check\n"
                                     "check --> split\n"
                                     "split --> Late\n"
                                     "state check <<choice>>\n"
                                     "state split <<Fork>>\n"
                                     "state Late <<slow>>\n"
                                     "Late --> back\n"
                                     "state back <<history>>\n"
                                     "@enduml\n");
    const std::string text = dsl::print(r.model);
    for (const char* line : { "  Idle = uml:state\n", "  check = uml:decision\n",
             "  split = uml:fork\n", "  Late = uml:state classifier \"slow\"\n",
             "  back = process classifier \"history\"\n", "Late -[uml:transition]-> back\n" }) {
        EXPECT_NE(text.find(line), std::string::npos) << line << "\n" << text;
    }
    EXPECT_TRUE(dsl::parse(text).diagnostics.empty()) << text;
}

// Only an arrow between states is a transition: not one between classes, from an actor or with
// multiplicities, and one between states is also in a diagram read as another type.
TEST(PlantUml, OnlyAnArrowBetweenStatesIsATransition)
{
    ImportResult mixed = import_plantuml("@startuml\n"
                                         "allow_mixing\n"
                                         "[*] --> S\n"
                                         "state S\n"
                                         "state T\n"
                                         "class Order\n"
                                         "class Item\n"
                                         "actor U\n"
                                         "Order --> Item\n"
                                         "U --> S\n"
                                         "label L\n"
                                         "S --> L\n"
                                         "T -- S\n"
                                         "T <--> S\n"
                                         "S \"1\" --> \"2\" T\n"
                                         "@enduml\n");
    std::string text = dsl::print(mixed.model);
    EXPECT_NE(text.find("start1 -[uml:transition]-> S"), std::string::npos) << text;
    for (const char* line :
        { "Order -[uml:transition]", "U -[uml:transition]", "S -[uml:tr", "T -[uml:tr" }) {
        EXPECT_EQ(text.find(line), std::string::npos) << line << "\n" << text;
    }
    EXPECT_NE(text.find("Order -[uml:associates]-> Item"), std::string::npos) << text;

    ImportResult components = import_plantuml("@startuml\n"
                                              "component A\n"
                                              "component B\n"
                                              "component C\n"
                                              "A --> B\n"
                                              "[D] --> C\n"
                                              "[E] --> C\n"
                                              "state S\n"
                                              "state T <<choice>>\n"
                                              "S --> T\n"
                                              "state h <<history>>\n"
                                              "T --> h\n"
                                              "@enduml\n");
    text = dsl::print(components.model);
    EXPECT_NE(text.find("A_B = A -> B"), std::string::npos) << text;
    EXPECT_NE(text.find("S -[uml:transition]-> T"), std::string::npos) << text;
    EXPECT_NE(text.find("T -[uml:transition]-> h"), std::string::npos) << text;

    // An element named `uml` takes the library's usual alias.
    ImportResult alias
        = import_plantuml("@startuml\nstate uml <<history>>\numl --> S\nS --> T\n@enduml\n");
    text = dsl::print(alias.model);
    EXPECT_NE(text.find("uml -[uml2:transition]-> S"), std::string::npos) << text;
    EXPECT_NE(text.find("S -[uml2:transition]-> T"), std::string::npos) << text;
}

// A pseudostate holds nothing, so a state that has contents stays a state.
TEST(PlantUml, AStateWithContentsIsNotMadeAPseudostate)
{
    ImportResult r = import_plantuml("@startuml\n"
                                     "state Active {\n"
                                     "  Off --> On\n"
                                     "}\n"
                                     "state Active <<end>>\n"
                                     "@enduml\n");
    const std::string text = dsl::print(r.model);
    EXPECT_NE(text.find("Active = uml:state classifier \"end\" {"), std::string::npos) << text;
    EXPECT_TRUE(dsl::parse(text).diagnostics.empty()) << text;
}

TEST(PlantUml, IncludesThatNeverEndAreLeftOut)
{
    // A name spelled another way each time, for the same file or for ever new ones.
    const std::string deeper = "!$p = $p + \"./\"\n!include $p a.puml\nclass A\n";
    const std::string source = "@startuml\n!$p = \"\"\n" + deeper + "@enduml\n";
    for (const bool same_file : { true, false }) {
        PlantUmlOptions options;
        options.resolve
            = [&](const std::string& path,
                  const std::optional<std::string>&) -> std::optional<std::vector<IncludedFile>> {
            return std::vector<IncludedFile> { { same_file ? "a.puml" : path, deeper } };
        };
        const ImportResult r = import_plantuml(source, options);
        ASSERT_EQ(r.report.dropped.size(), 1U);
        const std::string expected = same_file ? "Include left out, it includes itself: "
                                               : "Include left out, nested more than 50 deep: ";
        EXPECT_EQ(r.report.dropped[0].message.substr(0, expected.size()), expected);
        EXPECT_TRUE(r.model.elements.find("A"));
    }

    PlantUmlOptions large;
    large.resolve
        = [](const std::string& path,
              const std::optional<std::string>&) -> std::optional<std::vector<IncludedFile>> {
        return std::vector<IncludedFile> { { path,
            std::string(path == "b" ? kMaxIncludedBytes : 1, ' ') } };
    };
    const ImportResult r = import_plantuml(
        "@startuml\n!include a\n!include b\n!include c\nclass A\n@enduml\n", large);
    ASSERT_EQ(r.report.dropped.size(), 1U);
    EXPECT_EQ(r.report.dropped[0].message,
        "Includes left out: an import reads at most 10000 files and 16 MB");
}

TEST(PlantUml, C4WithDirectionsAndIncludes)
{
    const char* src = R"(@startuml
!include <C4/C4_Container>
Person(user, "User")
System_Boundary(s, "Shop") {
  Container(api, "API", "Go")
}
Rel_R(user, api, "Uses")
@enduml)";
    ImportResult r = import_plantuml(src);
    EXPECT_TRUE(r.report.dropped.empty());
    EXPECT_EQ(r.model.elements.find("s.api")->classifiers, (std::vector<std::string> { "Go" }));
    const View& v = *r.model.views.begin();
    ASSERT_EQ(v.hints.size(), 1u);
    EXPECT_EQ(std::get<PinHint>(v.hints[0]).placement, Placement::RightOf);
}

TEST(PlantUml, AC4TagsColourNameIsWrittenAsTheDocumentWritesIt)
{
    // PlantUML writes a colour name after a #, which no renderer reads.
    const char* src = R"(@startuml
!include <C4/C4_Container>
AddElementTag("legacy", $bgColor="#Orange", $fontColor="white", $borderColor="#LightGray")
Container(api, "API", "Go", $tags="legacy")
@enduml)";
    ImportResult r = import_plantuml(src);
    const auto rule = std::ranges::find_if(
        r.model.styles, [](const StyleRule& s) { return s.style.find("fill") != nullptr; });
    ASSERT_NE(rule, r.model.styles.end());
    EXPECT_EQ(*rule->style.find("fill"), "orange");
    EXPECT_EQ(*rule->style.find("fontColor"), "white");
    EXPECT_EQ(*rule->style.find("stroke"), "lightgray");
}

TEST(PlantUml, C4DatabasesAndQueuesAreTheirKinds)
{
    const char* src = R"(@startuml
!include <C4/C4_Container>
System_Boundary(s, "Shop") {
  ContainerDb(db, "Orders", "Postgres")
  ContainerQueue(bus, "Events", "Kafka")
}
SystemDb(ledger, "Ledger")
SystemQueue_Ext(feed, "Partner feed")
ContainerDb_Ext(crm, "CRM")
Container_Boundary(c, "Orders") {
  ComponentDb(cache, "Cache")
  ComponentQueue(jobs, "Jobs")
}
@enduml)";
    ImportResult r = import_plantuml(src);
    EXPECT_TRUE(r.report.dropped.empty());
    for (const auto& [id, kind] : { std::pair { "s.db", "database" }, { "s.bus", "queue" },
             { "ledger", "database" }, { "feed", "queue" }, { "crm", "database" },
             { "c.cache", "database" }, { "c.jobs", "queue" } }) {
        const Element* e = r.model.elements.find(id);
        ASSERT_TRUE(e) << id;
        EXPECT_EQ(e->kind, kind) << id;
        EXPECT_FALSE(e->shape) << id;
    }
    for (const char* id : { "feed", "crm" }) {
        const auto& tags = r.model.elements.find(id)->tags;
        EXPECT_NE(std::find(tags.begin(), tags.end(), "external"), tags.end()) << id;
    }
}

TEST(PlantUml, AQueueKeywordIsAQueue)
{
    ImportResult component
        = import_plantuml("@startuml\nqueue \"Jobs\" as jobs\ndatabase \"DB\" as db\n@enduml");
    const Element* jobs = component.model.elements.find("jobs");
    ASSERT_TRUE(jobs);
    EXPECT_EQ(jobs->kind, "queue");
    EXPECT_FALSE(jobs->shape);
    EXPECT_EQ(component.model.elements.find("db")->kind, "database");
    // Two participants outweigh the one component-diagram keyword, so this is a sequence
    // diagram.
    ImportResult sequence = import_plantuml(
        "@startuml\nparticipant A\nparticipant B\nqueue Q\nA -> Q : push\n@enduml");
    EXPECT_TRUE(sequence.report.dropped.empty());
    ASSERT_EQ(sequence.model.scenarios.size(), 1u);
    const Element* q = sequence.model.elements.find("Q");
    ASSERT_TRUE(q);
    EXPECT_EQ(q->kind, "queue");
    EXPECT_FALSE(q->shape);
}

TEST(PlantUml, SequenceCreateDestroyGatesAndLostMessagesKeepTheirMeaning)
{
    ImportResult r = import_plantuml(R"(@startuml
participant A
participant B
create C
A -> C : make
[-> A : call
A ->] : out
-> A : tick
A -> : ping
destroy C
@enduml)");
    ASSERT_EQ(r.model.scenarios.size(), 1u);
    const auto& steps = r.model.scenarios.begin()->steps;
    ASSERT_EQ(steps.size(), 6u);
    EXPECT_TRUE(std::get<SequenceMessage>(steps[0]).create);
    EXPECT_EQ(std::get<SequenceMessage>(steps[1]).from_end, MessageEnd::Gate);
    EXPECT_EQ(std::get<SequenceMessage>(steps[2]).to_end, MessageEnd::Gate);
    EXPECT_EQ(std::get<SequenceMessage>(steps[3]).from_end, MessageEnd::Found);
    EXPECT_EQ(std::get<SequenceMessage>(steps[4]).to_end, MessageEnd::Lost);
    EXPECT_EQ(std::get<SequenceDestroy>(steps[5]).element, "C");
    // What the importer writes reads back the same.
    auto again = dsl::parse(dsl::print(r.model));
    EXPECT_TRUE(test::errors(again).empty());
    EXPECT_EQ(again.model.scenarios.begin()->steps, steps);
}

TEST(PlantUml, ACreateTheLanguageCannotWriteIsReportedOnce)
{
    for (const char* steps : { "C -> C : self\n", "activate C\nA -> C : later\n" }) {
        SCOPED_TRACE(steps);
        ImportResult r = import_plantuml(
            std::string("@startuml\nparticipant A\ncreate C\n") + steps + "@enduml");
        EXPECT_EQ(
            std::count_if(r.report.dropped.begin(), r.report.dropped.end(),
                [](const auto& w) { return w.message.find("create C") != std::string::npos; }),
            1);
    }
}

TEST(PlantUml, ReversedGatesKeepTheirDirectionAndRefusedStepsAreDropped)
{
    ImportResult r = import_plantuml(R"(@startuml
participant A
participant B
create C
C -> A : first
A -> C : later
[<- A : out
A <-] : in
destroy B
A -> B : after
-[#red]> A : found red
A -[#blue]> : lost blue
@enduml)");
    const auto& steps = r.model.scenarios.begin()->steps;
    ASSERT_EQ(steps.size(), 7u);
    // Colour brackets are not gates.
    EXPECT_EQ(std::get<SequenceMessage>(steps[5]).from_end, MessageEnd::Found);
    EXPECT_EQ(std::get<SequenceMessage>(steps[6]).to_end, MessageEnd::Lost);
    EXPECT_TRUE(std::any_of(r.report.dropped.begin(), r.report.dropped.end(),
        [](const auto& w) { return w.message.find("create C") != std::string::npos; }));
    EXPECT_FALSE(std::get<SequenceMessage>(steps[1]).create); // C took part already
    const auto& out = std::get<SequenceMessage>(steps[2]);
    EXPECT_EQ(out.from, "A");
    EXPECT_EQ(out.to_end, MessageEnd::Gate);
    const auto& in = std::get<SequenceMessage>(steps[3]);
    EXPECT_EQ(in.to, "A");
    EXPECT_EQ(in.from_end, MessageEnd::Gate);
    EXPECT_TRUE(std::holds_alternative<SequenceDestroy>(steps[4]));
    EXPECT_TRUE(test::errors(dsl::parse(dsl::print(r.model))).empty());
}

} // namespace plantuml_test
