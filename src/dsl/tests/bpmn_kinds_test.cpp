// The bpmn library's kinds: one per BPMN element, drawn from its facts (an event's ring and
// marker, a task's icon and the markers along its bottom), the old names as errors that show the
// new spelling, the abstract bases, and what a boundary event's `on` says.

#include <gtest/gtest.h>

#include <algorithm>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace bpmn_kinds_test {

using namespace dd;

namespace {

    library::LibrarySet bpmn_set()
    {
        return library::resolve_uses({ { "bpmn", "^1", "b" } }, { library::builtin_source() }).set;
    }

    /// A kind's drawing with the given facts, as the renderer draws an element of it.
    std::string drawn(const library::LibrarySet& set, const std::string& kind,
        const std::vector<std::pair<std::string, std::string>>& facts, const Style& style = { })
    {
        auto art = set.kind(kind);
        if (!art || !art->drawing) {
            ADD_FAILURE() << kind << " has no drawing";
            return { };
        }
        FactLookup lookup = [&facts](std::string_view name) -> std::optional<std::string> {
            for (const auto& [n, v] : facts) {
                if (n == name) {
                    return v;
                }
            }
            return std::nullopt;
        };
        return draw_kind(*art->drawing, lookup, style).body.value_or("");
    }

    std::size_t count(const std::string& haystack, const std::string& needle)
    {
        std::size_t n = 0;
        for (auto at = haystack.find(needle); at != std::string::npos;
            at = haystack.find(needle, at + 1)) {
            ++n;
        }
        return n;
    }

    /// How many markers a kind's drawing puts in its row: each is placed at the row's height.
    std::size_t row_markers(const library::LibrarySet& set, const std::string& kind,
        const std::vector<std::pair<std::string, std::string>>& facts)
    {
        auto art = set.kind(kind);
        if (!art || !art->drawing) {
            return 0;
        }
        std::ostringstream at;
        at << " " << art->drawing->row_y << ")\">";
        return count(drawn(set, kind, facts), at.str());
    }

    std::vector<library::UnknownReference> unknown_in(const std::string& source)
    {
        auto r = dsl::parse(source);
        return library::LibraryCheck(r.model, bpmn_set()).unknown_references();
    }

} // namespace

TEST(BpmnKinds, AnEventsMarkerAndRingComeFromItsFacts)
{
    const auto set = bpmn_set();
    const std::string plain = drawn(set, "b:start", { });
    const std::string timer = drawn(set, "b:start", { { "trigger", "timer" } });
    const std::string message = drawn(set, "b:start", { { "trigger", "message" } });
    EXPECT_NE(plain, timer);
    EXPECT_NE(timer, message);
    // Not interrupting: the ring is another part.
    EXPECT_NE(
        drawn(set, "b:start", { { "trigger", "timer" }, { "interrupting", "false" } }), timer);
    // A value with no part of its own draws the ring alone; an unknown one too.
    EXPECT_EQ(drawn(set, "b:start", { { "trigger", "none" } }), plain);
    EXPECT_EQ(drawn(set, "b:start", { { "trigger", "nonsense" } }), plain);
    // An end event's terminate marker is drawn too (it has no outline variant).
    EXPECT_NE(drawn(set, "b:end", { { "trigger", "terminate" } }), drawn(set, "b:end", { }));
}

TEST(BpmnKinds, AnActivitysMarkersGoInARowAlongItsBottom)
{
    const auto set = bpmn_set();
    EXPECT_EQ(row_markers(set, "b:usertask", { }), 0u);
    EXPECT_EQ(row_markers(set, "b:usertask", { { "loop", "parallel" } }), 1u);
    EXPECT_EQ(
        row_markers(set, "b:usertask", { { "loop", "parallel" }, { "compensation", "true" } }), 2u);
    // A collapsed sub-process always has its plus; a call activity calling a process has one too.
    EXPECT_EQ(row_markers(set, "b:transaction", { }), 1u);
    EXPECT_EQ(row_markers(set, "b:callactivity", { }), 1u);
    EXPECT_EQ(row_markers(set, "b:callactivity", { { "calls", "scripttask" } }), 0u);
    // What it calls is a task kind, with that kind's icon.
    EXPECT_GT(drawn(set, "b:callactivity", { { "calls", "usertask" } }).size(),
        drawn(set, "b:callactivity", { { "calls", "task" } }).size());
    // The typed tasks inherit the facts of the task they are built on.
    const auto facts = set.kind_facts("b:servicetask");
    EXPECT_TRUE(find_fact_spec(facts, "loop"));
    EXPECT_TRUE(find_fact_spec(facts, "compensation"));
}

TEST(BpmnKinds, AnExclusiveGatewaysXIsALook)
{
    const auto set = bpmn_set();
    Style hidden;
    hidden.set("gatewayMarker", "0"); // `gatewayMarker false`, as a style stores it
    const std::string with_x = drawn(set, "b:exclusive", { });
    const std::string without = drawn(set, "b:exclusive", { }, hidden);
    EXPECT_LT(without.size(), with_x.size());
    EXPECT_EQ(without, drawn(set, "b:complex", { }).substr(0, without.size()));
}

TEST(BpmnKinds, OldNamesAreErrorsThatShowTheNewSpelling)
{
    auto unknown = unknown_in(R"(use "bpmn@^1" as b
model {
  check = b:user_task "Check"
  late = b:intermediate_catch_event_timer "2 days"
  c = b:call_activity_loop "Call"
}
)");
    ASSERT_EQ(unknown.size(), 3u);
    for (const auto& u : unknown) {
        EXPECT_TRUE(u.error) << u.message();
    }
    EXPECT_EQ(unknown[0].message(), "\"b:user_task\" was renamed: write b:usertask");
    EXPECT_TRUE(unknown[1].message().starts_with(
        "\"b:intermediate_catch_event_timer\" was renamed: write b:catch trigger timer"))
        << unknown[1].message();
    EXPECT_EQ(unknown[2].message(),
        "\"b:call_activity_loop\" was renamed: write b:callactivity calls task loop standard");
}

TEST(BpmnKinds, WhereNoFactsCanBeWrittenAnOldNameShowsTheKindAlone)
{
    auto unknown = unknown_in(R"(use "bpmn@^1" as b
kind step = b:user_task {}
style b:start_event_timer { fill "#ff0000" }
style b:exclusive_gateway_plain { fill "#ff0000" }
)");
    ASSERT_EQ(unknown.size(), 3u);
    EXPECT_EQ(unknown[0].declared_kind, "step");
    EXPECT_EQ(unknown[0].message(), "\"b:user_task\" was renamed: write b:usertask");
    EXPECT_EQ(unknown[1].message(),
        "\"b:start_event_timer\" was renamed: write b:start; a style rule takes no facts: its "
        "elements are now written b:start trigger timer");
    EXPECT_EQ(unknown[2].message(),
        "\"b:exclusive_gateway_plain\" was renamed: write b:exclusive; a style rule takes no "
        "facts: its elements are now written b:exclusive, styled with gatewayMarker false");
    for (const auto& u : unknown) {
        EXPECT_TRUE(u.error);
    }
}

TEST(BpmnKinds, AKindDeclarationOrAShapeWithAnOldNameSaysWhatItsElementsAreWrittenAs)
{
    auto unknown = unknown_in(R"(use "bpmn@^1" as b
kind late = b:start_event_timer {}
style process { shape b:start_event_timer }
)");
    std::vector<std::string> messages;
    for (const auto& u : unknown) {
        EXPECT_TRUE(u.error) << u.message();
        messages.push_back(u.message());
    }
    EXPECT_EQ(messages,
        (std::vector<std::string> {
            "\"b:start_event_timer\" was renamed: write b:start; a kind declaration takes no "
            "facts: "
            "its elements are now written b:start trigger timer",
            "\"b:start_event_timer\" was renamed, and is a kind, not a shape: write its elements "
            "as "
            "b:start trigger timer",
        }));
}

TEST(BpmnKinds, AViewSelectorWithAnOldNameIsAnError)
{
    auto r = dsl::parse(R"(use "bpmn@^1" as b
model {
  t = b:task "T"
}
view v {
  include b:user_task
}
)");
    ASSERT_EQ(r.diagnostics.size(), 1u) << testing::PrintToString(r.diagnostics.size());
    EXPECT_EQ(r.diagnostics[0].severity, dsl::Severity::Error);
    EXPECT_EQ(r.diagnostics[0].message, "\"b:user_task\" was renamed: write b:usertask");

    auto timer = dsl::parse("use \"bpmn@^1\" as b\nmodel {\n  s = b:start \"S\"\n}\nview v {\n  "
                            "include b:start_event_timer\n}\n");
    ASSERT_EQ(timer.diagnostics.size(), 1u);
    EXPECT_EQ(timer.diagnostics[0].message,
        "\"b:start_event_timer\" was renamed: write b:start; a view selector takes no "
        "facts: its elements are now written b:start trigger timer");
}

TEST(BpmnKinds, AShapeThatIsAKindNowSaysSo)
{
    auto unknown = unknown_in(R"(use "bpmn@^1" as b
style x { shape b:task }
model {
  x = process "X"
}
)");
    ASSERT_EQ(unknown.size(), 1u);
    EXPECT_EQ(
        unknown[0].message(), "\"b:task\" is a kind, not a shape: give the elements that kind");
}

TEST(BpmnKinds, AnElementsShapeThatIsAKindNowSaysSo)
{
    // An element's own shape, as model JSON or an import gives it.
    auto r = dsl::parse("use \"bpmn@^1\" as b\nmodel {\n  x = process \"X\"\n}\n");
    ASSERT_NE(r.model.elements.find("x"), nullptr);
    Element x = *r.model.elements.find("x");
    x.shape = "b:task";
    r.model.elements.set("x", std::move(x));
    auto unknown = library::LibraryCheck(r.model, bpmn_set()).unknown_references();
    ASSERT_EQ(unknown.size(), 1u);
    EXPECT_EQ(unknown.back().message(),
        "\"b:task\" is a kind, not a shape: write it as the element's kind");
}

TEST(BpmnKinds, AnAssociationsDirectionIsAFactNotATwoWayArrow)
{
    auto unknown = unknown_in(R"(use "bpmn@^1" as b
model {
  t = b:task "T"
  a = b:annotation "A"
  both = a <-[b:association]-> t
  one = a -[b:association]-> t towards both
}
)");
    ASSERT_EQ(unknown.size(), 1u);
    EXPECT_FALSE(unknown[0].error);
    EXPECT_EQ(unknown[0].element, "both");
    EXPECT_EQ(unknown[0].message(),
        "A b:association to both ends is written `-[b:association]-> … towards both`, not with "
        "`<-`");
}

TEST(BpmnKinds, AnAssociationToBothEndsIsDrawnSoHoweverItIsWritten)
{
    auto r = dsl::parse(R"(use "bpmn@^1" as b
model {
  t = b:task "T"
  a = b:annotation "A"
  arrow = a <-[b:association]-> t
  fact = a -[b:association]-> t towards both
  plain = a -[b:association]-> t
}
)");
    std::string svg = test::render_with_libraries(with_default_view(r.model), "default");
    auto edge = [&](const std::string& id) {
        auto at = svg.find("data-id=\"" + id + "\"");
        return at == std::string::npos ? std::string() : svg.substr(at, svg.find("</g>", at) - at);
    };
    for (const char* both : { "arrow", "fact" }) {
        EXPECT_TRUE(test::contains(edge(both), "marker-start=")) << edge(both);
        EXPECT_TRUE(test::contains(edge(both), "marker-end=")) << edge(both);
    }
    EXPECT_FALSE(test::contains(edge("plain"), "marker-start=")) << edge("plain");
    EXPECT_FALSE(test::contains(edge("plain"), "marker-end=")) << edge("plain");
}

TEST(BpmnKinds, AnAbstractKindIsOnlyBuiltOn)
{
    auto unknown = unknown_in(R"(use "bpmn@^1" as b
model {
  e = b:event "Something"
  g = b:gateway "Which?"
}
style b:event { fill "#ffeeee" }
)");
    ASSERT_EQ(unknown.size(), 2u);
    EXPECT_TRUE(unknown[0].error);
    EXPECT_EQ(unknown[0].message(),
        "\"b:event\" is what other kinds are built on; write one of them: b:start, b:catch, "
        "b:throw, b:boundary or b:end");
    EXPECT_EQ(unknown[1].element, "g");
    // A kind built on it is no error.
    EXPECT_TRUE(unknown_in("use \"bpmn@^1\" as b\nmodel {\n  s = b:start \"Go\"\n}\n").empty());
}

TEST(BpmnKinds, ABoundaryEventSitsOnItsActivity)
{
    auto unknown = unknown_in(R"(use "bpmn@^1" as b
model {
  ship = b:task "Ship"
  late = b:boundary "2 days" on ship trigger timer
  lost = b:boundary "Lost" trigger error
  wait = b:catch "Wait" on ship trigger timer
  tick = b:catch "Tick" trigger timer
}
)");
    ASSERT_EQ(unknown.size(), 2u);
    EXPECT_FALSE(unknown[0].error);
    EXPECT_EQ(unknown[0].element, "lost");
    EXPECT_EQ(unknown[0].message(),
        "A b:boundary sits on another element: write `on` and the element's name");
    EXPECT_EQ(unknown[1].element, "wait");
    EXPECT_EQ(
        unknown[1].message(), "A b:catch on another element is a b:boundary: write b:boundary");
}

TEST(BpmnKinds, ASequenceFlowsFactsDrawItsStart)
{
    auto r = dsl::parse(R"(use "bpmn@^1" as b
model {
  t = b:task "Check"
  u = b:usertask "Approve"
  x = b:exclusive "OK?"
  done = b:end "Done"
  other = b:end "Other"
  checked = t -> x condition "checked"
  approved = u -> x condition "approved"
  yes = x -> done "yes" condition "ok"
  no = x -> other "no" default true
}
)");
    ASSERT_TRUE(std::ranges::none_of(
        r.diagnostics, [](const auto& d) { return d.severity == dsl::Severity::Error; }));
    std::string svg = test::render_with_libraries(with_default_view(r.model), "default");
    auto edge = [&](const std::string& id) {
        auto at = svg.find("data-id=\"" + id + "\"");
        return at == std::string::npos ? std::string() : svg.substr(at, svg.find("</g>", at) - at);
    };
    // A conditional flow from an activity starts with a hollow diamond; from a gateway the gateway
    // says it. The default flow starts with a slash.
    EXPECT_TRUE(test::contains(edge("checked"), "marker-start=\"url(#dd-m-diamond"))
        << edge("checked");
    // A kind built on the task is an activity too.
    EXPECT_TRUE(test::contains(edge("approved"), "marker-start=\"url(#dd-m-diamond"))
        << edge("approved");
    EXPECT_FALSE(test::contains(edge("yes"), "marker-start")) << edge("yes");
    EXPECT_TRUE(test::contains(edge("no"), "marker-start=\"url(#dd-m-dash")) << edge("no");
}

TEST(BpmnKinds, ADataObjectsStateIsDrawnUnderItsName)
{
    auto r = dsl::parse(R"(use "bpmn@^1" as b
model {
  order = b:dataobject "Order" state "approved"
}
)");
    std::string svg = test::render_with_libraries(with_default_view(r.model), "default");
    EXPECT_TRUE(test::contains(svg, "[approved]")) << svg;
}

TEST(BpmnKinds, AChoreographysBandsNameItsParticipants)
{
    auto r = dsl::parse(R"(use "bpmn@^1" as b
model {
  buyer = b:pool "Buyer"
  seller = b:pool "Seller"
  order = b:choreographytask "Order" party buyer party seller initiator buyer
}
)");
    std::string svg = test::render_with_libraries(with_default_view(r.model), "default");
    auto at = svg.find("data-id=\"order\"");
    ASSERT_NE(at, std::string::npos);
    const std::string node = svg.substr(at);
    EXPECT_TRUE(test::contains(node, ">Buyer</text>")) << node;
    EXPECT_TRUE(test::contains(node, ">Seller</text>")) << node;
    // The band of the participant that does not initiate is shaded.
    EXPECT_EQ(count(node.substr(0, node.find(">Seller</text>")), "fill-opacity=\"0.15\""), 1u);
}

// A view that draws the activity and not its participants (an imported choreography, whose bands
// are not pools) still names them in its bands.
TEST(BpmnKinds, ABandNamesAParticipantTheViewDoesNotDraw)
{
    auto r = dsl::parse(R"(use "bpmn@^1" as b
model {
  buyer = b:pool "Big Buyer"
  seller = b:pool "Seller Co"
  order = b:choreographytask "Order" party buyer party seller initiator buyer
}
view only {
  include order
}
)");
    for (const auto& d : r.diagnostics) {
        ADD_FAILURE() << d.message;
    }
    const std::string svg = test::render_with_libraries(r.model, "only");
    EXPECT_TRUE(test::contains(svg, ">Big Buyer</text>")) << svg;
    EXPECT_TRUE(test::contains(svg, ">Seller Co</text>")) << svg;
}

// Only an association ends on a line in BPMN: another bpmn line that does warns with the kind to
// write.
TEST(BpmnKinds, OnlyAnAssociationEndsOnALine)
{
    auto r = dsl::parse(R"(use "bpmn@^1" as b
model {
  s = b:start
  e = b:end
  t = b:task
  m = b:message
  why = b:annotation "Why"
  go = s -> e
  why -[b:association]-> go
  t -[b:messageflow]-> go message m
}
)");
    std::vector<std::string> messages;
    for (const auto& d : r.diagnostics) {
        messages.push_back(d.message);
    }
    ASSERT_EQ(messages.size(), 1u) << testing::PrintToString(messages);
    EXPECT_EQ(r.diagnostics[0].severity, dsl::Severity::Warning);
    EXPECT_EQ(messages[0],
        "Only an association ends on a line in BPMN, and the export writes this line as one: write "
        "-[b:association]->");
}

TEST(BpmnKinds, AKindIsBuiltOnceAndSharedByTheRenderer)
{
    // Rendering asks for an element's kind on every frame: the drawing is built the first time
    // only.
    const auto set = bpmn_set();
    const auto first = set.kind("b:start");
    ASSERT_TRUE(first && first->drawing);
    EXPECT_EQ(set.kind("b:start")->drawing.get(), first->drawing.get());
    const auto through_renderer = set.renderer().kinds("b:start");
    ASSERT_TRUE(through_renderer);
    EXPECT_EQ(through_renderer->drawing.get(), first->drawing.get());
    EXPECT_FALSE(set.kind("b:nosuchkind"));
}

TEST(BpmnKinds, AnImportedEventSubProcessWithItsStartEventIsDottedAndWrapsItsName)
{
    // An import keeps each element's draw.io style, so the sub-process is drawn as its own box.
    auto r = dsl::parse(R"(use "bpmn@^1" as b
model {
  e = b:eventsubprocess "Message-Event Sub-Process, Non-interrupting, Expanded" {
    s = b:start trigger message interrupting false
  }
}
)");
    ASSERT_NE(r.model.elements.find("e"), nullptr);
    Element e = *r.model.elements.find("e");
    Style drawio;
    drawio.set("whiteSpace", "wrap");
    e.style = drawio;
    r.model.elements.set("e", std::move(e));
    std::string svg = test::render_with_libraries(with_default_view(r.model), "default");
    auto at = svg.find("data-id=\"e\"");
    ASSERT_NE(at, std::string::npos);
    const std::string box = svg.substr(at, svg.find("</g>", at) - at);
    EXPECT_TRUE(test::contains(box, "stroke-dasharray=\"3 3\"")) << box;
    // Its style wraps the name to the box: more than one line.
    EXPECT_GT(count(box, "<text"), 1u) << box;

    // Without `whiteSpace=wrap` the header is one line, as draw.io draws it.
    Element plain = *r.model.elements.find("e");
    plain.style = Style { };
    r.model.elements.set("e", std::move(plain));
    svg = test::render_with_libraries(with_default_view(r.model), "default");
    at = svg.find("data-id=\"e\"");
    ASSERT_NE(at, std::string::npos);
    EXPECT_EQ(count(svg.substr(at, svg.find("</g>", at) - at), "<text"), 1u);
}

} // namespace bpmn_kinds_test
