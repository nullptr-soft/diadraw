// The editor controls for UML interfaces, as the web app reaches them through the WebAssembly
// session (editor::Session): Add Provided Interface and Add Required Interface put a ball or a
// socket on an element or a port, Provided ⇄ Required switches a line between the two, a line drawn
// on the canvas to an interface provides it, and an interface dropped on another joins them.

#include <gtest/gtest.h>

#include <functional>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>

#include "diadraw/base/result.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/editor/editor.hpp"
#include "session_helpers.hpp"

namespace interfaces_test {

using namespace dd;
using dd::host::test::applied;
using dd::host::test::first_view;
using dd::host::test::reads_cleanly;
using dd::host::test::session_for;

namespace {

    /// Add Provided or Required Interface on `owner`; `created` is the new interface's id.
    Result<dsl::SourceUpdate> add_interface(
        editor::Session& session, const std::string& owner, bool provided, std::string& created)
    {
        auto r = session.add_interface(owner, provided);
        if (!r) {
            return r.error();
        }
        created = r->first;
        return std::move(r->second);
    }

    /// An interface dropped on another in the view the document opens on.
    Result<dsl::SourceUpdate> join(
        editor::Session& session, const std::string& dropped, const std::string& onto)
    {
        return session.join_interfaces(first_view(session), dropped, onto);
    }

    constexpr const char* kShop
        = "import \"uml\" as uml\n\nmodel {\n  shop = uml:component \"Shop\" {\n"
          "    pay = port\n  }\n  i = uml:interface \"I\"\n  j = uml:interface \"J\"\n"
          "  why = uml:comment \"Why\"\n}\n";

} // namespace

TEST(InterfaceControls, AddProvidedInterfacePutsABallBesideAPortsOwner)
{
    const std::string source
        = "model {\n  shop = system \"Shop\" {\n    billing = component \"Billing\" {\n"
          "      api = port\n    }\n  }\n}\n";
    editor::Session doc = session_for(source);
    std::string created;
    const std::string text
        = applied(source, doc, add_interface(doc, "shop.billing.api", true, created));
    // Beside Billing, in Shop: a port holds nothing. The uml library comes with it.
    EXPECT_EQ(created, "shop.interface1");
    EXPECT_NE(text.find("import \"uml\"\n"), std::string::npos) << text;
    EXPECT_NE(text.find("interface1 = uml:interface \"New interface\""), std::string::npos) << text;
    EXPECT_NE(text.find("shop.billing.api -[uml:provides]-> shop.interface1"), std::string::npos)
        << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceControls, AddRequiredInterfaceUsesTheDocumentsAlias)
{
    const std::string source = "import \"uml\" as u\n\nmodel {\n  shop = u:component \"Shop\"\n}\n";
    editor::Session doc = session_for(source);
    std::string created;
    std::string text = applied(source, doc, add_interface(doc, "shop", false, created));
    EXPECT_EQ(created, "interface1");
    EXPECT_EQ(text.find("import \"uml\"\n"), std::string::npos) << text;
    EXPECT_NE(text.find("shop -[u:requires]-> interface1"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
    // A second one gets a name of its own.
    text = applied(text, doc, add_interface(doc, "shop", false, created));
    EXPECT_EQ(created, "interface2");
    EXPECT_FALSE(add_interface(doc, "nope", true, created));
}

TEST(InterfaceControls, TheUmlLibraryTakesAnAliasNothingElseHas)
{
    // `uml` names an element already, so the library is `uml2`, as Add makes it.
    const std::string source = "model {\n  uml = component \"UML\"\n}\n";
    editor::Session doc = session_for(source);
    std::string created;
    const std::string text = applied(source, doc, add_interface(doc, "uml", true, created));
    EXPECT_NE(text.find("import \"uml\" as uml2"), std::string::npos) << text;
    EXPECT_NE(text.find("uml -[uml2:provides]-> interface1"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceControls, AnInterfaceOnATopLevelElementsPortIsTopLevel)
{
    const std::string source = "model {\n  shop = component \"Shop\" {\n    pay = port\n  }\n}\n";
    editor::Session doc = session_for(source);
    std::string created;
    applied(source, doc, add_interface(doc, "shop.pay", false, created));
    EXPECT_EQ(created, "interface1");
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceControls, ProvidedSwitchesToRequiredAndBack)
{
    const std::string source
        = "import \"uml\" as u\n\nmodel {\n  shop = u:component \"Shop\"\n"
          "  i = u:interface \"I\"\n  shop -[u:provides]-> i\n  shop -> i\n}\n";
    editor::Session doc = session_for(source);
    EXPECT_TRUE(doc.is_interface_line("shop->i"));
    EXPECT_FALSE(doc.is_interface_line("shop->i#2"));
    const std::string text = applied(source, doc, doc.switch_interface_line("shop->i"));
    EXPECT_NE(text.find("shop -[u:requires]-> i"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
    EXPECT_EQ(applied(text, doc, doc.switch_interface_line("shop->i")), source);
    EXPECT_FALSE(doc.switch_interface_line("shop->i#2"));
    EXPECT_FALSE(doc.switch_interface_line("nope"));
}

TEST(InterfaceControls, OnlyTheDocumentsUmlAliasSwitches)
{
    // Without a uml library, `uml:provides` is no uml line.
    editor::Session none
        = session_for("model {\n  a = component\n  b = component\n  a -[uml:provides]-> b\n}\n");
    EXPECT_FALSE(none.is_interface_line("a->b"));
    // Under another alias, `uml:` is not the library's.
    editor::Session other
        = session_for("import \"uml\" as u\n\nmodel {\n  a = u:component\n  i = u:interface\n"
                      "  a -[uml:provides]-> i\n}\n");
    EXPECT_FALSE(other.is_interface_line("a->i"));
}

TEST(InterfaceControls, ALineDrawnToOrFromAnInterfaceProvidesIt)
{
    editor::Session doc = session_for(kShop);
    std::string text = applied(kShop, doc, doc.connect("shop", "i"));
    EXPECT_NE(text.find("shop -[uml:provides]-> i"), std::string::npos) << text;
    // Drawn the other way round, it is turned round.
    text = applied(text, doc, doc.connect("j", "shop.pay"));
    EXPECT_NE(text.find("shop.pay -[uml:provides]-> j"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceControls, ACommentsOrAnotherInterfacesLineStaysPlain)
{
    editor::Session doc = session_for(kShop);
    std::string text = applied(kShop, doc, doc.connect("why", "i"));
    EXPECT_NE(text.find("why -> i"), std::string::npos) << text;
    text = applied(text, doc, doc.connect("i", "j"));
    EXPECT_NE(text.find("i -> j"), std::string::npos) << text;
    // The uml library's own `component` shadows the built-in one in its `connects`, so a C4-style
    // component's line stays plain; Add Provided Interface still gives it one.
    const std::string c4
        = "import \"uml\" as uml\n\nmodel {\n  web = component \"Web\"\n  i = uml:interface\n}\n";
    editor::Session plain = session_for(c4);
    EXPECT_NE(applied(c4, plain, plain.connect("web", "i")).find("web -> i"), std::string::npos)
        << plain.source();
}

TEST(InterfaceControls, AKindDeclaredOnAPortProvidesToo)
{
    const std::string source
        = "import \"uml\" as uml\n\nkind plug = port {}\n\nmodel {\n  shop = uml:component {\n"
          "    p = plug\n  }\n  i = uml:interface\n}\n";
    editor::Session doc = session_for(source);
    EXPECT_NE(applied(source, doc, doc.connect("shop.p", "i")).find("shop.p -[uml:provides]-> i"),
        std::string::npos)
        << doc.source();
}

namespace {

    constexpr const char* kTwo
        = "import \"uml\" as uml\n\nmodel {\n  shop = uml:component \"Shop\"\n"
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
    editor::Session doc = session_for(kTwo);
    const std::string text = applied(kTwo, doc, join(doc, "need", "pay"));
    EXPECT_NE(text.find("shop -[uml:requires]-> pay"), std::string::npos) << text;
    EXPECT_EQ(text.find("need"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceJoin, ABallDroppedOnASocketJoinsTheOtherWay)
{
    editor::Session doc = session_for(kTwo);
    const std::string text = applied(kTwo, doc, join(doc, "pay", "need"));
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
        editor::Session doc = session_for(source);
        const std::string text = applied(source, doc, join(doc, "need", "pay"));
        EXPECT_NE(text.find("shop -[uml:requires]-> pay"), std::string::npos) << text;
        EXPECT_NE(text.find("need = uml:interface"), std::string::npos) << text;
        EXPECT_TRUE(reads_cleanly(doc));
    }
    const std::string described = std::string(kTwo).replace(std::string(kTwo).find("\"Payment\""),
        9, "\"Payment\" description \"Takes card payments\"");
    editor::Session doc = session_for(described);
    EXPECT_NE(applied(described, doc, join(doc, "need", "pay")).find("need = uml:interface"),
        std::string::npos)
        << doc.source();
    const std::string noted
        = std::string(kTwo) + "\nview main {\n  include *\n  note \"Card only\" below need\n}\n";
    editor::Session note = session_for(noted);
    EXPECT_NE(applied(noted, note, join(note, "need", "pay")).find("need = uml:interface"),
        std::string::npos)
        << note.source();
}

TEST(InterfaceJoin, ItsOwnIncludeAndPinInTheJoinedViewGoWithIt)
{
    const std::string source = std::string(kTwo)
        + "\nview main {\n  include shop bank pay need\n  layout fixed\n  pin need at 0, 200\n}\n";
    editor::Session doc = session_for(source);
    const std::string text = applied(source, doc, join(doc, "need", "pay"));
    EXPECT_EQ(text.find("need"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceJoin, ARepeatedLineIsNotWrittenTwice)
{
    const std::string source = with("  shop -[uml:requires]-> pay\n");
    editor::Session doc = session_for(source);
    const std::string text = applied(source, doc, join(doc, "need", "pay"));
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
        editor::Session doc = session_for(source);
        const std::string text = applied(source, doc, join(doc, "need", "pay"));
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
        = "import \"uml\" as uml\n\nkind uses = uml:requires {}\n\nmodel {\n"
          "  bank = uml:component\n  shop = uml:component\n  pay = uml:interface \"Pay\"\n"
          "  need = uml:interface \"Payment\"\n  bank -[uml:provides]-> pay\n"
          "  shop -[uses]-> need\n}\n";
    editor::Session doc = session_for(source);
    const std::string text = applied(source, doc, join(doc, "need", "pay"));
    EXPECT_NE(text.find("shop -[uses]-> pay"), std::string::npos) << text;
    EXPECT_EQ(text.find("need ="), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceJoin, AKindDeclaredOnTheInterfaceJoinsToo)
{
    const std::string source
        = "import \"uml\" as uml\n\nkind api = uml:interface {}\n\nmodel {\n"
          "  bank = uml:component\n  shop = uml:component\n  pay = api \"Pay\"\n"
          "  need = api \"Payment\"\n  bank -[uml:provides]-> pay\n  shop -[uml:requires]-> "
          "need\n}\n";
    editor::Session doc = session_for(source);
    const std::string text = applied(source, doc, join(doc, "need", "pay"));
    EXPECT_NE(text.find("shop -[uml:requires]-> pay"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceJoin, RefusesTwoBallsOrTwoSocketsThatConnectNothing)
{
    // Two interfaces that are only provided (two balls), or only required (two sockets): joining
    // them would connect nothing, so the drop is refused and the text stays as it was.
    for (const auto& [source, dropped, onto] :
        { std::tuple<std::string, std::string, std::string> {
              with("  other = uml:interface \"Other\"\n  shop -[uml:provides]-> other\n"), "other",
              "pay" },
            std::tuple<std::string, std::string, std::string> {
                with("  other = uml:interface \"Other\"\n  bank -[uml:requires]-> other\n"),
                "other", "need" } }) {
        editor::Session doc = session_for(source);
        ASSERT_TRUE(reads_cleanly(doc));
        const auto joined = join(doc, dropped, onto);
        ASSERT_FALSE(joined) << doc.source();
        EXPECT_NE(joined.error().message.find("connects nothing"), std::string::npos)
            << joined.error().message;
        EXPECT_EQ(doc.source(), source);
    }
}

TEST(InterfaceJoin, ABallJoinsAnInterfaceThatIsBothProvidedAndRequired)
{
    // `pay` is provided and required: a ball dropped on it adds another provider to an assembly.
    const std::string source
        = with("  shop -[uml:requires]-> pay\n  other = uml:interface \"Other\"\n"
               "  shop -[uml:provides]-> other\n");
    editor::Session doc = session_for(source);
    const std::string text = applied(source, doc, join(doc, "other", "pay"));
    EXPECT_NE(text.find("shop -[uml:provides]-> pay"), std::string::npos) << text;
    EXPECT_TRUE(reads_cleanly(doc));
}

TEST(InterfaceJoin, RefusesWhatIsNoBallOrSocket)
{
    editor::Session doc = session_for(kTwo);
    EXPECT_FALSE(join(doc, "need", "need"));
    EXPECT_FALSE(join(doc, "shop", "pay"));
    EXPECT_FALSE(join(doc, "need", "nope"));
    const std::string boxed
        = "import \"uml\" as uml\n\nmodel {\n  a = uml:interface \"A\"\n    method \"pay()\"\n"
          "  b = uml:interface \"B\"\n  c = uml:component\n  c -[uml:requires]-> b\n}\n";
    editor::Session box = session_for(boxed);
    EXPECT_FALSE(join(box, "b", "a"));
    // No line ends at `a` or `b`: neither is drawn as a ball or a socket.
    editor::Session lone = session_for(
        "import \"uml\" as uml\n\nmodel {\n  a = uml:interface\n  b = uml:interface\n}\n");
    EXPECT_FALSE(join(lone, "a", "b"));
}

TEST(InterfaceJoin, TheViewSaysWhichInterfacesJoin)
{
    // What the canvas reads before it offers a join (editor::joinable_interfaces): each interface
    // the view draws as a ball or a socket, and whether a join would connect anything.
    editor::Session session = session_for(std::string(kTwo) + "\nview main {\n  include *\n}\n");
    auto r = session.render("main");
    ASSERT_TRUE(r) << r.error().message;
    EXPECT_EQ(
        editor::joinable_interfaces(*r), (std::set<std::string, std::less<>> { "need", "pay" }));
    EXPECT_TRUE(editor::joining_connects(
        r->scene.interface_symbols.at("need"), r->scene.interface_symbols.at("pay")));
    // Both only provided: still drawn as balls, but a join would connect nothing, so the canvas
    // moves the one dropped instead.
    std::string balls = std::string(kTwo) + "\nview main {\n  include *\n}\n";
    balls.replace(balls.find("shop -[uml:requires]-> need"), 27, "shop -[uml:provides]-> need");
    editor::Session two = session_for(balls);
    auto both = two.render("main");
    ASSERT_TRUE(both) << both.error().message;
    EXPECT_EQ(
        editor::joinable_interfaces(*both), (std::set<std::string, std::less<>> { "need", "pay" }));
    EXPECT_FALSE(editor::joining_connects(
        both->scene.interface_symbols.at("need"), both->scene.interface_symbols.at("pay")));
}

TEST(InterfaceJoin, JoiningConnectsAProviderToARequirer)
{
    const InterfaceSides ball { true, false }, socket { false, true }, both { true, true };
    EXPECT_TRUE(editor::joining_connects(ball, socket));
    EXPECT_TRUE(editor::joining_connects(socket, ball));
    EXPECT_TRUE(editor::joining_connects(ball, both));
    EXPECT_TRUE(editor::joining_connects(both, ball));
    EXPECT_TRUE(editor::joining_connects(both, both));
    EXPECT_FALSE(editor::joining_connects(ball, ball));
    EXPECT_FALSE(editor::joining_connects(socket, socket));
}

} // namespace interfaces_test
