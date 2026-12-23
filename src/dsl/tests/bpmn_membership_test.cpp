// BPMN's lanes and groups on membership (`in`): a flow node belongs to its pool and is `in` the
// lane that lists it, a lane owns only its child lanes, and a group gathers its members without
// owning them. How the language checks it, and how BPMN import and export read and write it
// (flowNodeRef, childLaneSet, categoryValueRef).

#include <gtest/gtest.h>

#include <cstddef>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/library/library.hpp"
#include "helpers.hpp"

namespace bpmn_membership_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    const Element& element(const Model& model, std::string_view id)
    {
        const Element* e = model.elements.find(id);
        if (!e) {
            test::stop("no element " + std::string(id));
        }
        return *e;
    }

    std::vector<std::string> groups(const std::vector<ElementId>& member_of)
    {
        return { member_of.begin(), member_of.end() };
    }

    const char* const kShop = R"(use "bpmn@^1" as bpmn
model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales" {
      desk = bpmn:lane "Desk"
      phone = bpmn:lane "Phone"
    }
    billing = bpmn:lane "Billing"
    take = bpmn:usertask "Take order" in sales.desk
    call = bpmn:task "Call back" in sales.phone
    charge = bpmn:servicetask "Charge card" in billing audited
    late = bpmn:boundary "2 days" on charge trigger timer in billing
    take -> call
    paid = call -> charge in audited
  }
  audited = group "Audited"
}
view v {
  include **
  layout layered direction right
}
)";

    std::size_t count_of(const std::string& text, const std::string& needle)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(needle); at != std::string::npos;
            at = text.find(needle, at + 1)) {
            ++n;
        }
        return n;
    }

    // Every element placed by hand, so draw.io gets what the layout would leave out.
    io::DrawioPage placed(const Model& model)
    {
        io::DrawioPage page { "v", { }, { } };
        double y = 0;
        for (const Element& e : model.elements) {
            page.nodes.set(e.id, Box { 0, y += 10, 40, 20 });
        }
        return page;
    }

} // namespace

// ── The language ─────────────────────────────────────────────────────────────────────────────

TEST(BpmnMembership, AFlowNodeStaysInItsPoolAndIsInItsLane)
{
    auto r = parse(kShop);
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(test::summary(r));
    EXPECT_EQ(element(r.model, "shop.take").parent, "shop");
    EXPECT_EQ(groups(element(r.model, "shop.take").member_of),
        (std::vector<std::string> { "shop.sales.desk" }));
    EXPECT_EQ(element(r.model, "shop.sales.desk").parent, "shop.sales");
    EXPECT_EQ(groups(element(r.model, "shop.charge").member_of),
        (std::vector<std::string> { "shop.billing", "audited" }));
}

TEST(BpmnMembership, ALaneOwnsOnlyItsChildLanes)
{
    auto r = parse(R"(use "bpmn@^1" as bpmn
kind team = bpmn:lane { }
model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales" {
      desk = team "Desk" {
        call = bpmn:task "Call back"
      }
      take = bpmn:task "Take order"
    }
  }
  loose = bpmn:lane "Loose" {
    why = bpmn:annotation "Why"
  }
}
)");
    // Each shows where to declare it instead (the nearest element that may own it) and the `in`
    // that names the lane from there.
    EXPECT_EQ(test::errors(r),
        (std::vector<std::string> { "A team (a bpmn:lane) owns only bpmn:lane, so call cannot be "
                                    "inside desk: declare it in shop and "
                                    "write `call = \xE2\x80\xA6 in sales.desk`",
            "A bpmn:lane owns only bpmn:lane, so take cannot be inside sales: declare it in shop "
            "and write "
            "`take = \xE2\x80\xA6 in sales`",
            "A bpmn:lane owns only bpmn:lane, so why cannot be inside loose: declare it at the top "
            "of the model "
            "and write `why = \xE2\x80\xA6 in loose`" }))
        << testing::PrintToString(test::summary(r));
    // The message is at the element's name, as every declaration's is.
    ASSERT_EQ(test::summary(r).size(), 3u);
    EXPECT_TRUE(test::summary(r)[0].starts_with("7:9 error")) << test::summary(r)[0];
    // Following the advice gives a file without messages.
    auto fixed = parse(R"(use "bpmn@^1" as bpmn
kind team = bpmn:lane { }
model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales" {
      desk = team "Desk"
    }
    call = bpmn:task "Call back" in sales.desk
    take = bpmn:task "Take order" in sales
  }
  loose = bpmn:lane "Loose"
  why = bpmn:annotation "Why" in loose
}
)");
    EXPECT_TRUE(fixed.diagnostics.empty()) << testing::PrintToString(test::summary(fixed));
}

TEST(BpmnMembership, ADeclaredLaneOwnsWhatItsBaseOwns)
{
    auto r = parse(R"(use "bpmn@^1" as b
kind team = b:lane { }
model {
  shop = b:pool "Shop" {
    sales = team "Sales" {
      take = b:task "Take order"
    }
  }
}
)");
    ASSERT_EQ(test::errors(r).size(), 1u) << testing::PrintToString(test::summary(r));
    EXPECT_TRUE(test::errors(r)[0].starts_with("A team (a b:lane) owns only b:lane, so take"))
        << test::errors(r)[0];
}

TEST(BpmnMembership, AMembershipALaneCannotListIsAWarning)
{
    auto r = parse(R"(use "bpmn@^1" as bpmn
model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales" {
      desk = bpmn:lane "Desk"
    }
    billing = bpmn:lane "Billing"
    a = bpmn:task "A" in sales billing
    b = bpmn:task "B" in sales.desk sales
    c = bpmn:task "C" in sales.desk billing
  }
  other = bpmn:pool "Other" {
    ol = bpmn:lane "Other lane"
  }
  loose = bpmn:task "Loose" in other.ol
  top = bpmn:lane "Top"
  shop2 = bpmn:pool "Shop 2" {
    s2 = bpmn:lane "S2"
    t1 = bpmn:task "T1" in top
    sub = bpmn:subprocess "Sub" in s2 {
      inner = bpmn:task "Inner" in s2
    }
  }
}
)");
    EXPECT_EQ(test::warnings(r),
        (std::vector<std::string> {
            "sales and billing divide the same shop: it can be in one of them",
            "in desk already puts it in sales, which holds desk: leave out sales",
            "desk and billing divide the same shop: it can be in one of them",
            "ol is part of other, so loose is in it only when declared directly inside other: "
            "declare it there, or leave out ol",
            "top is at the top of the model, so t1 is in it only when declared at the top of "
            "the model: declare it there, or leave out top",
            "s2 is part of shop2, so inner is in it only when declared directly inside shop2: "
            "declare it there, or leave out s2" }))
        << testing::PrintToString(test::summary(r));
}

TEST(BpmnMembership, AManifestsOwnsNamesItsOwnKinds)
{
    auto issues
        = library::validate_manifest(*Json::parse(R"({"name":"x","version":"1.0.0","license":"MIT",
    "kinds":{"a":{"base":"rect","owns":["a"]},"b":{"base":"rect","owns":"a"},"c":{"base":"rect","owns":["nope"]}}})"));
    std::vector<std::string> messages;
    for (const auto& i : issues) {
        messages.push_back(i.message);
    }
    EXPECT_EQ(messages,
        (std::vector<std::string> { "owns must be a list of this library's kinds",
            "owns names \"nope\", which is not a kind of this library" }));
}

TEST(BpmnMembership, TheOrderExampleIsWrittenWithMembership)
{
    std::ifstream in(std::string(DIADRAW_CORPUS_DIR) + "/bpmn-01-order-process.draw");
    std::stringstream text;
    text << in.rdbuf();
    auto r = parse(text.str());
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(test::summary(r));
    EXPECT_EQ(groups(element(r.model, "shop.ship").member_of),
        (std::vector<std::string> { "shop.warehouse" }));
}

// ── Layout ───────────────────────────────────────────────────────────────────────────────────

TEST(BpmnMembership, ALanesMembersAreLaidOutInItsBand)
{
    auto r = parse(kShop);
    Geometry g = test::layout_with_libraries(r.model, "v");
    auto inside = [&](std::string_view member, std::string_view lane) {
        const Box* m = g.nodes.find(member);
        const Box* l = g.nodes.find(lane);
        if (!m || !l) {
            return false;
        }
        return m->y >= l->y && m->y + m->height <= l->y + l->height;
    };
    EXPECT_TRUE(inside("shop.charge", "shop.billing"));
    EXPECT_FALSE(inside("shop.take", "shop.billing"));
}

// ── BPMN export ──────────────────────────────────────────────────────────────────────────────

TEST(BpmnMembership, TheExportListsALanesFlowNodesAndAGroupsMembers)
{
    auto r = parse(kShop);
    ASSERT_TRUE(r.diagnostics.empty()) << testing::PrintToString(test::summary(r));
    Geometry g = test::layout_with_libraries(r.model, "v");
    std::string xml = io::export_bpmn(r.model, { io::BpmnPage { "v", g.nodes, g.edges } });
    // A lane lists the flow nodes in it and in its child lanes; a child lane set is its own.
    EXPECT_TRUE(test::contains(xml,
        "<bpmn:lane id=\"shop_sales\" name=\"Sales\"><bpmn:flowNodeRef>shop_take</bpmn:flowNodeRef>"
        "<bpmn:flowNodeRef>shop_call</bpmn:flowNodeRef><bpmn:childLaneSet"))
        << xml;
    EXPECT_TRUE(test::contains(
        xml, "<bpmn:lane id=\"shop_sales_desk\" name=\"Desk\"><bpmn:flowNodeRef>shop_take"))
        << xml;
    EXPECT_TRUE(test::contains(xml,
        "<bpmn:lane id=\"shop_billing\" "
        "name=\"Billing\"><bpmn:flowNodeRef>shop_charge</bpmn:flowNodeRef>"
        "<bpmn:flowNodeRef>shop_late</bpmn:flowNodeRef></bpmn:lane>"))
        << xml;
    // The group's category value, named by its members: a task and a sequence flow.
    EXPECT_TRUE(test::contains(xml, "<bpmn:categoryValue id=\"audited_value\" value=\"Audited\"/>"))
        << xml;
    EXPECT_TRUE(
        test::contains(xml, "<bpmn:group id=\"audited\" categoryValueRef=\"audited_value\""))
        << xml;
    EXPECT_EQ(count_of(xml, "<bpmn:categoryValueRef>audited_value</bpmn:categoryValueRef>"), 2u)
        << xml;
    EXPECT_TRUE(test::contains(xml, "<bpmn:sequenceFlow id=\"Flow_paid\"")) << xml;
}

// ── BPMN import ──────────────────────────────────────────────────────────────────────────────

TEST(BpmnMembership, TheImportPutsFlowNodesInTheirPoolAndInTheirLane)
{
    const char* xml
        = R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL" id="d">
  <bpmn:collaboration id="c"><bpmn:participant id="p" name="Shop" processRef="pr"/></bpmn:collaboration>
  <bpmn:category id="cat"><bpmn:categoryValue id="v1" value="Audited"/></bpmn:category>
  <bpmn:process id="pr">
    <bpmn:laneSet id="ls">
      <bpmn:lane id="sales" name="Sales">
        <bpmn:flowNodeRef>take</bpmn:flowNodeRef><bpmn:flowNodeRef>call</bpmn:flowNodeRef>
        <bpmn:childLaneSet id="cls">
          <bpmn:lane id="desk" name="Desk"><bpmn:flowNodeRef>take</bpmn:flowNodeRef></bpmn:lane>
        </bpmn:childLaneSet>
      </bpmn:lane>
      <bpmn:lane id="billing" name="Billing"><bpmn:flowNodeRef>charge</bpmn:flowNodeRef><bpmn:flowNodeRef>late</bpmn:flowNodeRef></bpmn:lane>
    </bpmn:laneSet>
    <bpmn:task id="take" name="Take order"/>
    <bpmn:task id="call" name="Call back"/>
    <bpmn:task id="charge" name="Charge"><bpmn:categoryValueRef>v1</bpmn:categoryValueRef></bpmn:task>
    <bpmn:boundaryEvent id="late" attachedToRef="charge"/>
    <bpmn:sequenceFlow id="f1" sourceRef="take" targetRef="call"/>
    <bpmn:sequenceFlow id="f2" sourceRef="call" targetRef="charge"><bpmn:categoryValueRef>v1</bpmn:categoryValueRef></bpmn:sequenceFlow>
    <bpmn:group id="g" categoryValueRef="v1"/>
  </bpmn:process>
</bpmn:definitions>)";
    auto imported = io::import_bpmn(xml);
    const Model& m = imported.model;
    ASSERT_TRUE(m.elements.find("p"));
    const ElementId pool = "p";
    for (const char* id : { "p.take", "p.call", "p.charge", "p.late" }) {
        ASSERT_TRUE(m.elements.find(id)) << id;
        EXPECT_EQ(element(m, id).parent, pool) << id;
    }
    // The innermost lane that lists it.
    EXPECT_EQ(
        groups(element(m, "p.take").member_of), (std::vector<std::string> { "p.sales.desk" }));
    EXPECT_EQ(groups(element(m, "p.call").member_of), (std::vector<std::string> { "p.sales" }));
    EXPECT_EQ(groups(element(m, "p.late").member_of), (std::vector<std::string> { "p.billing" }));
    EXPECT_EQ(element(m, "p.sales.desk").parent, "p.sales");
    // The group gathers the task and the flow that name its category value.
    ASSERT_TRUE(m.elements.find("p.g"));
    EXPECT_EQ(groups(element(m, "p.charge").member_of),
        (std::vector<std::string> { "p.billing", "p.g" }));
    const Relationship* f2 = nullptr;
    for (const Relationship& rel : m.relationships) {
        if (rel.source.element == "p.call" && rel.target.element == "p.charge") {
            f2 = &rel;
        }
    }
    ASSERT_TRUE(f2);
    EXPECT_EQ(groups(f2->member_of), (std::vector<std::string> { "p.g" }));
    // The export writes it back.
    std::string out = io::export_bpmn(m, io::fixed_pages(m));
    EXPECT_TRUE(test::contains(out, "<bpmn:flowNodeRef>take</bpmn:flowNodeRef>")) << out;
    // The task and the flow name the value the group shows.
    const auto at = out.find("<bpmn:group id=\"");
    ASSERT_NE(at, std::string::npos) << out;
    const auto ref = out.find("categoryValueRef=\"", at) + 18;
    const std::string value = out.substr(ref, out.find('"', ref) - ref);
    EXPECT_EQ(count_of(out, "<bpmn:categoryValueRef>" + value + "</bpmn:categoryValueRef>"), 2u)
        << out;
    auto again = io::import_bpmn(out);
    EXPECT_EQ(
        groups(element(again.model, "p.take").member_of), groups(element(m, "p.take").member_of));
}

TEST(BpmnMembership, TheExportListsOnlyWhatBpmnCanSay)
{
    auto r = parse(R"(use "bpmn@^1" as bpmn
model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales" {
      desk = bpmn:lane "Desk"
    }
    take = bpmn:task "Take order" in sales.desk sales
    sub = bpmn:subprocess "Pack" in sales {
      inner = bpmn:task "Wrap" in sales
    }
    box = rectangle "Box" {
      d = bpmn:task "D" in sales
    }
  }
  bank = bpmn:pool "Bank" {
    clerk = bpmn:lane "Clerk"
  }
  pay = bpmn:task "Pay" in bank.clerk
  note = bpmn:message "Order" in audited
  audited = bpmn:group "Audited"
}
view v {
  include **
}
)");
    std::string xml = io::export_bpmn(
        r.model, { io::BpmnPage { "v", test::layout_with_libraries(r.model, "v").nodes, { } } });
    // Listed once, though it is in the lane and in its child lane.
    EXPECT_EQ(count_of(xml, "<bpmn:flowNodeRef>shop_take</bpmn:flowNodeRef>"), 2u)
        << xml; // sales, desk
    // A lane of another pool does not list it; a message names no category value.
    EXPECT_FALSE(test::contains(xml, "<bpmn:flowNodeRef>pay</bpmn:flowNodeRef>")) << xml;
    EXPECT_FALSE(test::contains(xml, "<bpmn:categoryValueRef>")) << xml;
    // A sub-process's node, or one in a box, is not a node of the pool's process.
    EXPECT_EQ(count_of(xml, "<bpmn:flowNodeRef>shop_sub</bpmn:flowNodeRef>"), 1u) << xml;
    EXPECT_FALSE(test::contains(xml, "<bpmn:flowNodeRef>shop_sub_inner</bpmn:flowNodeRef>")) << xml;
    EXPECT_FALSE(test::contains(xml, "<bpmn:flowNodeRef>shop_box_d</bpmn:flowNodeRef>")) << xml;
}

TEST(BpmnMembership, AGroupTheProcessDoesNotListStillDeclaresItsValue)
{
    auto r = parse(R"(use "bpmn@^1" as bpmn
model {
  t = bpmn:task "T" {
    g = bpmn:group "G"
  }
  a = bpmn:task "A" in t.g
}
view v {
  include **
}
)");
    std::string xml = io::export_bpmn(
        r.model, { io::BpmnPage { "v", test::layout_with_libraries(r.model, "v").nodes, { } } });
    // The member names the value, so the value is declared, though the group itself is not written.
    EXPECT_TRUE(test::contains(xml, "<bpmn:categoryValueRef>t_g_value</bpmn:categoryValueRef>"))
        << xml;
    EXPECT_TRUE(test::contains(xml, "<bpmn:categoryValue id=\"t_g_value\"")) << xml;
}

TEST(BpmnMembership, DrawioPaintsALaneUnderItsMembers)
{
    auto r = parse(kShop);
    Geometry g = test::layout_with_libraries(r.model, "v");
    std::string xml = io::export_drawio(
        r.model, { io::DrawioPage { "v", g.nodes, g.edges, g.lanes } }, test::builtin_art(r.model));
    auto at = [&](const std::string& value) { return xml.find("value=\"" + value + "\""); };
    for (const char* v : { "Desk", "Take order", "Billing", "Charge card" }) {
        ASSERT_NE(at(v), std::string::npos) << v << xml;
    }
    EXPECT_LT(at("Desk"), at("Take order")) << xml;
    EXPECT_LT(at("Billing"), at("Charge card")) << xml;
}

TEST(BpmnMembership, DrawioOrdersAMembershipCycleAndALongChain)
{
    auto cycle = parse(R"(model {
  a = rectangle "A" in b
  b = rectangle "B" in a
  c = rectangle "C" in a
}
)");
    std::string xml = io::export_drawio(cycle.model, { placed(cycle.model) }, { });
    for (const char* v : { "A", "B", "C" }) {
        EXPECT_TRUE(test::contains(xml, std::string("value=\"") + v + "\"")) << xml;
    }

    // A chain of `in` far longer than any call stack holds: e0 in e1, e1 in e2, ...
    constexpr int n = 15000; // the recursive walk overflowed the stack at this length
    std::string src = "model {\n";
    for (int i = 0; i < n; ++i) {
        src += "  e" + std::to_string(i) + " = rectangle"
            + (i + 1 < n ? " in e" + std::to_string(i + 1) : "") + "\n";
    }
    src += "}\n";
    auto chain = parse(src);
    ASSERT_EQ(chain.model.elements.size(), std::size_t { n });
    xml = io::export_drawio(chain.model, { placed(chain.model) }, { });
    // The outermost group comes first, the innermost member last.
    EXPECT_LT(xml.find("id=\"e" + std::to_string(n - 1) + "\""), xml.find("id=\"e0\""))
        << xml.substr(0, 2000);
}

TEST(BpmnMembership, TheImportSkipsReferencesToNothing)
{
    auto imported = io::import_bpmn(
        R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL" id="d">
  <bpmn:process id="pr">
    <bpmn:laneSet id="ls"><bpmn:lane id="l" name="L"><bpmn:flowNodeRef>gone</bpmn:flowNodeRef><bpmn:flowNodeRef>t</bpmn:flowNodeRef></bpmn:lane></bpmn:laneSet>
    <bpmn:task id="t" name="T"><bpmn:categoryValueRef>nothing</bpmn:categoryValueRef></bpmn:task>
  </bpmn:process>
</bpmn:definitions>)");
    const Element& t = element(imported.model, "t");
    EXPECT_EQ(groups(t.member_of), (std::vector<std::string> { "l" }));
}

} // namespace bpmn_membership_test
