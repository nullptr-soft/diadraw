// The editor controls for the flowchart library, as every native shell uses them: the flowchart
// kinds in Add (with the `use` line they need), Open Inside for what a loop or a predefined
// process holds, and a line drawn to a comment attaching it.

#include <gtest/gtest.h>

#include <algorithm>

#include "document_helpers.hpp"
#include "host/document.hpp"

namespace flowchart_controls_test {

using namespace dd;
using namespace dd::host;
using dd::host::test::add_group;
using dd::host::test::applied;

namespace {

    const AddChoice* choice(std::string_view value)
    {
        const auto& all = add_choices();
        auto it = std::find_if(
            all.begin(), all.end(), [&](const AddChoice& c) { return c.value == value; });
        return it == all.end() ? nullptr : &*it;
    }

} // namespace

TEST(FlowchartControls, AnAddChoiceIsOneOfAddsEntries)
{
    EXPECT_TRUE(is_add_choice("process"));
    EXPECT_TRUE(is_add_choice("flowchart:loop"));
    EXPECT_FALSE(is_add_choice("uml:nosuchkind"));
    EXPECT_FALSE(is_add_choice(""));
}

TEST(FlowchartControls, AddOffersTheBuiltInKindsThenTheFlowchartKindsByCategory)
{
    const auto& all = add_choices();
    ASSERT_FALSE(all.empty());
    EXPECT_EQ(all.front(), (AddChoice { "process", "process", "", "" }));
    const AddChoice* loop = choice("flowchart:loop");
    ASSERT_NE(loop, nullptr);
    EXPECT_EQ(*loop, (AddChoice { "flowchart:loop", "Loop", "Flowchart", "Flow control" }));
    ASSERT_NE(choice("flowchart:predefined"), nullptr);
    EXPECT_EQ(choice("flowchart:predefined")->section, "Operations");
    EXPECT_EQ(choice("flowchart:tape")->label, "Magnetic tape");
    // Every flowchart kind, the built-in ones before them and the next library after them; a
    // category's kinds stay together.
    auto first
        = std::find_if(all.begin(), all.end(), [](const AddChoice& c) { return !c.group.empty(); });
    EXPECT_TRUE(
        std::all_of(all.begin(), first, [](const AddChoice& c) { return c.group.empty(); }));
    auto flowchart = add_group("Flowchart");
    ASSERT_FALSE(flowchart.entries.empty());
    EXPECT_EQ(flowchart.entries.front(), &*first);
    EXPECT_EQ(flowchart.entries.size(), 27u);
    EXPECT_TRUE(flowchart.together);
    EXPECT_EQ(flowchart.sections,
        (std::vector<std::string> {
            "Operations", "Data and media", "Flow control", "Annotation" }));
}

TEST(FlowchartControls, AddingAFlowchartKindAddsTheUseLineInTheSameChange)
{
    const std::string source = "model {\n  a = process \"A\"\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    auto change = doc.add("flowchart:loop", &created);
    std::string text = applied(doc, source, change);
    EXPECT_EQ(created, "loop1");
    EXPECT_NE(text.find("use \"flowchart@^1\" as fc"), std::string::npos) << text;
    EXPECT_NE(text.find("loop1 = fc:loop"), std::string::npos) << text;
    const Element* loop = doc.session().model().elements.find("loop1");
    ASSERT_NE(loop, nullptr);
    EXPECT_EQ(loop->kind, "fc:loop");
    // The next one reuses the `use`.
    text = applied(doc, text, doc.add("flowchart:document", &created));
    EXPECT_EQ(created, "document1");
    EXPECT_EQ(doc.session().model().libraries->size(), 1u);
    EXPECT_EQ(doc.session().model().elements.find("document1")->kind, "fc:document");
}

TEST(FlowchartControls, AddingUsesTheDocumentsAliasOrAFreeOne)
{
    // The document's own alias.
    {
        const std::string source = "use \"flowchart@^1\" as f\n\nmodel {\n}\n";
        Document doc(source, "test.draw");
        doc.refresh();
        std::string created;
        applied(doc, source, doc.add("flowchart:predefined", &created));
        EXPECT_EQ(doc.session().model().elements.find(created)->kind, "f:predefined");
        EXPECT_EQ(doc.session().model().libraries->size(), 1u);
    }
    // `fc` names an element (at any depth), so the new `use` is `fc2`.
    {
        const std::string source
            = "model {\n  app = system \"App\" {\n    fc = container \"FC\"\n  }\n}\n";
        Document doc(source, "test.draw");
        doc.refresh();
        std::string created;
        std::string text = applied(doc, source, doc.add("flowchart:comment", &created));
        EXPECT_NE(text.find("as fc2"), std::string::npos) << text;
        EXPECT_EQ(doc.session().model().elements.find(created)->kind, "fc2:comment");
    }
}

TEST(FlowchartControls, AddingInAViewOfALoopPutsTheStepInIt)
{
    const std::string source = "use \"flowchart@^1\" as fc\n\nmodel {\n  each = fc:loop \"Each "
                               "record\"\n}\n\nview body of each {\n  include *\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    ASSERT_EQ(doc.view(), "body");
    std::string created;
    applied(doc, source, doc.add("flowchart:data", &created));
    EXPECT_EQ(created, "each.data1");
    EXPECT_EQ(
        doc.session().model().elements.find(created)->parent, std::optional<std::string>("each"));
}

TEST(FlowchartControls, AddingAnUnknownLibraryKindIsAnError)
{
    Document doc("model {\n}\n", "test.draw");
    doc.refresh();
    EXPECT_FALSE(doc.add("flowchart:nope").ok());
    EXPECT_FALSE(doc.add("bpmn:task").ok()); // Add offers no bpmn kinds
    EXPECT_EQ(doc.text(), "model {\n}\n");
}

TEST(FlowchartControls, OpenInsideShowsTheViewOfTheElement)
{
    const std::string source
        = "use \"flowchart@^1\" as fc\n\nmodel {\n  post = fc:predefined \"Post\" {\n    check = "
          "decision \"OK?\"\n  "
          "}\n}\n\nview main {\n  include *\n}\n\nview subroutine of post {\n  include *\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    ASSERT_EQ(doc.view(), "main");
    std::string opened;
    auto change = doc.open_inside("post", &opened);
    ASSERT_TRUE(change.ok());
    EXPECT_FALSE(change->has_value()); // nothing to write
    EXPECT_EQ(opened, "subroutine");
    EXPECT_EQ(doc.view(), "subroutine");
}

TEST(FlowchartControls, OpenInsideAddsAViewNamedAfterTheElement)
{
    const std::string source = "use \"flowchart@^1\" as fc\n\nmodel {\n  each = fc:loop "
                               "\"Each\"\n}\n\nview each {\n  include *\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string opened;
    std::string text = applied(doc, source, doc.open_inside("each", &opened));
    EXPECT_EQ(opened, "each2"); // `each` is a view already
    EXPECT_EQ(doc.view(), "each2");
    EXPECT_NE(text.find("view each2 of each {\n  include *\n}\n"), std::string::npos) << text;
    // Add now makes steps of the loop.
    std::string created;
    applied(doc, text, doc.add("process", &created));
    EXPECT_EQ(created, "each.process1");
}

TEST(FlowchartControls, OpenInsideWritesOutTheImpliedView)
{
    const std::string source = "model {\n  sub = process \"Sub\"\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string opened;
    std::string text = applied(doc, source, doc.open_inside("sub", &opened));
    EXPECT_EQ(opened, "sub");
    EXPECT_EQ(doc.views().size(), 2u) << text;
    EXPECT_EQ(doc.view(), "sub");
    EXPECT_FALSE(doc.open_inside("nope").ok());
}

TEST(FlowchartControls, ALineToACommentAttachesIt)
{
    const std::string source = "use \"flowchart@^1\" as f\n\nmodel {\n  note = f:comment \"Runs "
                               "nightly\"\n  step = process \"Step\"\n  other "
                               "= process \"Other\"\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string text = applied(doc, source, doc.connect("note", "step"));
    EXPECT_NE(text.find("note -[f:annotates]-> step"), std::string::npos) << text;
    // Drawn the other way, it still runs from the comment.
    text = applied(doc, text, doc.connect("other", "note"));
    EXPECT_NE(text.find("note -[f:annotates]-> other"), std::string::npos) << text;
    // Other lines stay plain.
    text = applied(doc, text, doc.connect("step", "other"));
    EXPECT_NE(text.find("step -> other"), std::string::npos) << text;
}

TEST(FlowchartControls, OpenInsideSkipsTheViewsTheDocumentDrawsWithoutWritingThem)
{
    // `pay` has a view of its own the text does not write, named after it.
    const std::string source = "model {\n  a = process \"A\"\n  b = process \"B\"\n  pay = "
                               "scenario \"Pay\" {\n    a -> b \"go\"\n  }\n  "
                               "sub = process \"Sub\" {\n    pay = process \"Pay\"\n  }\n}\n\nview "
                               "main {\n  include *\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string opened;
    applied(doc, source, doc.open_inside("sub.pay", &opened));
    EXPECT_EQ(opened, "pay2");
    EXPECT_EQ(doc.view(), "pay2");
}

TEST(FlowchartControls, OpenInsideKeepsTheViewOnTheCanvasWhenItIsOneOfTheElement)
{
    const std::string source = "model {\n  sub = process \"Sub\"\n}\n\nview main {\n  include "
                               "*\n}\n\nview one of sub {\n  include *\n}\n\nview "
                               "two of sub {\n  include *\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    doc.choose_view("two");
    std::string opened;
    ASSERT_TRUE(doc.open_inside("sub", &opened).ok());
    EXPECT_EQ(opened, "two");
}

TEST(FlowchartControls, ANewUseSkipsAliasesOtherLibrariesAndScenariosHave)
{
    const std::string source = "use \"uml@^1\" as fc\n\nmodel {\n  a = process \"A\"\n  b = "
                               "process \"B\"\n  fc2 = scenario \"S\" {\n    a -> "
                               "b \"go\"\n  }\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    std::string text = applied(doc, source, doc.add("flowchart:delay", &created));
    EXPECT_NE(text.find("use \"flowchart@^1\" as fc3"), std::string::npos) << text;
    EXPECT_EQ(doc.session().model().elements.find(created)->kind, "fc3:delay");
}

TEST(FlowchartControls, ALineBetweenTwoCommentsRunsFromWhereItWasDrawn)
{
    const std::string source = "use \"flowchart@^1\" as fc\n\nmodel {\n  one = fc:comment "
                               "\"One\"\n  two = fc:comment \"Two\"\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string text = applied(doc, source, doc.connect("two", "one"));
    EXPECT_NE(text.find("two -[fc:annotates]-> one"), std::string::npos) << text;
}

TEST(FlowchartControls, ANewUseSkipsADeclaredKind)
{
    const std::string source = "kind fc = process {\n}\n\nmodel {\n  a = fc \"A\"\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    std::string text = applied(doc, source, doc.add("flowchart:delay", &created));
    EXPECT_NE(text.find("use \"flowchart@^1\" as fc2"), std::string::npos) << text;
    EXPECT_EQ(doc.session().model().elements.find(created)->kind, "fc2:delay");
}

TEST(FlowchartControls, ANewUseSkipsANamedLinesName)
{
    const std::string source = "// keep me\nmodel {\n  a = process \"A\"   // trailing\n  b = "
                               "process \"B\"\n  fc = a -> b\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string text = applied(doc, source, doc.add("flowchart:loop"));
    EXPECT_NE(text.find("use \"flowchart@^1\" as fc2"), std::string::npos) << text;
    EXPECT_NE(text.find("// keep me"), std::string::npos) << text;
    EXPECT_NE(text.find("// trailing"), std::string::npos) << text;
    EXPECT_TRUE(std::none_of(doc.session().parsed().diagnostics.begin(),
        doc.session().parsed().diagnostics.end(),
        [](const auto& d) { return d.severity == dsl::Severity::Error; }));
}

TEST(FlowchartControls, ALineToAKindBuiltOnACommentAttachesIt)
{
    const std::string source = "use \"flowchart@^1\" as fc\n\nkind remark = fc:comment "
                               "{\n}\n\nmodel {\n  r = remark \"R\"\n  s = process "
                               "\"S\"\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string text = applied(doc, source, doc.connect("s", "r"));
    EXPECT_NE(text.find("r -[fc:annotates]-> s"), std::string::npos) << text;
}

TEST(FlowchartControls, AKindChainDownToACommentAttachesItAndACycleDoesNot)
{
    const std::string source
        = "use \"flowchart@^1\" as fc\n\nkind remark = fc:comment {\n}\n\nkind aside = remark "
          "{\n}\n\nkind a = b {\n}\n\nkind "
          "b = a {\n}\n\nmodel {\n  x = aside \"X\"\n  y = process \"Y\"\n  z = a \"Z\"\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string text = applied(doc, source, doc.connect("y", "x"));
    EXPECT_NE(text.find("x -[fc:annotates]-> y"), std::string::npos) << text;
    text = applied(doc, text, doc.connect("y", "z"));
    EXPECT_NE(text.find("y -> z"), std::string::npos) << text;
}

} // namespace flowchart_controls_test
