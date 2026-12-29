// `in`: an element or a line that belongs to groups it is not drawn inside (activity partitions,
// interruptible regions, generalization sets), and the scenario steps beside messages and frames
// (create and destroy, lost, found and gate messages, coregions, continuations, state invariants,
// time, duration and ordering constraints, and the seq, strict, neg, assert, ignore and consider
// operators). How each lowers, prints, patches, travels through JSON and is laid out.

#include <algorithm>
#include <cmath>
#include <gtest/gtest.h>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace membership_test {

using namespace dd;
using namespace dd::dsl;
using dd::test::inside;

namespace {

    const char* const kLanes = R"dd(kind partition = group { shape swimlane }
kind region = group { dashed true }
model {
  finance = partition "Finance"
  logistics = partition "Logistics"
  cancellable = region "Cancellable"
  bill = process "Bill" in finance cancellable
  pay = process "Pay" in finance cancellable
  pack = process "Pack" in logistics
  bill -> pay
  bill -> pack in cancellable
}
)dd";

    const char* const kSteps = R"dd(model {
  user = person "User"
  web = container "Web"
  api = container "API"
  session = component "Session"
  login = scenario "Log in" {
    sent = user -> web "Log in"
    web -> new session "open"
    coregion over web {
      web ->> api "audit"
      web ->> api "metrics"
    }
    got = web --> user "Welcome"
    continuation "Logged in" over user web
    invariant "{balance >= 0}" over web
    neg "never" {
      web -> user "leak"
    }
    consider "{tick}" {
      web -> api "e"
    }
    web -> lost "ping"
    found -> web "tick"
    [ -> web "call"
    web -> ] "reply"
    destroy session
    time "{t..t+3}" at sent
    duration "{0..13}" from sent to got
    sent before got
  }
}
)dd";

    using test::errors;
    using test::warnings;

    std::string first_error(const std::string& source)
    {
        auto e = errors(parse(source));
        return e.empty() ? std::string() : e[0];
    }

    std::vector<ElementId> ids(std::initializer_list<const char*> list)
    {
        return { list.begin(), list.end() };
    }

} // namespace

TEST(Membership, LowersIntoTheModel)
{
    ParseResult r = parse(kLanes);
    ASSERT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_EQ(r.model.elements.find("bill")->member_of, ids({ "finance", "cancellable" }));
    EXPECT_EQ(r.model.elements.find("pack")->member_of, ids({ "logistics" }));
    EXPECT_TRUE(r.model.elements.find("finance")->member_of.empty());
    // A line is in a group too, as in a generalization set or a region: membership, nothing more.
    const Relationship& out = *std::next(r.model.relationships.begin());
    EXPECT_EQ(out.member_of, ids({ "cancellable" }));
}

TEST(Membership, NamesAGroupInScopeDeclaredLater)
{
    ParseResult r = parse(
        "model {\n  flow = system {\n    a = process in lane\n    lane = group \"L\"\n  }\n}\n");
    ASSERT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_EQ(r.model.elements.find("flow.a")->member_of, ids({ "flow.lane" }));
}

TEST(Membership, PrintsAndReadsBack)
{
    Model model = parse(kLanes).model;
    std::string printed = print(model);
    EXPECT_NE(printed.find("bill = process \"Bill\" in finance cancellable\n"), std::string::npos)
        << printed;
    EXPECT_NE(printed.find("bill -> pack in cancellable\n"), std::string::npos) << printed;
    ParseResult again = parse(printed);
    ASSERT_TRUE(errors(again).empty()) << errors(again)[0];
    EXPECT_EQ(print(again.model), printed);
}

TEST(Membership, TravelsThroughJson)
{
    Model model = parse(kLanes).model;
    Model back = test::ok(model_from_json(to_json(model)));
    EXPECT_EQ(back.elements.find("bill")->member_of, model.elements.find("bill")->member_of);
    EXPECT_EQ(std::next(back.relationships.begin())->member_of,
        std::next(model.relationships.begin())->member_of);
}

TEST(Membership, ReportsWhatCannotBeAGroup)
{
    EXPECT_NE(
        first_error("model {\n  a = process in nowhere\n}\n").find("nowhere"), std::string::npos);
    EXPECT_EQ(first_error("model {\n  a = process in a\n}\n"), "An element cannot be in itself");
    EXPECT_EQ(first_error("model {\n  a = system {\n    b = process in a\n  }\n}\n"),
        "\"a.b\" is inside \"a\" already; `in` is for a group that does not own it");
    EXPECT_EQ(first_error("model {\n  a = process in\n}\n"),
        "`in` names the groups this one belongs to, on the same line: in finance");
    auto twice = parse("model {\n  g = group \"G\"\n  a = process in g g\n}\n");
    EXPECT_TRUE(errors(twice).empty());
    ASSERT_EQ(warnings(twice).size(), 1u);
    EXPECT_EQ(warnings(twice)[0], "\"g\" is named twice; remove one");
}

// An unknown group gathers the element names for suggestions, and the next `in` replaces an
// element under the same id: the suggestion for a later misspelling still reads that name.
TEST(Membership, SuggestsAnElementAfterAnInReplacedIt)
{
    auto result = parse("model {\n"
                        "  lane = group \"Lane\"\n"
                        "  first = process \"First\" in lame\n"
                        "  task = process \"Task\" in lane\n"
                        "}\n"
                        "view main {\n"
                        "  include *\n"
                        "  pin tasj at 10, 10 size 100, 60\n"
                        "}\n");
    ASSERT_EQ(errors(result).size(), 2u);
    EXPECT_EQ(errors(result)[1], "Unknown element \"tasj\"; did you mean task?");
    const Element* task = result.model.elements.find("task");
    ASSERT_NE(task, nullptr);
    EXPECT_EQ(task->member_of, std::vector<std::string> { "lane" });
}

TEST(Membership, OperationsCheckAndKeepTheGroups)
{
    Model model = parse(kLanes).model;
    Element bad = *model.elements.find("pack");
    bad.member_of = { "nowhere" };
    EXPECT_FALSE(apply_operation(model, op::UpdateElement { bad }).ok());

    // Removing a group takes it off its members, and undo puts it back.
    auto [removed, inverse] = test::apply_ok(model, op::RemoveElement { "cancellable" });
    EXPECT_EQ(removed.elements.find("bill")->member_of, ids({ "finance" }));
    EXPECT_TRUE(std::next(removed.relationships.begin())->member_of.empty());
    Model restored = test::apply_ok(removed, inverse).model;
    for (const char* id : { "bill", "pay", "pack", "cancellable" }) {
        EXPECT_EQ(*restored.elements.find(id), *model.elements.find(id)) << id;
    }
    EXPECT_EQ(restored.relationships.size(), model.relationships.size());
    EXPECT_EQ(std::next(restored.relationships.begin())->member_of, ids({ "cancellable" }));

    // Renaming a group renames it where members name it.
    Model renamed
        = test::apply_ok(model, op::ChangeElementId { "finance", "money", { }, { }, { } }).model;
    EXPECT_EQ(renamed.elements.find("bill")->member_of, ids({ "money", "cancellable" }));
}

TEST(Membership, PatchesTheClause)
{
    ParseResult parsed = parse(kLanes);
    Element pack = *parsed.model.elements.find("pack");
    pack.member_of = { "logistics", "cancellable" };
    auto r = test::ok(update_source(kLanes, op::UpdateElement { pack }, &parsed));
    EXPECT_TRUE(r.minimal) << r.source;
    EXPECT_NE(
        r.source.find("pack = process \"Pack\" in logistics cancellable\n"), std::string::npos)
        << r.source;

    // Removing a group its members name rewrites them.
    auto gone = test::ok(update_source(kLanes, op::RemoveElement { "cancellable" }, &parsed));
    EXPECT_EQ(gone.source.find("cancellable"), std::string::npos) << gone.source;
    EXPECT_TRUE(errors(parse(gone.source)).empty()) << gone.source;
}

TEST(Membership, LaysPartitionsOutAsLanesAndRegionsAsBoxes)
{
    std::string source
        = std::string(kLanes) + "view flow {\n  include *\n  layout layered direction down\n}\n";
    auto parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    auto view = test::ok(resolve_view(parsed.model, "flow"));
    Geometry g = test::ok(layout(view, create_measure()));
    ASSERT_EQ(g.lanes.size(), 2u);
    EXPECT_TRUE(g.lanes.count("finance") && g.lanes.count("logistics"));
    for (auto [m, l] :
        { std::pair { "bill", "finance" }, { "pay", "finance" }, { "pack", "logistics" } }) {
        EXPECT_TRUE(inside(g, m, l)) << m << " in " << l;
    }
    EXPECT_TRUE(inside(g, "bill", "cancellable"));
    EXPECT_TRUE(inside(g, "pay", "cancellable"));
    // Lanes side by side across the flow, and they do not overlap.
    const Box& f = *g.nodes.find("finance");
    const Box& lo = *g.nodes.find("logistics");
    EXPECT_TRUE(f.x + f.width <= lo.x || lo.x + lo.width <= f.x);
    EXPECT_EQ(g.lanes.find("cancellable"), g.lanes.end());
}

TEST(Membership, ALaneSharedWithACrossingLaneMakesAGrid)
{
    std::string source = R"dd(kind partition = group { shape swimlane }
model {
  finance = partition "Finance"
  logistics = partition "Logistics"
  europe = partition "Europe"
  asia = partition "Asia"
  a = process "A" in finance europe
  b = process "B" in logistics asia
  a -> b
}
view flow {
  include *
  layout layered direction down
}
)dd";
    auto parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    Geometry g = test::ok(layout(test::ok(resolve_view(parsed.model, "flow")), create_measure()));
    ASSERT_EQ(g.lanes.size(), 4u);
    // One pair of lanes runs as columns, the other as rows, and each lane's header is on its own
    // side.
    EXPECT_NE(g.lanes.at("finance"), g.lanes.at("europe"));
    EXPECT_EQ(g.lanes.at("finance"), g.lanes.at("logistics"));
    for (const char* lane : { "finance", "europe" }) {
        EXPECT_TRUE(inside(g, "a", lane)) << lane;
    }
}

TEST(ScenarioSteps, LowerIntoTheModel)
{
    ParseResult r = parse(kSteps);
    ASSERT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_TRUE(warnings(r).empty()) << warnings(r)[0];
    const auto& steps = r.model.scenarios.find("login")->steps;
    const auto& sent = std::get<SequenceMessage>(steps[0]);
    EXPECT_EQ(sent.name, std::optional<std::string>("sent"));
    const auto& open = std::get<SequenceMessage>(steps[1]);
    EXPECT_TRUE(open.create);
    EXPECT_EQ(open.to, "session");
    EXPECT_EQ(std::get<SequenceCoregion>(steps[2]).items.size(), 2u);
    EXPECT_EQ(std::get<SequenceContinuation>(steps[4]).over, ids({ "user", "web" }));
    EXPECT_EQ(std::get<SequenceInvariant>(steps[5]).element, "web");
    EXPECT_EQ(std::get<SequenceFrame>(steps[6]).frame, FrameKind::Neg);
    EXPECT_EQ(std::get<SequenceFrame>(steps[7]).frame, FrameKind::Consider);
    EXPECT_EQ(std::get<SequenceMessage>(steps[8]).to_end, MessageEnd::Lost);
    EXPECT_EQ(std::get<SequenceMessage>(steps[9]).from_end, MessageEnd::Found);
    EXPECT_EQ(std::get<SequenceMessage>(steps[10]).from_end, MessageEnd::Gate);
    EXPECT_EQ(std::get<SequenceMessage>(steps[11]).to_end, MessageEnd::Gate);
    EXPECT_EQ(std::get<SequenceDestroy>(steps[12]).element, "session");
    EXPECT_EQ(std::get<SequenceTime>(steps[13]).message, "sent");
    const auto& d = std::get<SequenceDuration>(steps[14]);
    EXPECT_EQ(d.from, "sent");
    EXPECT_EQ(d.to, "got");
    EXPECT_EQ(std::get<SequenceOrder>(steps[15]).after, "got");
}

TEST(ScenarioSteps, PrintAndReadBack)
{
    Model model = parse(kSteps).model;
    std::string printed = print(model);
    for (const char* line : { "sent = user -> web \"Log in\"\n", "web -> new session \"open\"\n",
             "coregion over web {\n", "continuation \"Logged in\" over user web\n",
             "invariant \"{balance >= 0}\" over web\n", "neg \"never\" {\n",
             "web -> lost \"ping\"\n", "found -> web \"tick\"\n", "[ -> web \"call\"\n",
             "web -> ] \"reply\"\n", "destroy session\n", "time \"{t..t+3}\" at sent\n",
             "duration \"{0..13}\" from sent to got\n", "sent before got\n" }) {
        EXPECT_NE(printed.find(line), std::string::npos) << line << printed;
    }
    ParseResult again = parse(printed);
    ASSERT_TRUE(errors(again).empty()) << errors(again)[0];
    EXPECT_EQ(again.model.scenarios, model.scenarios);
}

TEST(ScenarioSteps, TravelThroughJson)
{
    Model model = parse(kSteps).model;
    Model back = test::ok(model_from_json(to_json(model)));
    EXPECT_EQ(back.scenarios, model.scenarios);
}

TEST(ScenarioSteps, ReportMisplacedEndsAndUnknownMessages)
{
    auto in = [](const std::string& steps) {
        return "model {\n  a = person\n  b = person\n  s = scenario {\n" + steps + "\n  }\n}\n";
    };
    EXPECT_EQ(first_error(in("    a -> [ \"x\"")),
        "A message out of the scenario ends at its right side: web -> ]");
    EXPECT_EQ(first_error(in("    ] -> a \"x\"")),
        "A message from outside the scenario starts at its left side: [ -> web");
    EXPECT_EQ(
        first_error(in("    lost -> a \"x\"")), "A lost message ends at lost: web -> lost \"…\"");
    EXPECT_EQ(first_error(in("    a -> found \"x\"")),
        "A found message starts at found: found -> web \"…\"");
    EXPECT_EQ(first_error(in("    found -> lost \"x\"")),
        "A message has a participant at one end at least");
    EXPECT_EQ(first_error(in("    a -> new lost \"x\"")),
        "`new` creates the participant the message goes to: a -> new b");
    EXPECT_EQ(first_error(in("    m = a -> b\n    m = b -> a")),
        "Another message in this scenario is named \"m\"");
    EXPECT_EQ(first_error(in("    time \"t\" at nope")),
        "No message is named \"nope\" in this scenario; name one as nope = a -> b \"…\"");
    EXPECT_EQ(first_error(in("    invariant \"x\" over a b")),
        "A state invariant is on one lifeline: write invariant \"x\" over a");
}

TEST(ScenarioSteps, RemovingAParticipantDropsItsStepsAndConstraints)
{
    Model model = parse(kSteps).model;
    Model removed = test::apply_ok(model, op::RemoveElement { "user" }).model;
    const auto& steps = removed.scenarios.find("login")->steps;
    for (const auto& s : steps) {
        if (const auto* t = std::get_if<SequenceTime>(&s)) {
            ADD_FAILURE() << "time on a removed message: " << t->message;
        }
        if (std::holds_alternative<SequenceDuration>(s)) {
            ADD_FAILURE() << "duration from a removed message";
        }
        if (std::holds_alternative<SequenceOrder>(s)) {
            ADD_FAILURE() << "order of a removed message";
        }
    }
    // Renaming a lifeline renames the steps on it.
    Model renamed
        = test::apply_ok(model, op::ChangeElementId { "session", "sess", { }, { }, { } }).model;
    bool destroyed = false;
    for (const auto& s : renamed.scenarios.find("login")->steps) {
        if (const auto* d = std::get_if<SequenceDestroy>(&s)) {
            destroyed = d->element == "sess";
        }
    }
    EXPECT_TRUE(destroyed);
}

TEST(ScenarioSteps, LayOutCreateDestroyAndConstraints)
{
    std::string source = std::string(kSteps) + "view login of login {\n  order user web api\n}\n";
    auto parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    Geometry g = test::ok(layout(test::ok(resolve_view(parsed.model, "login")), create_measure()));
    ASSERT_TRUE(g.sequence.has_value());
    const auto& seq = *g.sequence;
    EXPECT_EQ(seq.destroys.size(), 1u);
    EXPECT_EQ(seq.coregions.size(), 1u);
    EXPECT_EQ(seq.continuations.size(), 1u);
    EXPECT_EQ(seq.invariants.size(), 1u);
    EXPECT_EQ(seq.times.size(), 1u);
    EXPECT_EQ(seq.durations.size(), 1u);
    EXPECT_EQ(seq.orderings.size(), 1u);
    // The created participant's head sits at its creating message, below the others.
    const Box& session = *g.nodes.find("session");
    const Box& web = *g.nodes.find("web");
    EXPECT_GT(session.y, web.y);
    std::string svg = render_svg(test::ok(resolve_view(parsed.model, "login")), g);
    EXPECT_NE(svg.find(">neg<"), std::string::npos);
    EXPECT_NE(svg.find("Logged in"), std::string::npos);
}

TEST(Membership, UndoingARemoveKeepsAnAttachmentBesideTheGroups)
{
    // `b` is attached to an element declared after it and is in a group: both come back.
    Model model = parse("model {\n  p = system {\n    lane = group \"L\"\n    b = process on t in "
                        "lane\n    t = process\n  }\n}\n")
                      .model;
    auto [removed, inverse] = test::apply_ok(model, op::RemoveElement { "p" });
    Model restored = test::apply_ok(removed, inverse).model;
    EXPECT_EQ(*restored.elements.find("p.b"), *model.elements.find("p.b"));
}

TEST(Membership, ALaneThatCannotBeColouredIsABoxAndEveryMemberStaysIn)
{
    auto parsed = parse(R"dd(kind partition = group { shape swimlane }
model {
  a = partition "A"
  b = partition "B"
  c = partition "C"
  x = process "X" in a b
  y = process "Y" in b c
  z = process "Z" in a c
  x -> y
  y -> z
}
view main { include * }
)dd");
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    Geometry g = test::ok(layout(test::ok(resolve_view(parsed.model, "main")), create_measure()));
    EXPECT_EQ(g.lanes.size(), 2u);
    EXPECT_FALSE(g.lanes.count("c")); // the last declared: a box
    for (auto [m, l] : { std::pair { "x", "a" }, { "x", "b" }, { "y", "b" }, { "y", "c" },
             { "z", "a" }, { "z", "c" } }) {
        EXPECT_TRUE(inside(g, m, l)) << m << " in " << l;
    }
}

TEST(Membership, ARowRunsPastItsMembersOutsideEveryColumn)
{
    auto parsed = parse(R"dd(kind partition = group { shape swimlane }
model {
  finance = partition "Finance"
  europe = partition "Europe"
  a = process "A" in finance europe
  x = process "X" in europe
  a -> x
}
view main { include * }
)dd");
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    Geometry g = test::ok(layout(test::ok(resolve_view(parsed.model, "main")), create_measure()));
    const Box& x = *g.nodes.find("x");
    const Box& europe = *g.nodes.find("europe");
    EXPECT_LE(europe.x, x.x);
    EXPECT_GE(europe.x + europe.width, x.x + x.width);
}

TEST(Membership, ALaneSpansItsMembersInEveryContainer)
{
    auto parsed = parse(R"dd(kind partition = group { shape swimlane }
model {
  finance = partition "Finance"
  s1 = system { a = process "A" in finance }
  s2 = system { b = process "B" in finance }
  s1.a -> s2.b
}
view main { include * }
)dd");
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    Geometry g = test::ok(layout(test::ok(resolve_view(parsed.model, "main")), create_measure()));
    for (const char* m : { "s1.a", "s2.b" }) {
        EXPECT_TRUE(inside(g, m, "finance")) << m;
    }
}

TEST(ScenarioSteps, ReportStepsOutsideTheirLifelines)
{
    auto in = [](const std::string& steps) {
        return "model {\n  a = person\n  b = person\n  c = person\n  s = scenario {\n" + steps
            + "\n  }\n}\n";
    };
    EXPECT_EQ(first_error(in("    a -> b \"x\"\n    a -> new b \"y\"")),
        "\"b\" takes part above, so this message cannot create it: the message that creates a "
        "participant is its "
        "first step");
    EXPECT_EQ(first_error(in("    destroy b\n    a -> b \"x\"")),
        "\"b\" is destroyed above, so it takes no part after that: move this step above the "
        "destroy");
    EXPECT_EQ(first_error(in("    destroy b\n    destroy b")),
        "\"b\" is destroyed above already; remove this destroy");
    EXPECT_EQ(first_error(in("    coregion over a {\n      b -> c \"x\"\n    }")),
        "A coregion's steps are on its lifeline: this message neither starts nor ends at \"a\"; "
        "move it out of "
        "the coregion");
    EXPECT_EQ(first_error(in("    neg \"n\" {\n      a -> b\n    } else {\n      b -> a\n    }")),
        "`neg` has one section: remove the else, or write a frame of its own");
    EXPECT_EQ(first_error(in("    m = a -> b\n    m before m")),
        "A message cannot come before itself: name two messages");
    EXPECT_EQ(first_error(in("    a = a -> b")),
        "\"a\" is an element's or a scenario's name, so it cannot name a message: name it a_msg or "
        "another name");
    EXPECT_NE(first_error(in("    s = a -> b")).find("a scenario's name"), std::string::npos);
    // A frame's branches are read in the order they are written, as everything else.
    EXPECT_EQ(first_error(
                  in("    alt \"x\" {\n      destroy b\n    } else \"y\" {\n      a -> b\n    }")),
        "\"b\" is destroyed above, so it takes no part after that: move this step above the "
        "destroy");
    // Every step on a participant, not messages only.
    EXPECT_EQ(first_error(in("    destroy b\n    activate b")),
        "\"b\" is destroyed above, so it takes no part after that: move this step above the "
        "destroy");
    EXPECT_EQ(first_error(in("    destroy b\n    invariant \"k\" over b")),
        "\"b\" is destroyed above, so it takes no part after that: move this step above the "
        "destroy");
    EXPECT_NE(first_error(in("    activate b\n    a -> new b")).find("takes part above"),
        std::string::npos);
    EXPECT_EQ(first_error(in("    b -> new b")),
        "A message cannot create the participant that sends it: remove new");
    // A participant whose shortest name would be an end keyword prints by its longer path.
    auto nested = parse("model {\n  sys = system {\n    lost = container\n    a = container\n    s "
                        "= scenario {\n      a -> sys.lost \"x\"\n    }\n  }\n}\n");
    ASSERT_TRUE(errors(nested).empty()) << errors(nested)[0];
    const std::string printed = print(nested.model);
    EXPECT_NE(printed.find("a -> sys.lost \"x\""), std::string::npos) << printed;
    auto again = parse(printed);
    ASSERT_TRUE(errors(again).empty()) << errors(again)[0];
    EXPECT_EQ(print(again.model), printed);
    // A participant named before is a participant where a step's word comes first.
    auto before = parse(
        "model {\n  before = person\n  a = person\n  s = scenario {\n    a -> before \"x\"\n"
        "    activate before\n    deactivate before\n    destroy before\n  }\n}\n");
    ASSERT_TRUE(errors(before).empty()) << errors(before)[0];
    auto reread = parse(print(before.model));
    ASSERT_TRUE(errors(reread).empty()) << errors(reread)[0];
    EXPECT_EQ(print(reread.model), print(before.model));
    // A step that ends in a name does not take it from the next line.
    for (const char* cut_step : { "    m before", "    activate", "    deactivate", "    destroy",
             "    time \"t\" at", "    duration \"d\" from", "    duration \"d\" from m to" }) {
        SCOPED_TRACE(cut_step);
        auto r = parse(in("    m = a -> b\n" + std::string(cut_step) + "\n    a -> b \"x\""));
        ASSERT_FALSE(errors(r).empty());
        EXPECT_EQ(errors(r)[0].find("No message"), std::string::npos) << errors(r)[0];
        EXPECT_NE(errors(r)[0].find("on the same line"), std::string::npos) << errors(r)[0];
    }
    // A refused name is reported once, not again where a constraint names it.
    EXPECT_EQ(errors(parse(in("    activate = a -> b\n    time \"t\" at activate"))).size(), 1u);
    // A scenario declared after the message that takes its name is still added.
    auto later
        = parse("model {\n  a = person\n  b = person\n  s = scenario {\n    pay = a -> b\n  }\n"
                "  pay = scenario {\n    a -> b\n  }\n}\n");
    ASSERT_EQ(errors(later).size(), 1u);
    EXPECT_NE(errors(later)[0].find("name it pay_msg"), std::string::npos);
    EXPECT_TRUE(later.model.scenarios.contains("pay"));
    EXPECT_EQ(first_error(in("    activate = a -> b")),
        "\"activate\" starts a step, so it cannot name a message: name it activate_msg or another "
        "name");
    auto shadow = parse(
        "model {\n  lost = person\n  a = person\n  s = scenario {\n    a -> lost \"x\"\n  }\n}\n");
    ASSERT_EQ(warnings(shadow).size(), 1u);
    EXPECT_NE(warnings(shadow)[0].find("rename the element"), std::string::npos);
}

TEST(ScenarioSteps, OperationsRefuseWhatTheLanguageCannotWrite)
{
    Model model = parse("model {\n  a = person\n  b = person\n}\n").model;
    auto refused = [&](std::vector<SequenceItem> steps) {
        return !apply_operation(model, op::AddScenario { Scenario { "s", "S", std::move(steps) } })
                    .ok();
    };
    EXPECT_TRUE(
        refused({ SequenceMessage { .from = "", .to = "b", .from_end = MessageEnd::Lost } }));
    EXPECT_TRUE(refused({ SequenceMessage {
        .from = "", .to = "", .from_end = MessageEnd::Gate, .to_end = MessageEnd::Gate } }));
    EXPECT_TRUE(refused(
        { SequenceMessage { .from = "a", .to = "", .to_end = MessageEnd::Gate, .create = true } }));
    EXPECT_TRUE(refused({ SequenceMessage { .from = "a", .to = "b", .name = "two words" } }));
    EXPECT_TRUE(refused({ SequenceMessage { .from = "a", .to = "b", .name = "m" },
        SequenceMessage { .from = "b", .to = "a", .name = "m" } }));
    EXPECT_TRUE(refused({ SequenceTime { "t", "nowhere" } }));
    EXPECT_FALSE(refused(
        { SequenceMessage { .from = "a", .to = "b", .name = "m" }, SequenceTime { "t", "m" } }));
    EXPECT_TRUE(
        refused({ SequenceMessage { .from = "a", .to = "b", .name = "a" } })); // an element's name
    EXPECT_TRUE(refused(
        { SequenceMessage { .from = "a", .to = "b", .name = "destroy" } })); // a step's word
    // Nor can an element or a scenario take a message's name.
    const Model with_message = test::apply_ok(model,
        op::AddScenario {
            Scenario { "s", "S", { SequenceMessage { .from = "a", .to = "b", .name = "m" } } } })
                                   .model;
    Element m;
    m.id = "m";
    m.kind = "person";
    EXPECT_FALSE(apply_operation(with_message, op::AddElement { m }).ok());
    EXPECT_FALSE(
        apply_operation(with_message, op::AddScenario { Scenario { "m", "M", { } } }).ok());
    EXPECT_TRUE(refused(
        { SequenceMessage { .from = "a", .to = "b", .name = "s" } })); // its own scenario's id
    // The order the steps are written in, as lowering reads it.
    EXPECT_TRUE(refused({ SequenceDestroy { "b" }, SequenceMessage { .from = "a", .to = "b" } }));
    EXPECT_TRUE(refused({ SequenceDestroy { "b" }, SequenceDestroy { "b" } }));
    EXPECT_TRUE(refused({ SequenceMessage { .from = "a", .to = "b" },
        SequenceMessage { .from = "a", .to = "b", .create = true } }));
    EXPECT_TRUE(
        refused({ SequenceCoregion { "a", { SequenceMessage { .from = "b", .to = "b" } } } }));
    EXPECT_TRUE(refused(
        { SequenceFrame { FrameKind::Neg, { { std::nullopt, { } }, { std::nullopt, { } } } } }));
    EXPECT_TRUE(refused(
        { SequenceMessage { .from = "a", .to = "b", .name = "m" }, SequenceOrder { "m", "m" } }));
}

TEST(Membership, EveryEngineDrawsAGroupRoundItsMembers)
{
    for (const char* engine : { "tree", "grid", "radial", "force" }) {
        SCOPED_TRACE(engine);
        auto parsed
            = parse(std::string(kLanes) + "view flow {\n  include *\n  layout " + engine + "\n}\n");
        ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
        Geometry g
            = test::ok(layout(test::ok(resolve_view(parsed.model, "flow")), create_measure()));
        for (auto [m, group] : { std::pair { "bill", "finance" }, { "pay", "finance" },
                 { "pack", "logistics" }, { "bill", "cancellable" }, { "pay", "cancellable" } }) {
            EXPECT_TRUE(inside(g, m, group)) << m << " in " << group;
        }
    }
}

TEST(Membership, AFixedLayoutDrawsAnUnpinnedGroupRoundItsMembers)
{
    auto parsed = parse(std::string(kLanes) + R"dd(view flow {
  include *
  layout fixed
  pin bill at 0, 0
  pin pay at 200, 0
  pin pack at 0, 200
  pin logistics at 500, 500 size 100, 60
}
)dd");
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    Geometry g = test::ok(layout(test::ok(resolve_view(parsed.model, "flow")), create_measure()));
    EXPECT_TRUE(inside(g, "bill", "finance"));
    EXPECT_TRUE(inside(g, "pay", "finance"));
    EXPECT_TRUE(inside(g, "pay", "cancellable"));
    // A pinned group stays where it is pinned.
    EXPECT_EQ(g.nodes.find("logistics")->x, 500);
}

TEST(Membership, AGroupInAGroupIsInsideItWhicheverIsDeclaredFirst)
{
    for (bool inner_first : { false, true }) {
        SCOPED_TRACE(inner_first);
        const std::string outer = "  outer = group \"Outer\"\n";
        const std::string inner = "  inner = group \"Inner\" in outer\n";
        auto parsed = parse("model {\n" + (inner_first ? inner + outer : outer + inner)
            + "  a = process in inner\n  b = process in outer\n  c = process\n  a -> b\n  b -> "
              "c\n}\n"
              "view v {\n  include *\n  layout tree\n}\n");
        ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
        Geometry g = test::ok(layout(test::ok(resolve_view(parsed.model, "v")), create_measure()));
        EXPECT_TRUE(inside(g, "a", "inner"));
        EXPECT_TRUE(inside(g, "inner", "outer"));
        EXPECT_TRUE(inside(g, "b", "outer"));
    }
}

TEST(Membership, AGroupInAContainerStaysInsideIt)
{
    auto parsed = parse(R"dd(model {
  shop = system "Shop" {
    team = group "Team"
    a = container in team
    b = container in team
  }
  shop.a -> shop.b
}
view v {
  include *
  layout tree
}
)dd");
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    Geometry g = test::ok(layout(test::ok(resolve_view(parsed.model, "v")), create_measure()));
    EXPECT_TRUE(inside(g, "shop.a", "shop.team"));
    EXPECT_TRUE(inside(g, "shop.team", "shop"));
    // Below the container's name, not across it.
    EXPECT_GE(g.nodes.find("shop.team")->y,
        g.nodes.find("shop")->y + container_padding(ContainerHeader::Top).top);
}

TEST(Membership, ALineToAGroupIsDrawnInEveryEngine)
{
    for (const char* engine : { "layered", "tree", "grid", "radial", "force", "fixed" }) {
        SCOPED_TRACE(engine);
        std::string source = kLanes;
        source.insert(source.rfind('}'), "  ext = person\n  ext -> finance \"asks\"\n");
        auto parsed = parse(source + "view flow {\n  include *\n  layout " + engine + "\n}\n");
        ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
        auto view = test::ok(resolve_view(parsed.model, "flow"));
        Geometry g = test::ok(layout(view, create_measure()));
        ASSERT_TRUE(inside(g, "bill", "finance"));
        const auto line = std::find_if(view.relationships.begin(), view.relationships.end(),
            [](const auto& r) { return r.target.element == "finance"; });
        ASSERT_NE(line, view.relationships.end());
        const EdgeRoute* route = g.edges.find(line->id);
        ASSERT_TRUE(route && route->points.size() >= 2u);
        // It ends on the group's box, not where the engine would have put the group.
        const Box& f = *g.nodes.find("finance");
        const Point end = route->points.back();
        EXPECT_TRUE(end.x >= f.x - 1 && end.x <= f.x + f.width + 1 && end.y >= f.y - 1
            && end.y <= f.y + f.height + 1);
    }
}

TEST(Membership, AFixedLineToAGroupKeepsItsRouteAndAPinnedContainerItsSize)
{
    auto parsed = parse(R"dd(model {
  ext = person
  shop = system {
    team = group "Team"
    a = container in team
  }
  ext -> shop.team "asks"
}
view v {
  include *
  layout fixed
  pin ext at 0, 0
  pin shop at 200, 0 size 300, 200
  pin shop.a at 260, 80
  route ext -> shop.team via 100, 300
}
)dd");
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    auto view = test::ok(resolve_view(parsed.model, "v"));
    Geometry g = test::ok(layout(view, create_measure()));
    EXPECT_TRUE(inside(g, "shop.a", "shop.team"));
    ASSERT_TRUE(g.nodes.find("shop"));
    EXPECT_EQ(*g.nodes.find("shop"), (Box { 200, 0, 300, 200 }));
    const EdgeRoute* route = g.edges.find(view.relationships.at(0).id);
    ASSERT_TRUE(route);
    EXPECT_TRUE(std::any_of(route->points.begin(), route->points.end(),
        [](Point p) { return p.x == 100 && p.y == 300; }));
}

TEST(Membership, AnOrthogonalFixedLineFromAGroupMemberGoesRoundOtherBoxes)
{
    auto parsed = parse(R"dd(model {
  g1 = group "One"
  g2 = group "Two"
  x = process in g1
  y = process in g2
  z = process
  x -> g2 "to two"
}
view v {
  include *
  layout fixed
  pin x at 0, 0
  pin y at 400, 300
  pin z at 60, 150
}
style relationship { edgeStyle orthogonalEdgeStyle }
)dd");
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    auto view = test::ok(resolve_view(parsed.model, "v"));
    Geometry g = test::ok(layout(view, create_measure()));
    const EdgeRoute* route = g.edges.find(view.relationships.at(0).id);
    ASSERT_TRUE(route && route->points.size() >= 2u);
    const Box* z = g.nodes.find("z");
    ASSERT_TRUE(z);
    // No segment crosses z's box.
    for (std::size_t i = 1; i < route->points.size(); ++i) {
        const Point a = route->points[i - 1], b = route->points[i];
        const Box seg { std::min(a.x, b.x), std::min(a.y, b.y), std::abs(a.x - b.x),
            std::abs(a.y - b.y) };
        const bool apart = seg.x + seg.width <= z->x || z->x + z->width <= seg.x
            || seg.y + seg.height <= z->y || z->y + z->height <= seg.y;
        EXPECT_TRUE(apart) << "segment " << i;
    }
}

TEST(Membership, GroupsInEachOtherStillLayOut)
{
    auto parsed = parse("model {\n  x = group in y\n  y = group in x\n  a = process in x\n}\n"
                        "view v {\n  include *\n  layout tree\n}\n");
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    Geometry g = test::ok(layout(test::ok(resolve_view(parsed.model, "v")), create_measure()));
    EXPECT_TRUE(inside(g, "a", "x"));
}

TEST(Membership, ASideHeaderLaneLeavesRoomForItsName)
{
    auto parsed = parse(R"dd(kind lane = group { shape swimlane horizontal 0 }
model {
  sales = lane "Sales"
  a = process in sales
}
view v {
  include *
  layout tree
}
)dd");
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    Geometry g = test::ok(layout(test::ok(resolve_view(parsed.model, "v")), create_measure()));
    const Box& lane = *g.nodes.find("sales");
    const Box& a = *g.nodes.find("a");
    EXPECT_GE(a.x - lane.x, 30); // padding and the name's column
    EXPECT_LE(a.y - lane.y, 21); // only padding above
}

TEST(Membership, ALinesGroupsGoOnItsHeadAboveItsEnds)
{
    const char* source = R"dd(model {
  g = group "G"
  h = group "H"
  a = process "A"
  b = process "B"
  has = a -> b in g
    source "owner" multiplicity "1"
    target "items" multiplicity "*"
}
)dd";
    ParseResult r = parse(source);
    ASSERT_TRUE(errors(r).empty()) << errors(r)[0];
    const Relationship& has = *r.model.relationships.find("has");
    EXPECT_EQ(has.member_of, ids({ "g" }));
    EXPECT_EQ(has.source_end.multiplicity, "1");
    std::string printed = print(r.model);
    EXPECT_NE(printed.find("has = a -> b in g\n    source \"owner\" multiplicity \"1\"\n    target "
                           "\"items\" multiplicity "
                           "\"*\"\n"),
        std::string::npos)
        << printed;
    EXPECT_EQ(print(parse(printed).model), printed);

    // An end's facts stop at `in`, on the end's line or on a line of its own after the ends.
    for (const char* written : { "  has = a -> b\n    source \"owner\" in g\n",
             "  has = a -> b\n    source \"owner\"\n    in g\n" }) {
        ParseResult p
            = parse(std::string("model {\n  g = group \"G\"\n  a = process\n  b = process\n")
                + written + "}\n");
        ASSERT_TRUE(errors(p).empty()) << written << errors(p)[0];
        const Relationship& line = *p.model.relationships.find("has");
        EXPECT_EQ(line.member_of, ids({ "g" })) << written;
        EXPECT_EQ(line.source_end.role, "owner") << written;
    }

    // Patching a line with ends puts its `in` on the head, not on an end's line.
    Relationship moved = has;
    moved.member_of = { "g", "h" };
    auto patched = test::ok(update_source(source, op::UpdateRelationship { moved }, &r));
    EXPECT_NE(patched.source.find("has = a -> b in g h\n    source \"owner\""), std::string::npos)
        << patched.source;
    ParseResult again = parse(patched.source);
    ASSERT_TRUE(errors(again).empty()) << patched.source;
    EXPECT_EQ(again.model.relationships.find("has")->member_of, ids({ "g", "h" }));
    EXPECT_EQ(again.model.relationships.find("has")->target_end.multiplicity, "*");
}

TEST(Membership, OnComesBeforeInWhateverItNames)
{
    ParseResult r = parse(R"dd(model {
  g = group "G"
  a = process "A"
  b = process "B"
  t = process "T"
  enrol = a -> b
  e1 = process "E1" on enrol in g
  e2 = process "E2" on t in g
}
)dd");
    ASSERT_TRUE(errors(r).empty()) << errors(r)[0];
    std::string printed = print(r.model);
    EXPECT_NE(printed.find("e1 = process \"E1\" on enrol in g\n"), std::string::npos) << printed;
    EXPECT_NE(printed.find("e2 = process \"E2\" on t in g\n"), std::string::npos) << printed;
}

TEST(Membership, APortIsNeitherAGroupNorInOne)
{
    EXPECT_EQ(first_error("model {\n  api = container \"API\" {\n    http = port \"HTTP\"\n  }\n  "
                          "db = process \"DB\" in api.http\n}\n"),
        "Port \"api.http\" holds nothing, so nothing can be in it");
    EXPECT_EQ(first_error("model {\n  g = group \"G\"\n  api = container \"API\" {\n    http = "
                          "port \"HTTP\" in g\n  }\n}\n"),
        "A port sits on its owner's edge, so it is in no group: put `in` on its owner");
    // At each `in` it writes.
    auto twice = parse("model {\n  g = group \"G\"\n  h = group \"H\"\n  api = container \"API\" "
                       "{\n    http = port \"HTTP\" in g in h\n  }\n}\n");
    EXPECT_EQ(std::ranges::count_if(twice.diagnostics,
                  [](const Diagnostic& d) {
                      return d.message
                          == "A port sits on its owner's edge, so it is in no group: put `in` on "
                             "its owner";
                  }),
        2);

    Model model = parse("model {\n  g = group \"G\"\n  api = container \"API\" {\n    http = port "
                        "\"HTTP\"\n  }\n  db = process\n}\n")
                      .model;
    Element db = *model.elements.find("db");
    db.member_of = { "api.http" };
    EXPECT_FALSE(apply_operation(model, op::UpdateElement { db }).ok());
    Element http = *model.elements.find("api.http");
    http.member_of = { "g" };
    EXPECT_FALSE(apply_operation(model, op::UpdateElement { http }).ok());
    // An element that an element or a line is in cannot become a port.
    Model m = parse(
        "model {\n  api = container \"API\" {\n    h = process \"H\"\n  }\n"
        "  db = process \"DB\" in api.h\n  x = process\n  y = process\n  l = x -> y in api.h\n}\n")
                  .model;
    Element h = *m.elements.find("api.h");
    h.kind = "port";
    auto refused = apply_operation(m, op::UpdateElement { h });
    ASSERT_FALSE(refused.ok());
    EXPECT_EQ(refused.error().message, "Port \"api.h\" holds nothing, and \"db\" is in it");
    Model without = test::apply_ok(m, op::RemoveElement { "db" }).model;
    auto line = apply_operation(without, op::UpdateElement { h });
    ASSERT_FALSE(line.ok());
    EXPECT_EQ(line.error().message, "Port \"api.h\" holds nothing, and \"l\" is in it");
}

TEST(Membership, AGroupNamedLikeAClauseIsWrittenSoItReadsBack)
{
    Model model = parse("model {\n  p = system {\n    g = group \"G\"\n    source = group \"S\"\n  "
                        "  a = process \"A\" in g\n  }\n}\n")
                      .model;
    Element a = *model.elements.find("p.a");
    a.member_of = { "p.g", "p.source" };
    Model grouped = test::apply_ok(model, op::UpdateElement { a }).model;
    std::string printed = print(grouped);
    // After the first group it is written by its full id, which no clause starts with.
    EXPECT_NE(printed.find("a = process \"A\" in g p.source\n"), std::string::npos) << printed;
    ParseResult again = parse(printed);
    ASSERT_TRUE(errors(again).empty()) << errors(again)[0];
    EXPECT_EQ(again.model.elements.find("p.a")->member_of, ids({ "p.g", "p.source" }));

    // A later top-level one is written from the top level, so any two can be written.
    ParseResult declared
        = parse("model {\n  p = system {\n    on = group \"O\"\n  }\n  source = group \"S\"\n"
                "  shared = group \"Sh\"\n  a = process \"A\"\n}\n");
    ASSERT_TRUE(errors(declared).empty()) << errors(declared)[0];
    const Model& top = declared.model;
    Element b = *top.elements.find("a");
    b.member_of = { "p.on", "source" };
    std::string both = print(test::apply_ok(top, op::UpdateElement { b }).model);
    EXPECT_NE(both.find("a = process \"A\" in p.on .source\n"), std::string::npos) << both;
    ParseResult reread_both = parse(both);
    ASSERT_TRUE(errors(reread_both).empty()) << both;
    EXPECT_EQ(reread_both.model.elements.find("a")->member_of, ids({ "p.on", "source" }));
    b.member_of = { "source", "shared" };
    std::string two = print(test::apply_ok(top, op::UpdateElement { b }).model);
    EXPECT_NE(two.find("a = process \"A\" in source .shared\n"), std::string::npos) << two;
    ParseResult reread_two = parse(two);
    ASSERT_TRUE(errors(reread_two).empty()) << two;
    EXPECT_EQ(reread_two.model.elements.find("a")->member_of, ids({ "source", "shared" }));

    // A full id that starts with such a word reads back too: no clause goes on with a `.`.
    ParseResult dotted
        = parse("model {\n  g = group \"G\"\n  source = system {\n    x = group \"X\"\n  }\n"
                "  a = process \"A\" in g source.x\n}\n");
    ASSERT_TRUE(errors(dotted).empty()) << errors(dotted)[0];
    EXPECT_EQ(dotted.model.elements.find("a")->member_of, ids({ "g", "source.x" }));

    // Renaming a top-level group to such a name writes it from the top level after the first group.
    const char* named_source
        = "model {\n  // keep me\n  g = group \"G\"\n  x = group \"X\"\n  y = group \"Y\"\n"
          "  a = process \"A\" in g x\n  b = process \"B\" in y g\n}\n";
    ParseResult named = parse(named_source);
    auto named_text = test::ok(
        update_source(named_source, op::ChangeElementId { "x", "source", { }, { }, { } }, &named));
    EXPECT_TRUE(named_text.minimal) << named_text.source;
    EXPECT_NE(named_text.source.find("a = process \"A\" in g .source\n"), std::string::npos)
        << named_text.source;
    EXPECT_EQ(parse(named_text.source).model.elements.find("a")->member_of, ids({ "g", "source" }));
    // A nested one is written by its full id there instead, by an element or a line in its block.
    const char* nested_source
        = "model {\n  // keep me\n  p = system {\n    g = group \"G\"\n    x = group \"X\"\n"
          "    a = process in g x\n    m = process\n    n = process\n    l = m -> n in g x\n  "
          "}\n}\n";
    ParseResult nested_parsed = parse(nested_source);
    auto nested_text = test::ok(update_source(
        nested_source, op::ChangeElementId { "p.x", "p.source", { }, { }, { } }, &nested_parsed));
    EXPECT_TRUE(nested_text.minimal) << nested_text.source;
    EXPECT_NE(nested_text.source.find("a = process in g p.source\n"), std::string::npos)
        << nested_text.source;
    EXPECT_NE(nested_text.source.find("l = m -> n in g p.source\n"), std::string::npos)
        << nested_text.source;
    // An unresolved name before it is a group all the same.
    const char* unknown_source = "model {\n  // keep me\n  p = system {\n    x = group \"X\"\n    "
                                 "a = process in unknwn x\n  }\n}\n";
    ParseResult unknown = parse(unknown_source);
    auto unknown_text = test::ok(update_source(
        unknown_source, op::ChangeElementId { "p.x", "p.source", { }, { }, { } }, &unknown));
    EXPECT_NE(unknown_text.source.find("// keep me"), std::string::npos) << unknown_text.source;
    EXPECT_NE(unknown_text.source.find("a = process in unknwn p.source\n"), std::string::npos)
        << unknown_text.source;
    // Renaming the first part of a dotted group keeps it a group: no clause goes on with a `.`.
    const char* dotted_source = "model {\n  // keep me\n  g = group \"G\"\n  x = system \"X\" {\n  "
                                "  y = group \"Y\"\n  }\n"
                                "  a = process in g x.y\n}\n";
    ParseResult dotted_parsed = parse(dotted_source);
    auto dotted_text = test::ok(update_source(
        dotted_source, op::ChangeElementId { "x", "source", { }, { }, { } }, &dotted_parsed));
    EXPECT_TRUE(dotted_text.minimal) << dotted_text.source;
    EXPECT_NE(dotted_text.source.find("a = process in g source.y\n"), std::string::npos)
        << dotted_text.source;
    // A longer path an inner element hides is written from the top level after the first group.
    const char* shadow_source
        = "model {\n  g = group \"G\"\n  p = system {\n    source = group \"S\"\n    s = system {\n"
          "      p = system {\n        source = process\n      }\n      a = process in g\n    }\n  "
          "}\n}\n";
    ParseResult shadow = parse(shadow_source);
    Element shadowed = *shadow.model.elements.find("p.s.a");
    shadowed.member_of = { "g", "p.source" };
    auto hidden_text
        = test::ok(update_source(shadow_source, op::UpdateElement { shadowed }, &shadow));
    EXPECT_TRUE(hidden_text.minimal) << hidden_text.source;
    EXPECT_NE(hidden_text.source.find("a = process in g .p.source\n"), std::string::npos)
        << hidden_text.source;
    // So is one beside a top-level group named like a clause.
    Model with_top = parse(
        "model {\n  source = group \"S\"\n  p = system {\n    target = group \"T\"\n    s = system "
        "{\n"
        "      p = system {\n        target = process\n      }\n      a = process\n    }\n  }\n}\n")
                         .model;
    Element top_a = *with_top.elements.find("p.s.a");
    top_a.member_of = { "p.target", "source" };
    std::string top_text = print(test::apply_ok(with_top, op::UpdateElement { top_a }).model);
    EXPECT_NE(top_text.find("a = process in target .source\n"), std::string::npos) << top_text;
    EXPECT_EQ(
        parse(top_text).model.elements.find("p.s.a")->member_of, ids({ "p.target", "source" }));
    shadowed.member_of = { "p.source", "g" };
    auto shadow_text
        = test::ok(update_source(shadow_source, op::UpdateElement { shadowed }, &shadow));
    EXPECT_EQ(shadow_text.result.model.elements.find("p.s.a")->member_of, ids({ "p.source", "g" }))
        << shadow_text.source;

    // A path relative to an enclosing block reads back, so it is kept.
    const char* deep_source
        = "model {\n  // keep me\n  p = system {\n    x = group \"X\"\n    g = system \"G\" {\n"
          "      source = group \"S\"\n    }\n    a = process \"A\" in x g.source\n  }\n}\n";
    ParseResult deep = parse(deep_source);
    ASSERT_TRUE(errors(deep).empty()) << errors(deep)[0];
    Element deep_a = *deep.model.elements.find("p.a");
    EXPECT_EQ(deep_a.member_of, ids({ "p.x", "p.g.source" }));
    deep_a.description = "d";
    auto deep_text = test::ok(update_source(deep_source, op::UpdateElement { deep_a }, &deep));
    EXPECT_TRUE(deep_text.minimal) << deep_text.source;
    EXPECT_EQ(parse(print(deep_text.model)).model.elements.find("p.a")->member_of,
        ids({ "p.x", "p.g.source" }));
    // A rename that would make the text read another group writes it from the top level.
    const char* taken_source
        = "model {\n  g = group \"G\"\n  p = system {\n    y = group \"Y\"\n    s = system {\n"
          "      p = system {\n        source = process\n      }\n      a = process in g y\n    "
          "}\n  }\n}\n";
    ParseResult taken = parse(taken_source);
    ASSERT_TRUE(errors(taken).empty()) << errors(taken)[0];
    auto taken_text = test::ok(update_source(
        taken_source, op::ChangeElementId { "p.y", "p.source", { }, { }, { } }, &taken));
    EXPECT_TRUE(taken_text.minimal) << taken_text.source;
    EXPECT_NE(taken_text.source.find("a = process in g .p.source\n"), std::string::npos)
        << taken_text.source;
    // So does an added element that takes its name.
    const char* adds_source
        = "model {\n  g = group \"G\"\n  p = system {\n    source = group \"S\"\n    s = system {\n"
          "      p = system {\n        x = process\n      }\n      a = process in g p.source\n    "
          "}\n  }\n}\n";
    ParseResult adds = parse(adds_source);
    ASSERT_TRUE(errors(adds).empty()) << errors(adds)[0];
    Element hider;
    hider.id = "p.s.p.source";
    hider.kind = "process";
    hider.parent = "p.s.p";
    hider.name = "Hider";
    auto added = test::ok(update_source(adds_source, op::AddElement { hider }, &adds));
    EXPECT_TRUE(added.minimal) << added.source;
    EXPECT_NE(added.source.find("a = process in g .p.source\n"), std::string::npos) << added.source;
    // A group named `new` is written bare in an `in` list: only a scenario step keeps such a word
    // longer.
    const char* new_source
        = "model {\n  x = group \"X\"\n  p = system {\n    new = group \"N\"\n    s = system {\n"
          "      p = system {\n        new = process\n      }\n      a = process in x new\n    }\n "
          " }\n"
          "  y = process\n}\n";
    ParseResult with_new = parse(new_source);
    ASSERT_TRUE(errors(with_new).empty()) << errors(with_new)[0];
    EXPECT_EQ(with_new.model.elements.find("p.s.a")->member_of, ids({ "x", "p.new" }));
    EXPECT_EQ(parse(print(with_new.model)).model.elements.find("p.s.a")->member_of,
        ids({ "x", "p.new" }));
    EXPECT_TRUE(
        update_source(new_source, op::ChangeElementId { "y", "yy", { }, { }, { } }, &with_new)
            .ok());
    // A group whose short and longer names are both taken is written from the top level.
    Model none = parse(
        "model {\n  g = group \"G\"\n  p = system {\n    source = group \"S\"\n    s = system {\n"
        "      source = process\n      p = system {\n        source = process\n      }\n      a = "
        "process\n"
        "    }\n  }\n}\n")
                     .model;
    Element none_a = *none.elements.find("p.s.a");
    for (const auto& order : { std::vector<ElementId> { "g", "p.source" },
             std::vector<ElementId> { "p.source", "g" } }) {
        none_a.member_of = order;
        std::string none_text = print(test::apply_ok(none, op::UpdateElement { none_a }).model);
        EXPECT_NE(none_text.find(".p.source"), std::string::npos) << none_text;
        EXPECT_EQ(parse(none_text).model.elements.find("p.s.a")->member_of, order) << none_text;
    }
    // An added element that would make an `on` read another element writes it from the top level.
    const char* on_source
        = "model {\n  p = system {\n    x = system\n    s = system {\n      p = system {\n"
          "        x = process\n      }\n      n = process \"hi\" on x\n    }\n  }\n}\n";
    ParseResult on_hidden = parse(on_source);
    ASSERT_TRUE(errors(on_hidden).empty()) << errors(on_hidden)[0];
    ASSERT_EQ(on_hidden.model.elements.find("p.s.n")->on, std::optional<ElementId>("p.x"));
    Element taker;
    taker.id = "p.s.x";
    taker.kind = "process";
    taker.parent = "p.s";
    auto on_kept = test::ok(update_source(on_source, op::AddElement { taker }, &on_hidden));
    EXPECT_TRUE(on_kept.minimal) << on_kept.source;
    EXPECT_NE(on_kept.source.find("n = process \"hi\" on .p.x\n"), std::string::npos)
        << on_kept.source;

    // So does `on`: only a message end reads such a word.
    const char* on_new
        = "model {\n  p = system {\n    new = system\n    s = system {\n      p = system {\n"
          "        new = process\n      }\n      n = process \"hi\" on new\n    }\n  }\n}\n";
    ParseResult on_parsed = parse(on_new);
    ASSERT_TRUE(errors(on_parsed).empty()) << errors(on_parsed)[0];
    ASSERT_EQ(on_parsed.model.elements.find("p.s.n")->on, std::optional<ElementId>("p.new"));
    EXPECT_EQ(parse(print(on_parsed.model)).model.elements.find("p.s.n")->on,
        std::optional<ElementId>("p.new"))
        << print(on_parsed.model);

    // First in the list, it keeps its short name.
    auto first_text = test::ok(update_source(
        nested_source, op::ChangeElementId { "p.g", "p.source", { }, { }, { } }, &nested_parsed));
    EXPECT_TRUE(first_text.minimal) << first_text.source;
    EXPECT_NE(first_text.source.find("a = process in source x\n"), std::string::npos)
        << first_text.source;
    Model line = parse("model {\n  g = group \"G\"\n  x = group \"X\"\n  m = process\n  n = "
                       "process\n  l = m -> n in g x\n}\n")
                     .model;
    std::string line_text
        = print(test::apply_ok(line, op::ChangeElementId { "x", "shared", { }, { }, { } }).model);
    EXPECT_NE(line_text.find("l = m -> n in g .shared\n"), std::string::npos) << line_text;

    // The model keeps the groups in the order given, which the text writes as it is: a later group
    // named like a clause from the top level. Renames and their undo agree with the text.
    Model stored
        = test::apply_ok(named.model, op::ChangeElementId { "y", "source", { }, { }, { } }).model;
    EXPECT_EQ(stored.elements.find("b")->member_of, ids({ "source", "g" }));
    Element c = *stored.elements.find("a");
    c.member_of = { "g", "source" };
    EXPECT_EQ(test::apply_ok(stored, op::UpdateElement { c }).model.elements.find("a")->member_of,
        ids({ "g", "source" }));
    EXPECT_TRUE(apply_operation(stored, op::ChangeElementId { "g", "shared", { }, { }, { } }).ok());
    auto [renamed_back, back]
        = test::apply_ok(stored, op::ChangeElementId { "source", "z", { }, { }, { } });
    EXPECT_TRUE(apply_operation(renamed_back, back).ok());

    // Nested: a later one is written by its full id, so it keeps its place and reads back.
    Model inner = parse("model {\n  p = system {\n    g = group \"G\"\n    source = group \"S\"\n  "
                        "  a = process\n  }\n}\n")
                      .model;
    Element pa = *inner.elements.find("p.a");
    pa.member_of = { "p.g", "p.source" };
    Model inner_kept = test::apply_ok(inner, op::UpdateElement { pa }).model;
    EXPECT_EQ(inner_kept.elements.find("p.a")->member_of, ids({ "p.g", "p.source" }));
    EXPECT_EQ(
        parse(print(inner_kept)).model.elements.find("p.a")->member_of, ids({ "p.g", "p.source" }));
    auto [inner_renamed, inner_back]
        = test::apply_ok(inner_kept, op::ChangeElementId { "p.source", "p.x", { }, { }, { } });
    EXPECT_TRUE(apply_operation(inner_renamed, inner_back).ok());
    EXPECT_TRUE(
        apply_operation(inner_kept, op::ChangeElementId { "p.g", "p.shared", { }, { }, { } }).ok());

    // Two nested groups written like clauses: the later one is written by its full id, so both
    // stay.
    Model clauses
        = parse("model {\n  p = system {\n    source = group \"S\"\n    target = group \"T\"\n"
                "    a = process \"A\" in source p.target\n  }\n}\n")
              .model;
    Element nested_a = *clauses.elements.find("p.a");
    EXPECT_EQ(nested_a.member_of, ids({ "p.source", "p.target" }));
    nested_a.name = "B";
    EXPECT_TRUE(apply_operation(clauses, op::UpdateElement { nested_a }).ok());
    auto [nested_removed, nested_back] = test::apply_ok(clauses, op::RemoveElement { "p.a" });
    EXPECT_TRUE(apply_operation(nested_removed, nested_back).ok());

    // Written by its full id outside the group's scope, such a name stays a group.
    const char* outside_source
        = "model {\n  // keep me\n  g = group \"G\"\n  p = system {\n    x = group \"X\"\n  }\n"
          "  a = process \"A\" in g p.x\n}\n";
    ParseResult outside = parse(outside_source);
    auto kept_text = test::ok(update_source(
        outside_source, op::ChangeElementId { "p.x", "p.source", { }, { }, { } }, &outside));
    EXPECT_TRUE(kept_text.minimal) << kept_text.source;
    EXPECT_NE(kept_text.source.find("a = process \"A\" in g p.source\n"), std::string::npos)
        << kept_text.source;

    // An element that stops hiding a group lets it be written short, but it keeps its place: the
    // printer writes it by its full id after the first group.
    const char* hidden_source
        = "model {\n  g = group \"G\"\n  p = system {\n    source = group \"S\"\n"
          "    s = system {\n      source = process\n      a = process \"A\" in g p.source\n    "
          "}\n  }\n}\n";
    ParseResult hidden = parse(hidden_source);
    EXPECT_EQ(hidden.model.elements.find("p.s.a")->member_of, ids({ "g", "p.source" }));
    for (const Operation& unhide :
        { Operation { op::ChangeElementId { "p.s.source", "p.s.z", { }, { }, { } } },
            Operation { op::RemoveElement { "p.s.source" } } }) {
        auto unhidden = test::ok(update_source(hidden_source, unhide, &hidden));
        EXPECT_EQ(unhidden.model.elements.find("p.s.a")->member_of, ids({ "g", "p.source" }));
        EXPECT_EQ(parse(unhidden.source).model.elements.find("p.s.a")->member_of,
            ids({ "g", "p.source" }))
            << unhidden.source;
        EXPECT_EQ(parse(print(unhidden.model)).model.elements.find("p.s.a")->member_of,
            ids({ "g", "p.source" }));
    }
    // First in every list, it is renamed in place, comments and all.
    auto first = test::ok(
        update_source(named_source, op::ChangeElementId { "y", "source", { }, { }, { } }, &named));
    EXPECT_TRUE(first.minimal) << first.source;
    EXPECT_NE(first.source.find("// keep me"), std::string::npos) << first.source;
    EXPECT_NE(first.source.find("b = process \"B\" in source g\n"), std::string::npos)
        << first.source;
    ParseResult renamed = parse(first.source);
    ASSERT_TRUE(errors(renamed).empty()) << first.source;
    EXPECT_EQ(renamed.model.elements.find("b")->member_of, ids({ "source", "g" }));
}

TEST(Membership, RemovingALineAndAGroupAtOnceDetachesAndUngroupsWhatStays)
{
    Model model = parse(R"dd(model {
  holder = system "Holder" {
    g = group "G"
    b = process "B"
  }
  a = process "A"
  enrol = a -> holder.b
  c = process "C" on enrol in holder.g
}
)dd")
                      .model;
    auto [removed, inverse] = test::apply_ok(model, op::RemoveElement { "holder" });
    const Element& c = *removed.elements.find("c");
    EXPECT_FALSE(c.on_relationship.has_value());
    EXPECT_TRUE(c.member_of.empty());
    Model restored = test::apply_ok(removed, inverse).model;
    EXPECT_EQ(*restored.elements.find("c"), *model.elements.find("c"));
}

TEST(Membership, AFixedLayoutPlacesPortsOnGroupedElements)
{
    auto parsed = parse(R"dd(model {
  g = group "G"
  api = container "API" in g {
    http = port "HTTP"
  }
  db = process "DB" in g
  db -> api.http
}
view main {
  include *
  layout fixed
  pin api at 0, 0
  pin db at 300, 0
}
)dd");
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    Geometry geometry
        = test::ok(layout(test::ok(resolve_view(parsed.model, "main")), create_measure()));
    EXPECT_TRUE(inside(geometry, "api", "g"));
    EXPECT_TRUE(inside(geometry, "db", "g"));
    const Box* api = geometry.nodes.find("api");
    const Box* http = geometry.nodes.find("api.http");
    ASSERT_TRUE(api && http);
    // On the edge of API's box, across it.
    EXPECT_TRUE(http->x < api->x + api->width && http->x + http->width > api->x);
    EXPECT_TRUE(http->y < api->y + api->height && http->y + http->height > api->y);
}

TEST(Membership, APortInAGroupFromElsewhereMakesNoGroup)
{
    // Such a model only comes from JSON: the layout and the drawing still agree.
    Model model = parse("model {\n  g = process \"G\"\n  a = container \"A\" {\n    p = port "
                        "\"P\"\n  }\n  x = process \"X\"\n}\nview main {\n  include *\n}\n")
                      .model;
    Element p = *model.elements.find("a.p");
    p.member_of = { "g" };
    model.elements.set("a.p", p);
    Element x = *model.elements.find("x");
    x.member_of = { "a.p" };
    model.elements.set("x", x);
    ResolvedView view = test::ok(resolve_view(model, "main"));
    Geometry geometry = test::ok(layout(view, create_measure()));
    EXPECT_TRUE(geometry.nodes.contains("g")); // laid out as any node, not left for its members
    std::string svg = render_svg(view, geometry);
    EXPECT_EQ(svg.find("stroke-dasharray=\"6 4\""), std::string::npos) << svg;
}

TEST(Membership, EveryWordThatEndsTheListReadsBackAsAGroup)
{
    // Each word that ends a list after the first group, as a group's name: written so it reads
    // back.
    for (const char* word : { "classifier", "shape", "tag", "description", "style", "prop", "on",
             "in", "source", "target", "multiplicity", "navigable", "not", "composite", "shared",
             "owned", "qualifier" }) {
        ASSERT_TRUE(ends_a_group_list(word)) << word;
        const std::string w(word);
        ParseResult declared = parse("model {\n  p = system {\n    g = group \"G\"\n    " + w
            + " = group \"W\"\n    h = group \"H\"\n    a = process \"A\"\n  }\n}\n");
        if (!errors(declared).empty()) {
            continue; // no element takes this name (`tag`)
        }
        const Model& model = declared.model;
        Element a = *model.elements.find("p.a");
        a.member_of = { "p.g", "p." + w, "p.h" };
        std::string printed = print(test::apply_ok(model, op::UpdateElement { a }).model);
        ParseResult again = parse(printed);
        ASSERT_TRUE(errors(again).empty()) << printed << errors(again)[0];
        auto groups = again.model.elements.find("p.a")->member_of;
        std::sort(groups.begin(), groups.end());
        std::vector<ElementId> want { "p.g", "p.h", "p." + w };
        std::sort(want.begin(), want.end());
        EXPECT_EQ(groups, want) << printed;
    }
}

TEST(Membership, AGroupNamedLikeAClauseWrittenSecondSaysToWriteItFromTheTopLevel)
{
    EXPECT_EQ(first_error("model {\n  g = group \"G\"\n  source = group \"S\"\n  a = process \"A\" "
                          "in g source\n}\n"),
        "`source` after the first group of `in` starts a clause: write the group from the top "
        "level, `.source`");
    EXPECT_EQ(first_error("model {\n  g = group \"G\"\n  p = system {\n    shared = group \"S\"\n  "
                          "}\n  x = process\n"
                          "  y = process\n  l = x -> y in g shared\n}\n"),
        "`shared` after the first group of `in` starts a clause: write the group by a longer path "
        "with a `.`, or from the top level by its whole id, as `.p.shared`");
    // On a line, `source` alone after the groups, with a group of that name.
    EXPECT_EQ(
        first_error(
            "model {\n  g = group \"G\"\n  source = group \"S\"\n  x = process\n  y = process\n"
            "  l = x -> y in g source\n}\n"),
        "`source` after the first group of `in` starts a clause: write the group from the top "
        "level, `.source`");
    // With no group of that name, the mistake is more likely the clause's own.
    EXPECT_EQ(first_error("model {\n  g = group \"G\"\n  a = process \"A\" in g composite\n}\n"),
        "\"composite\" says what a line says about its end; an element has none");
}

} // namespace membership_test
