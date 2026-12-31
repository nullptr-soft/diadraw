// Canvas edits of the kinds a document declares (op::AddKind, UpdateKind, RenameKind, RemoveKind):
// the text they write. Each changes only what it is about, so comments, alignment and the order
// things were written in stay as they were.

#include <gtest/gtest.h>

#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/json.hpp"

namespace kind_update_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    /// Kinds that everything can name: elements, lines, other kinds, style blocks and views.
    const std::string kSource = R"(// The flow
import "uml"

theme brand {
  style phase { stroke "#08427b" } // in the theme
  style person { fill "#ffffff" }
}

// A phase of the work
kind phase = process { // drawn large
  shape ellipse
  fill "#fef3c7"   // pale
  strokeWidth 2
  compartment risk "risks" // what may go wrong
}

kind late = phase /* slower */ { dashed true }
kind   weak = relationship { dashed true }
kind ping = async { }

style phase { fontSize 14 }
style phase tag "old" { opacity 50 }
style relationship weak { stroke "#999999" }

model {
  draft = phase "The phase" risk "slips"   // first
  review = late "In review"
  who = system "phase" {
    note1 = phase tag "phase"
  }
  draft -[weak]-> review "phase" // soon
  draft <-[weak]-> who
  a = who -[ping]-> review
}

view main {
  include phase who // both
  exclude phase tag "old"
  align phase tag "phase"
}
)";

    /// `op` made to `source`, which must keep everything but what the edit is about.
    std::string update(const Operation& op, const std::string& source)
    {
        auto r = update_source(source, op);
        EXPECT_TRUE(r.ok()) << (r.ok() ? "" : r.error().message);
        if (!r.ok()) {
            return { };
        }
        for (const auto& d : r->result.diagnostics) {
            EXPECT_NE(d.severity, Severity::Error) << d.message << "\n" << r->source;
        }
        EXPECT_EQ(print(r->result.model), print(r->model));
        EXPECT_TRUE(r->minimal) << r->source;
        return r->source;
    }

    /// Why `op` is refused in `source`.
    std::string refusal(const Operation& op, const std::string& source)
    {
        auto r = update_source(source, op);
        EXPECT_FALSE(r.ok()) << (r.ok() ? r->source : "");
        return r.ok() ? "" : r.error().message;
    }

    KindDef kind(const std::string& source, std::string_view name)
    {
        const Model model = parse(source).model;
        const KindDef* found = find_kind(model.kinds, name);
        EXPECT_TRUE(found) << name;
        return found ? *found : KindDef { };
    }

    /// `text` with each `from` in it replaced by `to`, which must be there.
    std::string replaced(std::string text, std::string_view from, std::string_view to)
    {
        auto at = text.find(from);
        EXPECT_NE(at, std::string::npos) << from;
        for (; at != std::string::npos; at = text.find(from, at + to.size())) {
            text.replace(at, from.size(), to);
        }
        return text;
    }

} // namespace

TEST(KindEdits, TheSourceHasNoErrors)
{
    for (const auto& d : parse(kSource).diagnostics) {
        EXPECT_NE(d.severity, Severity::Error) << d.message;
    }
}

TEST(KindEdits, ANewKindGoesAfterTheOthersOrAboveTheStyleBlocks)
{
    KindDef k { "step", "process", std::nullopt, { } };
    EXPECT_EQ(update(op::AddKind { k, { } }, kSource),
        replaced(kSource, "kind ping = async { }\n",
            "kind ping = async { }\n\nkind step = process {}\n"));
    k.shape = "hexagon";
    k.compartments = { { "risk", "risks", { }, false } };
    k.style.set("fill", "#ffffff");
    const std::string written = "kind step = process {\n  shape hexagon\n  compartment risk "
                                "\"risks\"\n  fill \"#ffffff\"\n}\n";
    const std::string model = "model {\n  a = person // me\n}\n";
    EXPECT_EQ(update(op::AddKind { k, { } }, model), written + "\n" + model);
    EXPECT_EQ(
        update(op::AddKind { k, { } }, "// look\nstyle person { fill \"#ffffff\" }\n\n" + model),
        written + "\n// look\nstyle person { fill \"#ffffff\" }\n\n" + model);
    EXPECT_EQ(update(op::AddKind { k, { } }, "import \"uml\"\n\ntheme dark\n\n" + model),
        "import \"uml\"\n\ntheme dark\n\n" + written + "\n" + model);
    // The first of them.
    EXPECT_EQ(update(op::AddKind { k, 0 }, "kind z = person { }\n\n" + model),
        written + "\nkind z = person { }\n\n" + model);
}

TEST(KindEdits, AKindTakesAFreeName)
{
    const auto named = [](std::string_view name) {
        return op::AddKind { { std::string(name), "process", std::nullopt, { } }, { } };
    };
    EXPECT_EQ(refusal(named("phase"), kSource), "Kind \"phase\" is already declared");
    EXPECT_EQ(refusal(named("two words"), kSource), "Kind name \"two words\" is not a name");
    EXPECT_EQ(refusal(named("process"), kSource),
        "\"process\" is a built-in kind: give yours another name");
    EXPECT_EQ(
        refusal(named("note"), kSource), "\"note\" is a built-in kind: give yours another name");
    EXPECT_EQ(refusal(named("tag"), kSource),
        "\"tag\" is a word of the language: give the kind another name");
    EXPECT_EQ(
        refusal(named("draft"), kSource), "\"draft\" is an element: give the kind another name");
    EXPECT_EQ(refusal(named("note1"), kSource),
        "\"who.note1\" is an element: give the kind another name");
    EXPECT_EQ(refusal(named("a"), kSource), "\"a\" is a line: give the kind another name");
    // One that an element has already, though nothing declares it, can be declared.
    EXPECT_EQ(update(named("step"), "model {\n  s = step\n}\n"),
        "kind step = process {}\n\nmodel {\n  s = step\n}\n");
}

TEST(KindEdits, RenamingAKindChangesOnlyItsNameWhereverItStands)
{
    const std::string renamed = update(op::RenameKind { "phase", "stage" }, kSource);
    std::string expected = replaced(kSource, "style phase", "style stage");
    expected = replaced(expected, "kind phase", "kind stage");
    expected = replaced(expected, "= phase", "= stage");
    expected = replaced(expected, "include phase", "include stage");
    expected = replaced(expected, "exclude phase", "exclude stage");
    expected = replaced(expected, "align phase", "align stage");
    EXPECT_EQ(renamed, expected);
    EXPECT_EQ(
        update(op::RenameKind { "weak", "soft" }, kSource), replaced(kSource, "weak", "soft"));
    EXPECT_EQ(update(op::RenameKind { "weak", "weak" }, kSource), kSource);
}

TEST(KindEdits, RenamingAKindNeedsAFreeName)
{
    EXPECT_EQ(refusal(op::RenameKind { "nope", "x" }, kSource), "Kind \"nope\" not found");
    EXPECT_EQ(
        refusal(op::RenameKind { "phase", "late" }, kSource), "Kind \"late\" is already declared");
    EXPECT_EQ(refusal(op::RenameKind { "phase", "who" }, kSource),
        "\"who\" is an element: give the kind another name");
    // What has it would become of this kind.
    EXPECT_EQ(refusal(op::RenameKind { "phase", "step" },
                  "kind phase = process { }\nmodel {\n  s = step\n}\n"),
        "\"s\" names a kind \"step\" already, which is not declared: give this one another name");
    const std::string names = " a kind \"step\" already, which is not declared: give this one "
                              "another name";
    for (const auto& [text, who] : std::vector<std::pair<std::string, std::string>> {
             { "kind z = step { }\n", "The kind \"z\"" },
             { "style step { fill \"#ff0000\" }\n", "A style block" },
             { "theme t { style step { fill \"#ff0000\" } }\n", "The theme \"t\"" },
             { "view v {\n  include *\n  exclude step tag \"x\"\n}\n", "The view \"v\"" } }) {
        EXPECT_EQ(refusal(op::RenameKind { "phase", "step" }, "kind phase = process { }\n" + text),
            who + " names" + names);
    }
    // One that is an error in a view, as there is no such element.
    EXPECT_EQ(refusal(op::RenameKind { "phase", "step" },
                  "kind phase = process { }\nview v {\n  include step\n}\n"),
        "Line 3 names" + names);
}

TEST(KindEdits, RemovingAKindPutsTheOneItIsBuiltOnInItsPlace)
{
    const std::string source = R"(kind phase = process { // drawn large
  fill "#fef3c7"
}
kind late = phase /* slower */ { dashed true }
kind weak = relationship { dashed true }
kind ping = weak { }
kind quick = async { }

theme brand {
  style phase { stroke "#08427b" } // in the theme
  style person { fill "#ffffff" }
}

// Phases
style phase { fontSize 14 }
style phase tag "old" { opacity 50 }
style person { fontSize 12 }

model {
  draft = phase "Draft"   // first
  review = late "phase"
  draft -[weak]-> review "soon" // so
  draft <-[weak]-> review
  draft -[quick]-> review
  draft <-[quick]-> review
}

view main {
  include draft
}
)";
    std::string expected
        = replaced(source, "kind phase = process { // drawn large\n  fill \"#fef3c7\"\n}\n", "");
    expected = replaced(expected, "= phase", "= process");
    expected = replaced(expected, "  style phase { stroke \"#08427b\" } // in the theme\n", "");
    expected = replaced(
        expected, "style phase { fontSize 14 }\nstyle phase tag \"old\" { opacity 50 }\n", "");
    EXPECT_EQ(update(op::RemoveKind { "phase" }, source), expected);

    expected = replaced(source, "kind weak = relationship { dashed true }\n", "");
    expected = replaced(expected, "kind ping = weak", "kind ping = relationship");
    expected = replaced(expected, " -[weak]-> ", " -> ");
    expected = replaced(expected, "<-[weak]->", "<->");
    EXPECT_EQ(update(op::RemoveKind { "weak" }, source), expected);

    expected = replaced(source, "kind quick = async { }\n", "");
    expected = replaced(expected, " -[quick]-> ", " ->> ");
    expected = replaced(expected, "<-[quick]->", "<-[async]->");
    EXPECT_EQ(update(op::RemoveKind { "quick" }, source), expected);
}

TEST(KindEdits, AKindThatIsNeededIsNotRemoved)
{
    EXPECT_EQ(refusal(op::RemoveKind { "phase" }, kSource),
        "View \"main\" picks elements by the kind \"phase\": change that first");
    const std::string bare = "kind thing { }\nkind other = thing { }\nmodel {\n  a = thing\n}\n";
    EXPECT_EQ(refusal(op::RemoveKind { "thing" }, bare),
        "Element \"a\" is a \"thing\", which is built on no kind it could be instead: give one of "
        "the two another kind first");
    EXPECT_EQ(update(op::RemoveKind { "thing" }, replaced(bare, "a = thing", "a = other")),
        "kind other { }\nmodel {\n  a = other\n}\n");
    // An element's lines in a compartment that only this kind has.
    const std::string lines = "kind req = process {\n  compartment risk\n}\n\n"
                              "model {\n  // the first\n  a = req risk \"high\"\n}\n";
    EXPECT_EQ(refusal(op::RemoveKind { "req" }, lines),
        "Element \"a\" has lines in the compartment \"risk\" of \"req\": remove them first");
    KindDef req = kind(lines, "req");
    req.compartments[0].name = "danger";
    EXPECT_EQ(refusal(op::UpdateKind { req }, lines),
        "Element \"a\" has lines in the compartment \"risk\" of \"req\": remove them first");
    // One built on it has the compartment itself.
    const std::string both = "kind req = process {\n  compartment risk\n}\n"
                             "kind own = req {\n  compartment risk\n}\n"
                             "model {\n  a = own risk \"high\"\n}\n";
    EXPECT_EQ(update(op::RemoveKind { "req" }, both),
        "kind own = process {\n  compartment risk\n}\nmodel {\n  a = own risk \"high\"\n}\n");
    EXPECT_EQ(refusal(op::RemoveKind { "remark" },
                  "kind remark = note { }\nmodel {\n  a = remark \"So\"\n}\n"),
        "Element \"a\" is a \"remark\", which is built on note, and no element is just a note: "
        "give it another kind first");
    // The rest of the file is in its body.
    EXPECT_NE(
        refusal(op::RemoveKind { "k" }, "kind k = process {\n  fill \"#ffffff\"\nfoo = 1\n"), "");
}

TEST(KindEdits, OnlyThePartOfAKindThatChangesIsWritten)
{
    KindDef k = kind(kSource, "phase");
    k.base = "component";
    k.shape = "hexagon";
    k.style.set("fill", "#ffffff");
    EXPECT_EQ(update(op::UpdateKind { k }, kSource),
        replaced(replaced(replaced(kSource, "phase = process", "phase = component"),
                     "shape ellipse", "shape hexagon"),
            "fill \"#fef3c7\"", "fill \"#ffffff\""));

    k = kind(kSource, "phase");
    k.base.reset();
    k.shape.reset();
    k.style = Style { { "fill", "#fef3c7" }, { "rounded", "1" } };
    EXPECT_EQ(update(op::UpdateKind { k }, kSource),
        replaced(replaced(replaced(kSource, "kind phase = process {", "kind phase {"),
                     "  shape ellipse\n", ""),
            "  strokeWidth 2\n  compartment risk \"risks\" // what may go wrong\n",
            "  compartment risk \"risks\" // what may go wrong\n  rounded true\n"));

    k = kind(kSource, "late");
    k.shape = "rounded";
    k.style.set("opacity", "50");
    EXPECT_EQ(update(op::UpdateKind { k }, kSource),
        replaced(kSource, "{ dashed true }\nkind   weak",
            "{ dashed true shape rounded opacity 50 }\nkind   weak"));
    EXPECT_EQ(update(op::UpdateKind { kind(kSource, "phase") }, kSource), kSource);
}

TEST(KindEdits, AShapeInQuotesOrSaidTwiceIsOneShape)
{
    const std::string source
        = "kind a = process {\n  shape ellipse // old\n  shape \"cloud\" // now\n"
          "  fill \"#ffffff\"\n}\n";
    KindDef k = kind(source, "a");
    EXPECT_EQ(k.shape, "cloud");
    k.shape = "hexagon";
    EXPECT_EQ(update(op::UpdateKind { k }, source), replaced(source, "cloud", "hexagon"));
    k.shape.reset();
    EXPECT_EQ(update(op::UpdateKind { k }, source), "kind a = process {\n  fill \"#ffffff\"\n}\n");
}

TEST(KindEdits, CompartmentsAreEditedOneByOne)
{
    const std::string source
        = "kind req = process {\n  compartment id // unique\n"
          "  compartment risk \"risks\" { keepEmpty true } // why\n  fill \"#ffffff\"\n}\n";
    KindDef k = kind(source, "req");
    k.compartments[1].title = "dangers";
    k.compartments.push_back({ "owner", { }, { }, true });
    EXPECT_EQ(update(op::UpdateKind { k }, source),
        "kind req = process {\n  compartment id // unique\n"
        "  compartment risk \"dangers\" { keepEmpty true } // why\n  fill \"#ffffff\"\n"
        "  compartment owner { placement corner }\n}\n");
    k = kind(source, "req");
    k.compartments.erase(k.compartments.begin());
    EXPECT_EQ(
        update(op::UpdateKind { k }, source), replaced(source, "  compartment id // unique\n", ""));
    k.compartments.clear();
    k.style = { };
    EXPECT_EQ(update(op::UpdateKind { k }, source), "kind req = process {\n}\n");
    // A new name, or one between them, leaves the others and the comments where they are.
    k = kind(source, "req");
    k.compartments[0].name = "key";
    EXPECT_EQ(update(op::UpdateKind { k }, source),
        replaced(source, "compartment id //", "compartment key //"));
    k.compartments.insert(k.compartments.begin() + 1, { "x", { }, { }, false });
    EXPECT_EQ(update(op::UpdateKind { k }, source),
        replaced(
            source, "compartment id // unique\n", "compartment key // unique\n  compartment x\n"));
    // On one line, with what is there.
    const std::string one = "kind req = process { fill \"#ffffff\" }\n";
    k = kind(one, "req");
    k.compartments = { { "risk", "risks", { }, false }, { "id", { }, { }, false } };
    update(op::UpdateKind { k }, one);
    // A new order is not written in place.
    k = kind(source, "req");
    std::swap(k.compartments[0], k.compartments[1]);
    auto swapped = update_source(source, op::UpdateKind { k });
    ASSERT_TRUE(swapped);
    EXPECT_FALSE(swapped->minimal);
    EXPECT_EQ(swapped->result.model.kinds[0], k);
}

TEST(KindEdits, AKindIsBuiltOnOneThatFitsWhatHasIt)
{
    const auto on = [](std::string_view name, std::string_view base) {
        KindDef k = kind(kSource, name);
        k.base = std::string(base);
        return refusal(op::UpdateKind { k }, kSource);
    };
    EXPECT_EQ(on("phase", "nope"), "There is no kind \"nope\" to build \"phase\" on");
    EXPECT_EQ(on("phase", "phase"), "Kind \"phase\" cannot be built on itself");
    EXPECT_EQ(
        on("phase", "late"), "Kind \"phase\" cannot be built on \"late\", which is built on it");
    EXPECT_EQ(on("phase", "relationship"),
        "\"draft\" is of the kind \"phase\", which would be one for relationships");
    EXPECT_EQ(on("weak", "process"),
        "\"draft->review\" is of the kind \"weak\", which would be one for elements");
    // Through a kind built on it.
    KindDef lines { "a", "relationship", std::nullopt, { } };
    EXPECT_EQ(refusal(op::UpdateKind { lines },
                  "kind a = process { }\nkind b = a { }\nmodel {\n  x = b\n}\n"),
        "\"x\" is of the kind \"b\", which would be one for relationships");
    EXPECT_EQ(refusal(op::AddKind { lines, { } }, "model {\n  x = a\n}\n"),
        "\"x\" is of the kind \"a\", which would be one for relationships");
    EXPECT_EQ(refusal(op::AddKind { { "a", "b", std::nullopt, { } }, { } }, "kind b = a { }\n"),
        "Kind \"a\" cannot be built on \"b\", which is built on it");
    lines.shape = "hexagon";
    EXPECT_EQ(refusal(op::AddKind { lines, { } }, "model {\n}\n"),
        "The kind \"a\" has a shape, and a kind for relationships has none");
    lines.shape.reset();
    lines.compartments = { { "risk", { }, { }, false } };
    EXPECT_EQ(refusal(op::AddKind { lines, { } }, "model {\n}\n"),
        "The kind \"a\" has compartments, and a kind for relationships has none");
    lines.compartments.clear();
    EXPECT_EQ(
        refusal(op::UpdateKind { lines }, "kind a = process { }\nkind b = a { shape hexagon }\n"),
        "The kind \"b\" has a shape, and a kind for relationships has none");
    // A port needs an element to sit on.
    EXPECT_EQ(refusal(op::UpdateKind { { "a", "port", std::nullopt, { } } },
                  "kind a = process { }\nmodel {\n  x = a\n}\n"),
        "\"x\" is of the kind \"a\", and a port sits on an element's edge, so it needs a parent");
    // An element that holds others stays one that can.
    for (const char* base : { "port", "person" }) {
        EXPECT_EQ(refusal(op::UpdateKind { { "box", base, std::nullopt, { } } },
                      "kind box = system { }\nmodel {\n  s = system {\n    a = box {\n      b = "
                      "person\n    }\n  }\n}\n"),
            "\"s.a\" (box) can't contain other elements, so \"s.a.b\" can't be in it");
    }
    // A base that nothing declares can stay while the look changes.
    const std::string odd = "kind a = nope { }\n";
    KindDef k = kind(odd, "a");
    k.style.set("fill", "#ffffff");
    EXPECT_EQ(update(op::UpdateKind { k }, odd), "kind a = nope {\n  fill \"#ffffff\"\n}\n");
}

TEST(KindEdits, ABuiltInLibrarysKindsAreForLinesOrForElements)
{
    const std::string start = "import \"uml\"\n\n";
    const std::string model = "\nmodel {\n  x = a\n  y = a\n}\n";
    const std::string lined = "\nmodel {\n  x = person\n  y = person\n  x -[a]-> y\n}\n";
    const auto on = [](std::string_view base) {
        return op::UpdateKind { { "a", std::string(base), std::nullopt, { } } };
    };
    EXPECT_EQ(refusal(on("uml:associates"), start + "kind a = process { }\n" + model),
        "\"x\" is of the kind \"a\", which would be one for relationships");
    for (const char* base : { "relationship", "uml:associates" }) {
        const std::string source = start + "kind a = " + base + " { }\n" + lined;
        for (const char* next : { "process", "uml:class" }) {
            EXPECT_EQ(refusal(on(next), source),
                "\"x->y\" is of the kind \"a\", which would be one for elements");
        }
        EXPECT_NE(update(on("async"), source), "");
        EXPECT_EQ(refusal(op::UpdateKind { { "a", base, "hexagon", { } } }, source),
            "The kind \"a\" has a shape, and a kind for relationships has none");
    }
    EXPECT_EQ(refusal(op::AddKind { { "a", "uml:associates", std::nullopt, { } }, { } },
                  start + "model {\n  x = a\n}\n"),
        "\"x\" is of the kind \"a\", which would be one for relationships");
    EXPECT_NE(update(on("uml:class"), start + "kind a = process { }\n" + model), "");
}

TEST(KindEdits, EachPartOfACompartmentIsWrittenWhereItIs)
{
    const auto edited = [](const std::string& decl, const CompartmentDef& def) {
        const std::string source = "kind a = process {\n  " + decl + " // end\n}\n";
        KindDef k = kind(source, "a");
        k.compartments = { def };
        const std::string out = update(op::UpdateKind { k }, source);
        return out.substr(21, out.size() - 21 - 10);
    };
    const std::string all
        = "compartment /* a */ aa /* b */ \"A\" { // c\n    keepEmpty true // d\n  }";
    EXPECT_EQ(edited(all, { "bb", "A", true, false }), replaced(all, "aa", "bb"));
    EXPECT_EQ(edited(all, { "aa", "B", true, false }), replaced(all, "\"A\"", "\"B\""));
    EXPECT_EQ(edited(all, { "aa", "A", false, false }), replaced(all, "true", "false"));
    EXPECT_EQ(edited(all, { "aa", "A", true, true }),
        replaced(all, "// d\n", "// d\n    placement corner\n"));
    EXPECT_EQ(edited("compartment aa", { "bb", "B", true, true }),
        "compartment bb \"B\" { keepEmpty true placement corner }");
    EXPECT_EQ(edited("compartment aa \"A\"", { "aa", { }, { }, true }),
        "compartment aa { placement corner }");
    EXPECT_EQ(edited("compartment aa \"A\" { keepEmpty true placement corner }",
                  { "aa", "A", { }, true }),
        "compartment aa \"A\" { placement corner }");
    EXPECT_EQ(edited("compartment aa \"A\" { keepEmpty true placement corner }",
                  { "aa", { }, { }, false }),
        "compartment aa");
}

TEST(KindEdits, OperationsRoundTripThroughJson)
{
    KindDef k { "req", "process", "rounded", { { "fill", "#ffffff" } },
        { { "id", { }, { }, false }, { "risk", "risks", true, true } } };
    for (const Operation& op :
        std::vector<Operation> { op::AddKind { k, 1 }, op::AddKind { k, { } }, op::UpdateKind { k },
            op::RemoveKind { "req" }, op::RenameKind { "req", "need" } }) {
        auto back = operation_from_json(Json::parse(to_json(op).dump()).value());
        ASSERT_TRUE(back.ok()) << to_json(op).dump();
        EXPECT_EQ(*back, op) << to_json(op).dump();
    }
}

TEST(KindEdits, RandomEditsKeepTheTextAndTheModelTogether)
{
    std::mt19937 random(7);
    const auto pick = [&](std::size_t n) {
        return std::uniform_int_distribution<std::size_t>(0, n - 1)(random);
    };
    static const std::vector<std::string> bases { "process", "person", "uml:class", "system" };
    int made = 0;
    for (int round = 0; round < 12; ++round) {
        std::string source = replaced(kSource, "  align phase tag \"phase\"\n", "");
        for (int step = 0; step < 12; ++step) {
            const Model model = parse(source).model;
            const std::string tag = std::to_string(round) + "x" + std::to_string(step);
            Operation op = op::AddKind { { "k" + tag, bases[pick(bases.size())], std::nullopt,
                                             { } },
                model.kinds.empty() ? std::optional<std::size_t>() : pick(model.kinds.size() + 1) };
            if (!model.kinds.empty() && pick(5) != 0) {
                KindDef k = model.kinds[pick(model.kinds.size())];
                switch (pick(4)) {
                case 0:
                    op = op::RemoveKind { k.name };
                    break;
                case 1:
                    op = op::RenameKind { k.name, "r" + tag };
                    break;
                case 2:
                    k.style.set(pick(2) ? "fill" : "stroke", "#10" + std::to_string(1000 + step));
                    op = op::UpdateKind { k };
                    break;
                default:
                    if (k.compartments.empty()) {
                        k.compartments.push_back({ "c" + tag, "t", { }, false });
                    } else {
                        k.compartments.pop_back();
                    }
                    k.shape = pick(2) ? std::optional<std::string>("cloud") : std::nullopt;
                    op = op::UpdateKind { k };
                }
            }
            auto r = update_source(source, op);
            if (!r) {
                continue; // a kind in use
            }
            ++made;
            EXPECT_TRUE(r->minimal) << to_json(op).dump() << "\n" << source;
            EXPECT_EQ(print(r->result.model), print(r->model)) << to_json(op).dump();
            for (const std::string_view comment :
                { "// The flow", "// first", "// soon", "// both" }) {
                EXPECT_NE(r->source.find(comment), std::string::npos) << to_json(op).dump();
            }
            source = r->source;
        }
    }
    EXPECT_GT(made, 80);
}

} // namespace kind_update_test
