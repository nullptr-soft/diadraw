// The editor controls for UML interfaces: Add Provided Interface and Add Required Interface put a
// ball or a socket on an element or a port, Provided ⇄ Required switches a line between the two,
// and a line drawn on the canvas to an interface provides it.

#include <gtest/gtest.h>

#include <optional>
#include <string>

#include "document_helpers.hpp"
#include "host/document.hpp"

namespace interface_controls_test {

using namespace dd;
using namespace dd::host;
using dd::host::test::applied;

namespace {

    /// A document of `source`, refreshed as a shell opens it.
    Document open(const std::string& source)
    {
        Document doc(source, "test.draw");
        doc.refresh();
        return doc;
    }

    /// Whether `doc`'s text reads without a diagnostic.
    ::testing::AssertionResult reads_cleanly(Document& doc)
    {
        const auto& diagnostics = doc.session().parsed().diagnostics;
        if (diagnostics.empty()) {
            return ::testing::AssertionSuccess();
        }
        return ::testing::AssertionFailure() << diagnostics.front().message << "\n" << doc.text();
    }

    constexpr const char* kShop
        = "use \"uml@^1\" as uml\n\nmodel {\n  shop = uml:component \"Shop\" {\n"
          "    pay = port\n  }\n  i = uml:interface \"I\"\n  j = uml:interface \"J\"\n"
          "  why = uml:comment \"Why\"\n}\n";

} // namespace

TEST(InterfaceControls, AddProvidedInterfacePutsABallBesideAPortsOwner)
{
    const std::string source
        = "model {\n  shop = system \"Shop\" {\n    billing = component \"Billing\" {\n"
          "      api = port\n    }\n  }\n}\n";
    Document doc = open(source);
    std::string created;
    const std::string text
        = applied(doc, source, doc.add_interface("shop.billing.api", true, &created));
    // Beside Billing, in Shop: a port holds nothing. The uml library comes with it.
    EXPECT_EQ(created, "shop.interface1");
    EXPECT_NE(text.find("use \"uml@^1\"\n"), std::string::npos) << text;
    EXPECT_NE(text.find("interface1 = uml:interface \"New interface\""), std::string::npos) << text;
    EXPECT_NE(text.find("shop.billing.api -[uml:provides]-> shop.interface1"), std::string::npos)
        << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceControls, AddRequiredInterfaceUsesTheDocumentsAlias)
{
    const std::string source = "use \"uml@^1\" as u\n\nmodel {\n  shop = u:component \"Shop\"\n}\n";
    Document doc = open(source);
    std::string created;
    std::string text = applied(doc, source, doc.add_interface("shop", false, &created));
    EXPECT_EQ(created, "interface1");
    EXPECT_EQ(text.find("use \"uml@^1\"\n"), std::string::npos) << text;
    EXPECT_NE(text.find("shop -[u:requires]-> interface1"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
    // A second one gets a name of its own.
    text = applied(doc, text, doc.add_interface("shop", false, &created));
    EXPECT_EQ(created, "interface2");
    EXPECT_FALSE(doc.add_interface("nope", true, &created));
}

TEST(InterfaceControls, TheUmlLibraryTakesAnAliasNothingElseHas)
{
    // `uml` names an element already, so the library is `uml2`, as Add makes it.
    const std::string source = "model {\n  uml = component \"UML\"\n}\n";
    Document doc = open(source);
    std::string created;
    const std::string text = applied(doc, source, doc.add_interface("uml", true, &created));
    EXPECT_NE(text.find("use \"uml@^1\" as uml2"), std::string::npos) << text;
    EXPECT_NE(text.find("uml -[uml2:provides]-> interface1"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceControls, AnInterfaceOnATopLevelElementsPortIsTopLevel)
{
    const std::string source = "model {\n  shop = component \"Shop\" {\n    pay = port\n  }\n}\n";
    Document doc = open(source);
    std::string created;
    applied(doc, source, doc.add_interface("shop.pay", false, &created));
    EXPECT_EQ(created, "interface1");
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceControls, ProvidedSwitchesToRequiredAndBack)
{
    const std::string source
        = "use \"uml@^1\" as u\n\nmodel {\n  shop = u:component \"Shop\"\n"
          "  i = u:interface \"I\"\n  shop -[u:provides]-> i\n  shop -> i\n}\n";
    Document doc = open(source);
    EXPECT_TRUE(doc.is_interface_line("shop->i"));
    EXPECT_FALSE(doc.is_interface_line("shop->i#2"));
    const std::string text = applied(doc, source, doc.switch_interface_line("shop->i"));
    EXPECT_NE(text.find("shop -[u:requires]-> i"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
    EXPECT_EQ(applied(doc, text, doc.switch_interface_line("shop->i")), source);
    EXPECT_FALSE(doc.switch_interface_line("shop->i#2"));
    EXPECT_FALSE(doc.switch_interface_line("nope"));
}

TEST(InterfaceControls, OnlyTheDocumentsUmlAliasSwitches)
{
    // Without a uml library, `uml:provides` is no uml line.
    Document none = open("model {\n  a = component\n  b = component\n  a -[uml:provides]-> b\n}\n");
    EXPECT_FALSE(none.is_interface_line("a->b"));
    // Under another alias, `uml:` is not the library's.
    Document other = open("use \"uml@^1\" as u\n\nmodel {\n  a = u:component\n  i = u:interface\n"
                          "  a -[uml:provides]-> i\n}\n");
    EXPECT_FALSE(other.is_interface_line("a->i"));
}

TEST(InterfaceControls, ALineDrawnToOrFromAnInterfaceProvidesIt)
{
    Document doc = open(kShop);
    std::string text = applied(doc, kShop, doc.connect("shop", "i"));
    EXPECT_NE(text.find("shop -[uml:provides]-> i"), std::string::npos) << text;
    // Drawn the other way round, it is turned round.
    text = applied(doc, text, doc.connect("j", "shop.pay"));
    EXPECT_NE(text.find("shop.pay -[uml:provides]-> j"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceControls, ACommentsOrAnotherInterfacesLineStaysPlain)
{
    Document doc = open(kShop);
    std::string text = applied(doc, kShop, doc.connect("why", "i"));
    EXPECT_NE(text.find("why -> i"), std::string::npos) << text;
    text = applied(doc, text, doc.connect("i", "j"));
    EXPECT_NE(text.find("i -> j"), std::string::npos) << text;
    // The uml library's own `component` shadows the built-in one in its `connects`, so a C4-style
    // component's line stays plain; Add Provided Interface still gives it one.
    const std::string c4
        = "use \"uml@^1\" as uml\n\nmodel {\n  web = component \"Web\"\n  i = uml:interface\n}\n";
    Document plain = open(c4);
    EXPECT_NE(applied(plain, c4, plain.connect("web", "i")).find("web -> i"), std::string::npos)
        << plain.text();
}

TEST(InterfaceControls, AKindDeclaredOnAPortProvidesToo)
{
    const std::string source
        = "use \"uml@^1\" as uml\n\nkind plug = port {}\n\nmodel {\n  shop = uml:component {\n"
          "    p = plug\n  }\n  i = uml:interface\n}\n";
    Document doc = open(source);
    EXPECT_NE(applied(doc, source, doc.connect("shop.p", "i")).find("shop.p -[uml:provides]-> i"),
        std::string::npos)
        << doc.text();
}

namespace {

    constexpr const char* kTwo
        = "use \"uml@^1\" as uml\n\nmodel {\n  shop = uml:component \"Shop\"\n"
          "  bank = uml:component \"Bank\"\n  pay = uml:interface \"Pay\"\n"
          "  need = uml:interface \"Payment\"\n  bank -[uml:provides]-> pay\n"
          "  shop -[uml:requires]-> need\n}\n";

    /// kTwo with `lines` added at the end of its model block.
    std::string with(const std::string& lines)
    {
        std::string out = kTwo;
        return out.insert(out.rfind('}'), lines);
    }

} // namespace

TEST(InterfaceJoin, ASocketDroppedOnABallMovesItsLinesAndGoes)
{
    Document doc = open(kTwo);
    const std::string text = applied(doc, kTwo, doc.join_interfaces("need", "pay"));
    EXPECT_NE(text.find("shop -[uml:requires]-> pay"), std::string::npos) << text;
    EXPECT_EQ(text.find("need"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceJoin, ABallDroppedOnASocketJoinsTheOtherWay)
{
    Document doc = open(kTwo);
    const std::string text = applied(doc, kTwo, doc.join_interfaces("pay", "need"));
    EXPECT_NE(text.find("bank -[uml:provides]-> need"), std::string::npos) << text;
    EXPECT_EQ(text.find("pay = "), std::string::npos) << text;
}

TEST(InterfaceJoin, AnInterfaceWithMoreOnItStays)
{
    // A line of another kind, a style block of its own, a hint that places another element by it,
    // another view that includes it by name: each keeps it, and only its lines move.
    const std::string view
        = "\nview main {\n  include *\n  layout fixed\n  pin need at 0, 200\n}\n";
    for (const std::string& source : { with("  why = uml:comment \"Why\"\n  why -> need\n") + view,
             std::string(kTwo) + "\nstyle need { fill \"#eeeeee\" }\n" + view,
             std::string(kTwo)
                 + "\nview main {\n  include *\n  layout fixed\n  pin bank right of need\n}\n",
             std::string(kTwo) + view + "\nview parts {\n  include shop need\n}\n" }) {
        Document doc = open(source);
        const std::string text = applied(doc, source, doc.join_interfaces("need", "pay"));
        EXPECT_NE(text.find("shop -[uml:requires]-> pay"), std::string::npos) << text;
        EXPECT_NE(text.find("need = uml:interface"), std::string::npos) << text;
        EXPECT_TRUE(reads_cleanly(doc));
    }
    const std::string described = std::string(kTwo).replace(std::string(kTwo).find("\"Payment\""),
        9, "\"Payment\" description \"Takes card payments\"");
    Document doc = open(described);
    EXPECT_NE(
        applied(doc, described, doc.join_interfaces("need", "pay")).find("need = uml:interface"),
        std::string::npos)
        << doc.text();
    const std::string noted
        = std::string(kTwo) + "\nview main {\n  include *\n  note \"Card only\" below need\n}\n";
    Document note = open(noted);
    EXPECT_NE(
        applied(note, noted, note.join_interfaces("need", "pay")).find("need = uml:interface"),
        std::string::npos)
        << note.text();
}

TEST(InterfaceJoin, ItsOwnIncludeAndPinInTheJoinedViewGoWithIt)
{
    const std::string source = std::string(kTwo)
        + "\nview main {\n  include shop bank pay need\n  layout fixed\n  pin need at 0, 200\n}\n";
    Document doc = open(source);
    const std::string text = applied(doc, source, doc.join_interfaces("need", "pay"));
    EXPECT_EQ(text.find("need"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceJoin, ARepeatedLineIsNotWrittenTwice)
{
    const std::string source = with("  shop -[uml:requires]-> pay\n");
    Document doc = open(source);
    const std::string text = applied(doc, source, doc.join_interfaces("need", "pay"));
    EXPECT_EQ(text.find("shop -[uml:requires]-> pay"), text.rfind("shop -[uml:requires]-> pay"))
        << text;
    EXPECT_EQ(text.find("need"), std::string::npos) << text;
}

TEST(InterfaceJoin, ALineThatSaysMoreIsMovedNotDropped)
{
    // Same ends and kind as one already there, but labelled, named or with a classifier: it is
    // moved.
    for (const std::string& line : { std::string("  shop -[uml:requires]-> need \"cards\"\n"),
             std::string("  buy = shop -[uml:requires]-> need\n"),
             std::string("  shop -[uml:requires]-> need classifier \"HTTPS\"\n") }) {
        const std::string source = with("  shop -[uml:requires]-> pay\n" + line);
        Document doc = open(source);
        const std::string text = applied(doc, source, doc.join_interfaces("need", "pay"));
        std::size_t count = 0;
        for (std::size_t at = text.find("-[uml:requires]-> pay"); at != std::string::npos;
            at = text.find("-[uml:requires]-> pay", at + 1)) {
            ++count;
        }
        EXPECT_EQ(count, 2u) << text;
        EXPECT_TRUE(reads_cleanly(doc));
    }
}

TEST(InterfaceJoin, ALineOfAKindDeclaredOnRequiresMovesToo)
{
    const std::string source
        = "use \"uml@^1\" as uml\n\nkind uses = uml:requires {}\n\nmodel {\n"
          "  bank = uml:component\n  shop = uml:component\n  pay = uml:interface \"Pay\"\n"
          "  need = uml:interface \"Payment\"\n  bank -[uml:provides]-> pay\n"
          "  shop -[uses]-> need\n}\n";
    Document doc = open(source);
    const std::string text = applied(doc, source, doc.join_interfaces("need", "pay"));
    EXPECT_NE(text.find("shop -[uses]-> pay"), std::string::npos) << text;
    EXPECT_EQ(text.find("need ="), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceJoin, AKindDeclaredOnTheInterfaceJoinsToo)
{
    const std::string source
        = "use \"uml@^1\" as uml\n\nkind api = uml:interface {}\n\nmodel {\n"
          "  bank = uml:component\n  shop = uml:component\n  pay = api \"Pay\"\n"
          "  need = api \"Payment\"\n  bank -[uml:provides]-> pay\n  shop -[uml:requires]-> "
          "need\n}\n";
    Document doc = open(source);
    const std::string text = applied(doc, source, doc.join_interfaces("need", "pay"));
    EXPECT_NE(text.find("shop -[uml:requires]-> pay"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceJoin, RefusesWhatIsNoBallOrSocket)
{
    Document doc = open(kTwo);
    EXPECT_FALSE(doc.join_interfaces("need", "need"));
    EXPECT_FALSE(doc.join_interfaces("shop", "pay"));
    EXPECT_FALSE(doc.join_interfaces("need", "nope"));
    const std::string boxed
        = "use \"uml@^1\" as uml\n\nmodel {\n  a = uml:interface \"A\"\n    method \"pay()\"\n"
          "  b = uml:interface \"B\"\n  c = uml:component\n  c -[uml:requires]-> b\n}\n";
    Document box = open(boxed);
    EXPECT_FALSE(box.join_interfaces("b", "a"));
    // No line ends at `a` or `b`: neither is drawn as a ball or a socket.
    Document lone
        = open("use \"uml@^1\" as uml\n\nmodel {\n  a = uml:interface\n  b = uml:interface\n}\n");
    EXPECT_FALSE(lone.join_interfaces("a", "b"));
}

} // namespace interface_controls_test
