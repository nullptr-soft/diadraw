// The BPMN 2.0 XML importer and exporter: processes with diagram interchange, and the facts,
// attributes and lines that go both ways.

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>

#include "diadraw/diadraw.h"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/library/builtin.hpp"
#include "helpers.hpp"

namespace bpmn_test {

using namespace dd;
using namespace dd::io;

TEST(Bpmn, ImportsAProcessWithDiagramInterchange)
{
    const char* xml = R"(<?xml version="1.0"?>
<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL" xmlns:camunda="http://camunda.org/schema/1.0/bpmn" id="d">
  <bpmn:process id="p" isExecutable="true">
    <bpmn:startEvent id="s"><bpmn:timerEventDefinition id="t"><bpmn:timeDuration>PT5M</bpmn:timeDuration></bpmn:timerEventDefinition></bpmn:startEvent>
    <bpmn:userTask id="u" name="Review  order" camunda:assignee="me"/>
    <bpmn:sequenceFlow id="f" sourceRef="s" targetRef="u"/>
  </bpmn:process>
  <bpmndi:BPMNDiagram id="D" xmlns:bpmndi="http://www.omg.org/spec/BPMN/20100524/DI"><bpmndi:BPMNPlane bpmnElement="p">
    <bpmndi:BPMNShape bpmnElement="s"><dc:Bounds x="10" y="20" width="36" height="36"/></bpmndi:BPMNShape>
    <bpmndi:BPMNShape bpmnElement="u"><dc:Bounds x="100" y="0" width="100" height="80"/></bpmndi:BPMNShape>
    <bpmndi:BPMNEdge bpmnElement="f"><di:waypoint x="46" y="38"/><di:waypoint x="100" y="40"/></bpmndi:BPMNEdge>
  </bpmndi:BPMNPlane></bpmndi:BPMNDiagram>
</bpmn:definitions>)";
    ImportResult r = import_bpmn(xml);
    EXPECT_TRUE(r.report.dropped.empty());
    ASSERT_EQ(r.model.elements.size(), 2u);
    const Element& s = *r.model.elements.find("s");
    // The BPMN element is the kind, and its event definition the trigger fact.
    EXPECT_EQ(s.kind, "bpmn:start");
    EXPECT_FALSE(s.shape);
    EXPECT_EQ(s.facts, (Facts { { "trigger", { "timer" }, FactValueKind::Word } }));
    EXPECT_FALSE(s.properties.find("bpmn.type"));
    EXPECT_FALSE(s.properties.find("bpmn.eventDefinitions"));
    EXPECT_EQ(*s.properties.find("bpmn.definitionIds"), "t");
    EXPECT_EQ(*s.properties.find("bpmn.timer"), "timeDuration=PT5M");
    const Element& u = *r.model.elements.find("u");
    EXPECT_EQ(u.name, "Review order");
    EXPECT_EQ(u.kind, "bpmn:usertask");
    EXPECT_EQ(*u.properties.find("bpmn.attr.camunda:assignee"), "me");
    EXPECT_EQ(*u.properties.find("bpmn.xmlns.camunda"), "http://camunda.org/schema/1.0/bpmn");
    ASSERT_EQ(r.model.relationships.size(), 1u);
    const View& v = *r.model.views.find("p");
    EXPECT_EQ(v.layout.algorithm, "fixed");
    ASSERT_EQ(v.hints.size(), 3u);
    EXPECT_EQ(std::get<RouteHint>(v.hints[2]).exit, std::optional<Point>(Point { 1, 0.5 }));
}

TEST(Bpmn, RejectsOtherXml)
{
    ImportResult r = import_bpmn("<root/>");
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_EQ(r.report.dropped[0].construct, std::optional<std::string>("definitions"));
}

TEST(Bpmn, ExportsWhatItImportsFromFixedGeometry)
{
    const char* xml = R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL">
  <bpmn:process id="p">
    <bpmn:startEvent id="s"/><bpmn:exclusiveGateway id="g" default="f2"/><bpmn:endEvent id="e"/>
    <bpmn:sequenceFlow id="f1" sourceRef="s" targetRef="g"/>
    <bpmn:sequenceFlow id="f2" sourceRef="g" targetRef="e"/>
  </bpmn:process>
  <bpmndi:BPMNDiagram id="D"><bpmndi:BPMNPlane bpmnElement="p">
    <bpmndi:BPMNShape bpmnElement="s"><dc:Bounds x="0" y="0" width="36" height="36"/></bpmndi:BPMNShape>
    <bpmndi:BPMNShape bpmnElement="g"><dc:Bounds x="100" y="0" width="50" height="50"/></bpmndi:BPMNShape>
    <bpmndi:BPMNShape bpmnElement="e"><dc:Bounds x="200" y="0" width="36" height="36"/></bpmndi:BPMNShape>
    <bpmndi:BPMNEdge bpmnElement="f1"><di:waypoint x="36" y="18"/><di:waypoint x="100" y="25"/></bpmndi:BPMNEdge>
  </bpmndi:BPMNPlane></bpmndi:BPMNDiagram>
</bpmn:definitions>)";
    ImportResult first = import_bpmn(xml);
    std::vector<BpmnPage> pages = fixed_pages(first.model);
    ASSERT_EQ(pages.size(), 1u);
    EXPECT_EQ(pages[0].nodes.size(), 3u);
    EXPECT_EQ(pages[0].edges.size(), 1u);
    std::string out = export_bpmn(first.model, pages);
    EXPECT_NE(out.find("<bpmn:exclusiveGateway id=\"g\" default=\"f2\">"), std::string::npos);
    EXPECT_NE(out.find(std::string("exporterVersion=\"") + dd_version() + "\""), std::string::npos);
    EXPECT_NE(
        out.find("<dc:Bounds x=\"100\" y=\"0\" width=\"50\" height=\"50\"/>"), std::string::npos);
    ImportResult second = import_bpmn(out);
    EXPECT_TRUE(second.report.dropped.empty());
    EXPECT_EQ(second.model.elements.size(), 3u);
    EXPECT_EQ(second.model.relationships.size(), 2u);
}

// A boundary event sits `on` its activity, and goes back out as its attachedToRef.
TEST(Bpmn, ABoundaryEventIsOnItsActivity)
{
    const char* xml = R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL">
  <bpmn:process id="p">
    <bpmn:task id="ship" name="Ship"/>
    <bpmn:boundaryEvent id="late" attachedToRef="ship"><bpmn:timerEventDefinition/></bpmn:boundaryEvent>
  </bpmn:process>
  <bpmndi:BPMNDiagram id="D"><bpmndi:BPMNPlane bpmnElement="p">
    <bpmndi:BPMNShape bpmnElement="ship"><dc:Bounds x="0" y="0" width="100" height="80"/></bpmndi:BPMNShape>
    <bpmndi:BPMNShape bpmnElement="late"><dc:Bounds x="60" y="62" width="36" height="36"/></bpmndi:BPMNShape>
  </bpmndi:BPMNPlane></bpmndi:BPMNDiagram>
</bpmn:definitions>)";
    ImportResult first = import_bpmn(xml);
    EXPECT_TRUE(first.report.dropped.empty());
    const Element* late = first.model.elements.find("late");
    ASSERT_TRUE(late);
    EXPECT_EQ(late->on, std::optional<ElementId>("ship"));
    EXPECT_FALSE(late->properties.find("bpmn.attachedToRef"));
    EXPECT_FALSE(late->properties.find("bpmn.attr.attachedToRef"));
    std::string out = export_bpmn(first.model, fixed_pages(first.model));
    EXPECT_NE(out.find("<bpmn:boundaryEvent id=\"late\" attachedToRef=\"ship\""), std::string::npos)
        << out;
    auto at = out.find("attachedToRef");
    EXPECT_EQ(out.find("attachedToRef", at + 1), std::string::npos) << out; // once
    ImportResult second = import_bpmn(out);
    const Element* again = second.model.elements.find("late");
    ASSERT_TRUE(again);
    EXPECT_EQ(again->on, std::optional<ElementId>("ship"));
}

namespace {
    /// A property's value, or nothing.
    std::optional<std::string> prop_value(const Properties& props, std::string_view key)
    {
        const std::string* v = props.find(key);
        return v ? std::optional<std::string>(*v) : std::nullopt;
    }
} // namespace

// What BPMN states as markers and attributes comes in as facts and goes back out the same.
TEST(Bpmn, ReadsAndWritesFacts)
{
    const char* xml = R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL">
  <bpmn:message id="msg" name="Order"/>
  <bpmn:globalUserTask id="gut"/>
  <bpmn:collaboration id="c">
    <bpmn:participant id="shop" processRef="p"/>
    <bpmn:participant id="buyer"><bpmn:participantMultiplicity minimum="2" maximum="2"/></bpmn:participant>
    <bpmn:messageFlow id="mf" sourceRef="buyer" targetRef="start" messageRef="msg"/>
  </bpmn:collaboration>
  <bpmn:process id="p">
    <bpmn:startEvent id="start" isInterrupting="false"><bpmn:messageEventDefinition id="md"/><bpmn:signalEventDefinition/></bpmn:startEvent>
    <bpmn:userTask id="review" isForCompensation="true"><bpmn:multiInstanceLoopCharacteristics isSequential="true"/></bpmn:userTask>
    <bpmn:callActivity id="call" calledElement="gut"/>
    <bpmn:boundaryEvent id="late" attachedToRef="review" cancelActivity="false"><bpmn:timerEventDefinition/></bpmn:boundaryEvent>
    <bpmn:exclusiveGateway id="ok" default="no"/>
    <bpmn:eventBasedGateway id="wait" instantiate="true" eventGatewayType="Parallel"/>
    <bpmn:subProcess id="sub" triggeredByEvent="true"/>
    <bpmn:endEvent id="done"/>
    <bpmn:dataObjectReference id="dor" dataObjectRef="do"><bpmn:dataState name="approved"/></bpmn:dataObjectReference>
    <bpmn:dataObject id="do" isCollection="true"/>
    <bpmn:textAnnotation id="note"><bpmn:text>Note</bpmn:text></bpmn:textAnnotation>
    <bpmn:association id="as" sourceRef="note" targetRef="review" associationDirection="One"/>
    <bpmn:sequenceFlow id="f1" sourceRef="start" targetRef="review"/>
    <bpmn:sequenceFlow id="f2" sourceRef="review" targetRef="ok"/>
    <bpmn:sequenceFlow id="yes" sourceRef="ok" targetRef="done"><bpmn:conditionExpression>approved</bpmn:conditionExpression></bpmn:sequenceFlow>
    <bpmn:sequenceFlow id="no" sourceRef="ok" targetRef="call"/>
  </bpmn:process>
  <bpmndi:BPMNDiagram id="D"><bpmndi:BPMNPlane bpmnElement="c">
    <bpmndi:BPMNShape bpmnElement="msg"><dc:Bounds x="0" y="0" width="30" height="20"/></bpmndi:BPMNShape>
    <bpmndi:BPMNShape bpmnElement="ok" isMarkerVisible="false"><dc:Bounds x="0" y="0" width="50" height="50"/></bpmndi:BPMNShape>
  </bpmndi:BPMNPlane></bpmndi:BPMNDiagram>
</bpmn:definitions>)";
    ImportResult first = import_bpmn(xml);
    auto word = [](std::string name, std::string value) {
        return Fact { std::move(name), { std::move(value) } };
    };
    // Elements by their BPMN id (the ones in the shop's pool are nested in it).
    auto by_bpmn_id = [](const Model& m, std::string_view id) -> const Element* {
        for (const auto& e : m.elements) {
            if (const std::string* b = e.properties.find("bpmn.id"); b && *b == id) {
                return &e;
            }
        }
        return nullptr;
    };
    for (const char* id : { "start", "review", "call", "late", "ok", "wait", "sub", "done", "dor",
             "buyer", "note" }) {
        ASSERT_TRUE(by_bpmn_id(first.model, id)) << id;
    }
    auto element
        = [&](std::string_view id) -> const Element& { return *by_bpmn_id(first.model, id); };
    EXPECT_EQ(element("start").kind, "bpmn:start");
    EXPECT_EQ(element("start").facts,
        (Facts { word("trigger", "multiple"), word("interrupting", "false") }));
    EXPECT_EQ(prop_value(element("start").properties, "bpmn.triggers"),
        std::optional<std::string>("message,signal"));
    EXPECT_EQ(prop_value(element("start").properties, "bpmn.definitionIds"),
        std::optional<std::string>("md,"));
    EXPECT_FALSE(element("start").properties.find("bpmn.isInterrupting"));
    EXPECT_EQ(element("review").kind, "bpmn:usertask");
    EXPECT_EQ(element("review").facts,
        (Facts { word("loop", "sequential"), word("compensation", "true") }));
    EXPECT_FALSE(element("review").properties.find("bpmn.isForCompensation"));
    EXPECT_EQ(element("call").facts, (Facts { word("calls", "usertask") }));
    EXPECT_EQ(element("late").kind, "bpmn:boundary");
    EXPECT_EQ(
        element("late").facts, (Facts { word("trigger", "timer"), word("interrupting", "false") }));
    EXPECT_EQ(element("ok").kind, "bpmn:exclusive");
    EXPECT_EQ(
        element("wait").facts, (Facts { word("instantiate", "true"), word("parallel", "true") }));
    EXPECT_EQ(element("sub").kind, "bpmn:eventsubprocess");
    EXPECT_FALSE(element("sub").properties.find("bpmn.triggeredByEvent"));
    EXPECT_TRUE(element("done").facts.empty());
    EXPECT_EQ(element("dor").kind, "bpmn:dataobject");
    EXPECT_EQ(element("dor").facts,
        (Facts {
            word("collection", "true"), Fact { "state", { "approved" }, FactValueKind::Text } }));
    EXPECT_EQ(element("buyer").kind, "bpmn:pool");
    EXPECT_EQ(element("buyer").facts, (Facts { word("multiple", "true") }));
    EXPECT_EQ(element("note").kind, "bpmn:annotation");
    std::map<std::string, const Relationship*, std::less<>> rels;
    for (const auto& r : first.model.relationships) {
        if (const std::string* id = r.properties.find("bpmn.id")) {
            rels[*id] = &r;
        }
    }
    for (const char* id : { "yes", "no", "as", "mf" }) {
        ASSERT_TRUE(rels.count(id)) << id;
    }
    EXPECT_EQ(rels["yes"]->kind, std::nullopt);
    EXPECT_EQ(
        rels["yes"]->facts, (Facts { Fact { "condition", { "approved" }, FactValueKind::Text } }));
    EXPECT_FALSE(rels["yes"]->properties.find("bpmn.condition"));
    EXPECT_EQ(rels["no"]->facts, (Facts { word("default", "true") }));
    EXPECT_FALSE(rels["no"]->properties.find("bpmn.isDefault"));
    EXPECT_EQ(rels["as"]->kind, std::optional<std::string>("bpmn:association"));
    EXPECT_EQ(rels["as"]->facts, (Facts { word("towards", "target") }));
    EXPECT_EQ(rels["mf"]->kind, std::optional<std::string>("bpmn:messageflow"));
    EXPECT_EQ(rels["mf"]->facts, (Facts { Fact { "message", { "msg" }, FactValueKind::Element } }));
    EXPECT_FALSE(rels["mf"]->properties.find("bpmn.messageRef"));
    EXPECT_FALSE(element("ok").properties.find("bpmn.default"));
    // The printed document reads back with no diagnostic: no property the kinds and facts replaced,
    // and every fact and value one the bpmn library declares.
    {
        const std::string printed = dsl::print(first.model);
        auto back = dsl::parse(printed);
        for (const auto& d : back.diagnostics) {
            ADD_FAILURE() << d.message << "\n" << printed;
        }
        EXPECT_EQ(dsl::print(back.model), printed);
    }

    const std::string out = export_bpmn(first.model, fixed_pages(first.model));
    for (const char* expected : { "<bpmn:startEvent id=\"start\" isInterrupting=\"false\">",
             "<bpmn:messageEventDefinition id=\"md\"/><bpmn:signalEventDefinition "
             "id=\"start_signalEventDefinition\"/>",
             "<bpmn:userTask id=\"review\" isForCompensation=\"true\">",
             "<bpmn:multiInstanceLoopCharacteristics isSequential=\"true\"/>",
             "<bpmn:callActivity id=\"call\" calledElement=\"gut\">",
             "<bpmn:globalUserTask id=\"gut\"/>",
             // DI's isMarkerVisible="false" came in as the gateway's style `gatewayMarker false`.
             "bpmnElement=\"ok\" isMarkerVisible=\"false\"",
             "<bpmn:boundaryEvent id=\"late\" attachedToRef=\"review\" cancelActivity=\"false\">",
             "<bpmn:timerEventDefinition id=\"late_timerEventDefinition\"/>",
             "<bpmn:exclusiveGateway id=\"ok\" default=\"no\">",
             "<bpmn:eventBasedGateway id=\"wait\" instantiate=\"true\" "
             "eventGatewayType=\"Parallel\">",
             "<bpmn:subProcess id=\"sub\" triggeredByEvent=\"true\">",
             "<bpmn:dataObject id=\"do\" isCollection=\"true\"/>",
             "<bpmn:dataState name=\"approved\"/>",
             "<bpmn:association id=\"as\" sourceRef=\"note\" targetRef=\"review\" "
             "associationDirection=\"One\">",
             "<bpmn:conditionExpression "
             "xsi:type=\"bpmn:tFormalExpression\">approved</bpmn:conditionExpression>",
             "<bpmn:messageFlow id=\"mf\" sourceRef=\"buyer\" targetRef=\"start\" "
             "messageRef=\"msg\">",
             "<bpmn:participantMultiplicity minimum=\"2\" maximum=\"2\"/>" }) {
        EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
    }

    // Read back, the facts are the same.
    ImportResult second = import_bpmn(out);
    for (const auto& e : first.model.elements) {
        const std::string* bpmn_id = e.properties.find("bpmn.id");
        ASSERT_TRUE(bpmn_id) << e.id;
        const Element* again = by_bpmn_id(second.model, *bpmn_id);
        ASSERT_TRUE(again) << e.id;
        EXPECT_EQ(again->kind, e.kind) << e.id;
        EXPECT_EQ(again->facts, e.facts) << e.id;
    }
}

// A diagram drawn in DiaDraw states facts without any bpmn.* property; the export reads them alone.
TEST(Bpmn, WritesFactsOfADiagramDrawnInDiaDraw)
{
    Model m;
    auto add = [&](std::string id, std::string kind, Facts facts = { }) {
        Element e;
        e.id = id;
        e.kind = std::move(kind);
        e.facts = std::move(facts);
        m.elements.set(std::move(id), std::move(e));
    };
    add("s", "bpmn:start", { Fact { "trigger", { "parallelmultiple" } } });
    add("c", "bpmn:callactivity", { Fact { "calls", { "scripttask" } } });
    add("buyer", "bpmn:pool");
    add("seller", "bpmn:pool");
    add("ct", "bpmn:choreographytask",
        { Fact { "party", { "buyer", "seller" }, FactValueKind::Element },
            Fact { "initiator", { "buyer" }, FactValueKind::Element },
            Fact { "loop", { "standard" } } });
    const std::string out = export_bpmn(m, { });
    for (const char* expected : { "<bpmn:startEvent id=\"s\" parallelMultiple=\"true\">",
             "<bpmn:messageEventDefinition "
             "id=\"s_messageEventDefinition\"/><bpmn:signalEventDefinition",
             "<bpmn:globalScriptTask id=\"c_called\"/>", "calledElement=\"c_called\"",
             "loopType=\"Standard\" initiatingParticipantRef=\"buyer\"",
             "<bpmn:participantRef>buyer</bpmn:participantRef><bpmn:participantRef>seller</"
             "bpmn:participantRef>" }) {
        EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
    }
}

// What the kinds and facts cannot hold is reported or kept, never lost without a word, and an
// attribute is written once whatever a document's properties say.
TEST(Bpmn, KeepsOrReportsWhatFactsDoNotHold)
{
    const char* xml = R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL">
  <bpmn:collaboration id="c">
    <bpmn:participant id="buyer"><bpmn:participantMultiplicity minimum="0" maximum="10"/></bpmn:participant>
  </bpmn:collaboration>
  <bpmn:choreography id="ch">
    <bpmn:choreographyTask id="ct" initiatingParticipantRef="nobody"><bpmn:participantRef>buyer</bpmn:participantRef></bpmn:choreographyTask>
  </bpmn:choreography>
  <bpmn:process id="p">
    <bpmn:adHocSubProcess id="ah" triggeredByEvent="true"/>
    <bpmn:implicitThrowEvent id="it"/>
    <bpmn:textAnnotation id="n"><bpmn:text>Note</bpmn:text></bpmn:textAnnotation>
    <bpmn:task id="t"/>
    <bpmn:association id="as" sourceRef="n" targetRef="t" associationDirection="Both"/>
  </bpmn:process>
</bpmn:definitions>)";
    ImportResult r = import_bpmn(xml);
    auto dropped = [&](std::string_view construct) {
        for (const auto& d : r.report.dropped) {
            if (d.construct == construct) {
                return true;
            }
        }
        return false;
    };
    EXPECT_TRUE(dropped("initiatingParticipantRef"))
        << testing::PrintToString(r.report.dropped.size());
    const Element* it = nullptr;
    const Element* buyer = nullptr;
    for (const auto& e : r.model.elements) {
        if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("it")) {
            it = &e;
        }
        if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("buyer")) {
            buyer = &e;
        }
    }
    ASSERT_TRUE(it && buyer);
    // The kind stands for two types; which one it was is kept for the exporter.
    EXPECT_EQ(it->kind, "bpmn:throw");
    EXPECT_EQ(prop_value(it->properties, "bpmn.element"),
        std::optional<std::string>("implicitThrowEvent"));
    EXPECT_EQ(
        prop_value(buyer->properties, "bpmn.multiplicity"), std::optional<std::string>("0..10"));
    const std::string out = export_bpmn(r.model, { });
    for (const char* expected :
        { "<bpmn:implicitThrowEvent id=\"it\"", "associationDirection=\"Both\"",
            "<bpmn:participantMultiplicity minimum=\"0\" maximum=\"10\"/>" }) {
        EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
    }
}

// An attribute whose old key is retired, on a type no fact holds it for, is kept as written:
// the imported document has no errors, and the export writes the attribute back once.
TEST(Bpmn, AnImportHasNoRetiredKeys)
{
    const char* xml = R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL">
  <bpmn:collaboration id="c">
    <bpmn:participant id="shop" processRef="p"/>
    <bpmn:participant id="buyer"><bpmn:participantMultiplicity/></bpmn:participant>
  </bpmn:collaboration>
  <bpmn:process id="p">
    <bpmn:receiveTask id="rt" instantiate="true"/>
    <bpmn:adHocSubProcess id="ah" triggeredByEvent="true"/>
    <bpmn:transaction id="tx" triggeredByEvent="false"/>
    <bpmn:exclusiveGateway id="g" isForCompensation="true"/>
    <bpmn:task id="t" isForCompensation="false"/>
    <bpmn:intermediateThrowEvent id="e" parallelMultiple="false"/>
    <bpmn:sequenceFlow id="f" sourceRef="t" targetRef="e" isImmediate="true"/>
    <bpmn:group id="gr" categoryValueRef="cv"/>
    <bpmn:task id="x" isExecutable="true"/>
    <bpmn:intermediateCatchEvent id="ce" messageRef="M1">
      <bpmn:messageEventDefinition messageRef="M2"/>
    </bpmn:intermediateCatchEvent>
  </bpmn:process>
</bpmn:definitions>)";
    ImportResult r = import_bpmn(xml);
    for (const auto& e : r.model.elements) {
        for (const auto& [k, v] : e.properties) {
            if (k.starts_with("bpmn.") && !k.starts_with("bpmn.attr.")) {
                EXPECT_FALSE(library::is_bpmn_retired_property(std::string_view(k).substr(5)))
                    << e.id << " " << k;
            }
        }
    }
    const std::string printed = dsl::print(r.model);
    SCOPED_TRACE(printed);
    auto back = dsl::parse(printed);
    for (const auto& d : back.diagnostics) {
        ADD_FAILURE() << d.message;
    }
    const Element* rt = back.model.elements.find("shop.rt");
    ASSERT_TRUE(rt);
    EXPECT_TRUE(find_fact(rt->facts, "instantiate"));
    const std::string out = export_bpmn(back.model, { });
    for (const char* expected : { "<bpmn:receiveTask id=\"rt\" instantiate=\"true\"",
             "<bpmn:adHocSubProcess id=\"ah\" triggeredByEvent=\"true\"",
             "<bpmn:transaction id=\"tx\" triggeredByEvent=\"false\"", "isForCompensation=\"true\"",
             "<bpmn:participantMultiplicity/>",
             // What the export reads for something else is kept as written: a task's isExecutable,
             // an event's own messageRef beside its definition's.
             "<bpmn:task id=\"x\" isExecutable=\"true\"",
             "<bpmn:intermediateCatchEvent id=\"ce\" messageRef=\"M1\"",
             "<bpmn:messageEventDefinition id=\"ce_messageEventDefinition\" messageRef=\"M2\"" }) {
        EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
    }
    auto count = [&](std::string_view what) {
        std::size_t n = 0;
        for (auto at = out.find(what); at != std::string::npos; at = out.find(what, at + 1)) {
            ++n;
        }
        return n;
    };
    EXPECT_EQ(count("instantiate="), 1u) << out;
    EXPECT_EQ(count("triggeredByEvent="), 2u) << out;
}

// An attribute a type does not take for a fact is kept as written, reads back with no
// diagnostic, and goes back out; on a kind from no library it goes back out too.
TEST(Bpmn, KeepsAttributesNoFactOfTheTypeSays)
{
    const char* xml = R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL">
  <bpmn:process id="p">
    <bpmn:startEvent id="s" cancelActivity="false"/>
    <bpmn:userTask id="u" loopType="Standard"/>
    <bpmn:boundaryEvent id="b" attachedToRef="u" isInterrupting="false"/>
    <bpmn:dataObject id="do"/>
    <bpmn:dataObjectReference id="dor" dataObjectRef="do" isCollection="true"/>
    <bpmn:sendTask id="st" messageRef="Msg1"/>
    <bpmn:task id="t" calledElement="Other"/>
  </bpmn:process>
</bpmn:definitions>)";
    ImportResult r = import_bpmn(xml);
    const std::string printed = dsl::print(r.model);
    SCOPED_TRACE(printed);
    auto back = dsl::parse(printed);
    for (const auto& d : back.diagnostics) {
        ADD_FAILURE() << d.message;
    }
    const std::string out = export_bpmn(back.model, { });
    for (const char* expected : { "<bpmn:startEvent id=\"s\" cancelActivity=\"false\"",
             "loopType=\"Standard\"", "isInterrupting=\"false\"", "isCollection=\"true\"",
             // A ref the export reads on other types only is the attribute here.
             "<bpmn:sendTask id=\"st\" messageRef=\"Msg1\"",
             "<bpmn:task id=\"t\" calledElement=\"Other\"" }) {
        EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
    }

    Model m;
    Element plain;
    plain.id = "t";
    plain.kind = "process";
    plain.properties.set("bpmn.attr.isForCompensation", "true");
    m.elements.set("t", std::move(plain));
    Element task;
    task.id = "u";
    task.kind = "bpmn:task";
    m.elements.set("u", std::move(task));
    Element data;
    data.id = "d";
    data.kind = "bpmn:dataobject";
    m.elements.set("d", std::move(data));
    Relationship input;
    input.id = "in";
    input.kind = "bpmn:dataassociation";
    input.source.element = "d";
    input.target.element = "u";
    input.properties.set("bpmn.attr.vendor", "v");
    m.relationships.set("in", std::move(input));
    const std::string out2 = export_bpmn(m, { });
    EXPECT_NE(out2.find("<bpmn:task id=\"t\" isForCompensation=\"true\">"), std::string::npos)
        << out2;
    // A data association keeps its attributes too.
    EXPECT_NE(out2.find("vendor=\"v\"><bpmn:sourceRef>d</bpmn:sourceRef>"), std::string::npos)
        << out2;

    // No attribute twice, whichever keys say it; a group's categoryValueRef is the export's own.
    Model twice;
    Element send;
    send.id = "s";
    send.kind = "bpmn:sendtask";
    send.properties.set("bpmn.messageRef", "M1");
    send.properties.set("bpmn.attr.messageRef", "M2");
    twice.elements.set("s", std::move(send));
    Element group;
    group.id = "g";
    group.kind = "group";
    group.properties.set("bpmn.attr.categoryValueRef", "CV1");
    twice.elements.set("g", std::move(group));
    const std::string out3 = export_bpmn(twice, { });
    EXPECT_NE(out3.find("<bpmn:sendTask id=\"s\" messageRef=\"M1\">"), std::string::npos) << out3;
    EXPECT_EQ(out3.find("CV1"), std::string::npos) << out3;

    // From a model lowering did not check: of both spellings `bpmn.<name>` wins, and what the
    // export writes from the item is never a property.
    Model unchecked;
    Element loose;
    loose.id = "t";
    loose.kind = "bpmn:task";
    loose.properties.set("bpmn.attr.implementation", "A");
    loose.properties.set("bpmn.implementation", "B");
    loose.properties.set("bpmn.name", "N");
    unchecked.elements.set("t", std::move(loose));
    const std::string out4 = export_bpmn(unchecked, { });
    EXPECT_NE(out4.find("<bpmn:task id=\"t\" implementation=\"B\">"), std::string::npos) << out4;
}

// The sample BPMN documents export each element as its BPMN type with what its facts say, and
// come back from the export as the same kinds and facts.
TEST(Bpmn, TheSampleDocumentsExportAndImportTheirKindsAndFacts)
{
    struct Sample {
        const char* file;
        std::vector<std::string_view> expected;
    };
    const Sample samples[] = {
        { "bpmn-01-order-process.draw",
            { "<bpmn:laneSet", "<bpmn:startEvent", "<bpmn:messageEventDefinition", "<bpmn:userTask",
                "<bpmn:exclusiveGateway", " default=\"", "<bpmn:conditionExpression",
                "order is valid", "<bpmn:sendTask", "<bpmn:parallelGateway", "<bpmn:manualTask",
                "<bpmn:serviceTask", "<bpmn:task ", "<bpmn:boundaryEvent",
                "attachedToRef=", "<bpmn:timerEventDefinition", "<bpmn:endEvent",
                "<bpmn:dataOutput", "<bpmn:dataOutputAssociation" } },
        { "bpmn-02-claim-collaboration.draw",
            { "<bpmn:collaboration", "<bpmn:participant", "<bpmn:messageFlow",
                "<bpmn:eventBasedGateway", "<bpmn:intermediateCatchEvent",
                "<bpmn:timerEventDefinition", "<bpmn:escalationEventDefinition",
                "<bpmn:businessRuleTask", "<bpmn:dataStoreReference", "<bpmn:dataInputAssociation",
                "<bpmn:textAnnotation", "<bpmn:association", " default=\"",
                "the policy covers it" } },
    };
    // Each element's and line's kind with its facts, element facts by how many they name.
    auto summary = [](const Model& m) {
        std::vector<std::string> out;
        auto facts_text = [](const Facts& written) {
            std::string s;
            for (const auto& f : written) {
                s += " " + f.name + "=";
                if (f.value_kind == FactValueKind::Element) {
                    s += std::to_string(f.values.size());
                } else {
                    for (const auto& v : f.values) {
                        s += v + ";";
                    }
                }
            }
            return s;
        };
        for (const auto& e : m.elements) {
            out.push_back(e.kind + facts_text(e.facts));
        }
        for (const auto& r : m.relationships) {
            out.push_back((r.kind ? *r.kind : std::string("->")) + facts_text(r.facts));
        }
        std::sort(out.begin(), out.end());
        return out;
    };
    for (const auto& sample : samples) {
        SCOPED_TRACE(sample.file);
        std::ifstream in(std::filesystem::path(DIADRAW_CORPUS_DIR) / sample.file, std::ios::binary);
        ASSERT_TRUE(in) << sample.file;
        std::ostringstream text;
        text << in.rdbuf();
        auto r = dsl::parse(text.str());
        for (const auto& d : r.diagnostics) {
            ADD_FAILURE() << d.message;
        }
        const std::string out = export_bpmn(r.model, fixed_pages(r.model));
        for (std::string_view expected : sample.expected) {
            EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
        }
        ImportResult back = import_bpmn(out);
        EXPECT_TRUE(back.report.dropped.empty())
            << testing::PrintToString(back.report.dropped.size());
        EXPECT_EQ(summary(back.model), summary(r.model)) << out;
    }
}

TEST(Bpmn, WritesEachAttributeOnceAndEachGlobalTaskOnce)
{
    Model m;
    auto add = [&](std::string id, std::string kind, Facts facts = { }, Properties props = { }) {
        Element e;
        e.id = id;
        e.kind = std::move(kind);
        e.facts = std::move(facts);
        e.properties = std::move(props);
        m.elements.set(std::move(id), std::move(e));
    };
    add("t", "bpmn:task", { Fact { "compensation", { "true" } } },
        { { "bpmn.isForCompensation", "true" } });
    add("b", "bpmn:boundary",
        { Fact { "trigger", { "timer" } }, Fact { "interrupting", { "false" } } },
        { { "bpmn.cancelActivity", "false" } });
    // Two call activities call the same global task; a third names an id another element has.
    add("c1", "bpmn:callactivity", { Fact { "calls", { "usertask" } } },
        { { "bpmn.calledElement", "gut" } });
    add("c2", "bpmn:callactivity", { Fact { "calls", { "usertask" } } },
        { { "bpmn.calledElement", "gut" } });
    add("c3", "bpmn:callactivity", { Fact { "calls", { "manualtask" } } },
        { { "bpmn.calledElement", "t" } });
    const std::string out = export_bpmn(m, { });
    auto count = [&](std::string_view what) {
        std::size_t n = 0;
        for (auto at = out.find(what); at != std::string::npos; at = out.find(what, at + 1)) {
            ++n;
        }
        return n;
    };
    EXPECT_EQ(count("isForCompensation="), 1u) << out;
    EXPECT_EQ(count("cancelActivity="), 1u) << out;
    EXPECT_EQ(count("<bpmn:globalUserTask id=\"gut\"/>"), 1u) << out;
    EXPECT_EQ(count("calledElement=\"gut\""), 2u) << out;
    EXPECT_EQ(count("<bpmn:globalManualTask id=\"c3_called\"/>"), 1u) << out;
    EXPECT_EQ(count("id=\"t\""), 1u) << out;
}

// A kept attribute goes back out once: not when a fact of the kind says it (lowering reports it)
// or the export wrote it itself; a gateway has no loop or compensation, whatever its facts say.
TEST(Bpmn, WritesAKeptAttributeOnceAndOnlyActivitiesFacts)
{
    Model m;
    auto add = [&](std::string id, std::string kind, Facts facts, Properties props,
                   std::string name = "") {
        Element e;
        e.id = id;
        e.name = std::move(name);
        e.kind = std::move(kind);
        e.facts = std::move(facts);
        e.properties = std::move(props);
        m.elements.set(std::move(id), std::move(e));
    };
    add("u", "bpmn:usertask", { }, { { "bpmn.attr.isForCompensation", "true" } });
    add("v", "bpmn:usertask", { Fact { "compensation", { "true" } } },
        { { "bpmn.attr.isForCompensation", "false" } });
    add("g", "bpmn:exclusive",
        { Fact { "compensation", { "true" } }, Fact { "loop", { "standard" } } },
        { { "bpmn.attr.isForCompensation", "true" }, { "bpmn.attr.name", "N" },
            { "bpmn.attr.id", "q" } },
        "G");
    add("a", "bpmn:adhocsubprocess", { }, { { "bpmn.attr.triggeredByEvent", "true" } });
    Relationship r;
    r.id = "f";
    r.source.element = "g";
    r.target.element = "u";
    r.properties.set("bpmn.attr.sourceRef", "zz");
    m.relationships.set("f", std::move(r));
    const std::string out = export_bpmn(m, { });
    for (const char* expected :
        { "<bpmn:userTask id=\"u\">", "<bpmn:userTask id=\"v\" isForCompensation=\"true\">",
            "<bpmn:exclusiveGateway id=\"g\" name=\"G\" isForCompensation=\"true\">",
            "<bpmn:adHocSubProcess id=\"a\" triggeredByEvent=\"true\">",
            "sourceRef=\"g\" targetRef=\"u\">" }) {
        EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
    }
    EXPECT_EQ(out.find("LoopCharacteristics"), std::string::npos) << out;
    EXPECT_EQ(out.find("zz"), std::string::npos) << out;
}

// A style block that hides an exclusive gateway's X is read by the export.
TEST(Bpmn, AGatewaysMarkerComesFromItsStyle)
{
    Model m;
    Element g;
    g.id = "g";
    g.kind = "bpmn:exclusive";
    m.elements.set("g", g);
    StyleRule rule;
    rule.target = StyleTarget::Elements;
    rule.kind = "g";
    rule.style.set("gatewayMarker", "0");
    m.styles.push_back(rule);
    BpmnPage page;
    page.view = "v";
    page.nodes.set("g", Box { 0, 0, 50, 50 });
    const std::string out = export_bpmn(m, { page });
    EXPECT_NE(out.find("bpmnElement=\"g\" isMarkerVisible=\"false\""), std::string::npos) << out;
}

// An association drawn to a flow is a line on that line: the flow is named, the association
// ends on it, the file reads back with no diagnostic, and the export writes the flow's id as the
// association's end, with an edge to the middle of the flow.
TEST(Bpmn, AnAssociationToAFlowEndsOnTheFlow)
{
    const char* xml = R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL">
  <bpmn:process id="p">
    <bpmn:textAnnotation id="n1"><bpmn:text>Before the flow</bpmn:text></bpmn:textAnnotation>
    <bpmn:association id="a1" sourceRef="n1" targetRef="f" associationDirection="One"/>
    <bpmn:startEvent id="s"/><bpmn:endEvent id="e"/>
    <bpmn:sequenceFlow id="f" name="go" sourceRef="s" targetRef="e"/>
    <bpmn:textAnnotation id="n2"><bpmn:text>After it</bpmn:text></bpmn:textAnnotation>
    <bpmn:association id="a2" sourceRef="f" targetRef="n2"/>
  </bpmn:process>
  <bpmndi:BPMNDiagram id="D"><bpmndi:BPMNPlane bpmnElement="p">
    <bpmndi:BPMNShape bpmnElement="s"><dc:Bounds x="0" y="0" width="36" height="36"/></bpmndi:BPMNShape>
    <bpmndi:BPMNShape bpmnElement="e"><dc:Bounds x="200" y="0" width="36" height="36"/></bpmndi:BPMNShape>
    <bpmndi:BPMNShape bpmnElement="n1"><dc:Bounds x="80" y="100" width="100" height="30"/></bpmndi:BPMNShape>
    <bpmndi:BPMNShape bpmnElement="n2"><dc:Bounds x="80" y="-100" width="100" height="30"/></bpmndi:BPMNShape>
    <bpmndi:BPMNEdge bpmnElement="f"><di:waypoint x="36" y="18"/><di:waypoint x="200" y="18"/></bpmndi:BPMNEdge>
    <bpmndi:BPMNEdge bpmnElement="a1"><di:waypoint x="130" y="100"/><di:waypoint x="118" y="18"/></bpmndi:BPMNEdge>
  </bpmndi:BPMNPlane></bpmndi:BPMNDiagram>
</bpmn:definitions>)";
    ImportResult r = import_bpmn(xml);
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped.front().message;
    const Relationship* flow = nullptr;
    std::vector<const Relationship*> on_flow;
    for (const auto& rel : r.model.relationships) {
        if (prop_value(rel.properties, "bpmn.id") == std::optional<std::string>("f")) {
            flow = &rel;
        }
        if (rel.source.relationship || rel.target.relationship) {
            on_flow.push_back(&rel);
        }
    }
    ASSERT_TRUE(flow);
    ASSERT_EQ(on_flow.size(), 2u);
    for (const Relationship* a : on_flow) {
        EXPECT_EQ(a->kind, std::optional<std::string>("bpmn:association"));
        EXPECT_EQ(
            a->source.relationship ? *a->source.relationship : *a->target.relationship, flow->id);
    }
    const std::string printed = dsl::print(r.model);
    SCOPED_TRACE(printed);
    auto back = dsl::parse(printed);
    for (const auto& d : back.diagnostics) {
        ADD_FAILURE() << d.message;
    }
    const std::string out = export_bpmn(back.model, fixed_pages(back.model));
    for (const char* expected : { "<bpmn:association id=\"a1\" sourceRef=\"n1\" targetRef=\"f\" "
                                  "associationDirection=\"One\"",
             "<bpmn:association id=\"a2\" sourceRef=\"f\" targetRef=\"n2\"",
             // The edge ends at the middle of the flow's.
             "<di:waypoint x=\"118\" y=\"18\"/></bpmndi:BPMNEdge>" }) {
        EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
    }
}

// A process property a data association reads or writes is the process's data: a data object
// read as a property, in its pool, which the diagram's view leaves out. The export writes it back
// as the process's property, and the associations to it.
TEST(Bpmn, ADataAssociationToAProcessPropertyIsALineToIt)
{
    const char* xml = R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL">
  <bpmn:collaboration id="c"><bpmn:participant id="pool" processRef="p"/></bpmn:collaboration>
  <bpmn:process id="p">
    <bpmn:property id="orders" name="Orders" itemSubjectRef="OrderList"/>
    <bpmn:property id="unused" name="Unused"/>
    <bpmn:task id="t" name="Check">
      <bpmn:dataInputAssociation id="in"><bpmn:sourceRef>orders</bpmn:sourceRef><bpmn:targetRef>t_input</bpmn:targetRef></bpmn:dataInputAssociation>
      <bpmn:dataOutputAssociation id="out"><bpmn:sourceRef>t_output</bpmn:sourceRef><bpmn:targetRef>orders</bpmn:targetRef></bpmn:dataOutputAssociation>
    </bpmn:task>
  </bpmn:process>
  <bpmndi:BPMNDiagram id="D"><bpmndi:BPMNPlane bpmnElement="c">
    <bpmndi:BPMNShape bpmnElement="pool"><dc:Bounds x="0" y="0" width="400" height="200"/></bpmndi:BPMNShape>
    <bpmndi:BPMNShape bpmnElement="t"><dc:Bounds x="100" y="50" width="100" height="80"/></bpmndi:BPMNShape>
  </bpmndi:BPMNPlane></bpmndi:BPMNDiagram>
</bpmn:definitions>)";
    ImportResult r = import_bpmn(xml);
    for (const auto& d : r.report.dropped) {
        ADD_FAILURE() << d.message;
    }
    const Element* orders = nullptr;
    const Element* pool = nullptr;
    for (const auto& e : r.model.elements) {
        if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("orders")) {
            orders = &e;
        }
        if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("pool")) {
            pool = &e;
        }
        EXPECT_NE(prop_value(e.properties, "bpmn.id"), std::optional<std::string>("unused"));
    }
    ASSERT_TRUE(orders && pool);
    EXPECT_EQ(orders->kind, "bpmn:dataobject");
    EXPECT_EQ(orders->name, "Orders");
    EXPECT_EQ(orders->parent, std::optional<ElementId>(pool->id));
    EXPECT_EQ(
        prop_value(orders->properties, "bpmn.element"), std::optional<std::string>("property"));
    std::size_t lines = 0;
    for (const auto& rel : r.model.relationships) {
        if (rel.kind == std::optional<std::string>("bpmn:dataassociation")
            && (rel.source.element == orders->id || rel.target.element == orders->id)) {
            ++lines;
        }
    }
    EXPECT_EQ(lines, 2u);
    // The diagram does not draw it.
    ASSERT_EQ(r.model.views.size(), 1u);
    for (const auto& h : r.model.views.begin()->hints) {
        if (const auto* pin = std::get_if<PinAtHint>(&h)) {
            EXPECT_NE(pin->element, orders->id);
        }
    }
    const std::string printed = dsl::print(r.model);
    SCOPED_TRACE(printed);
    auto back = dsl::parse(printed);
    for (const auto& d : back.diagnostics) {
        ADD_FAILURE() << d.message;
    }
    const std::string out = export_bpmn(back.model, fixed_pages(back.model));
    for (const char* expected : { "<bpmn:process id=\"p\" isExecutable=\"false\"><bpmn:property "
                                  "id=\"orders\" name=\"Orders\"",
             "<bpmn:dataInputAssociation id=\"in\"><bpmn:sourceRef>orders</bpmn:sourceRef>",
             "<bpmn:dataOutputAssociation id=\"out\"><bpmn:targetRef>orders</bpmn:targetRef>" }) {
        EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
    }
    EXPECT_EQ(out.find("bpmnElement=\"orders\""), std::string::npos) << out;
}

// A choreography activity's participant bands are its drawing, not pools: their shapes order its
// `party` facts (the top band first, the bottom band second, the middle ones after), the initiating
// band names the initiator the activity leaves unsaid, and the export writes the bands back.
TEST(Bpmn, AChoreographysBandsOrderItsParties)
{
    const char* xml = R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL">
  <bpmn:choreography id="ch">
    <bpmn:participant id="buyer" name="Buyer"/><bpmn:participant id="seller" name="Seller"/>
    <bpmn:participant id="bank" name="Bank"/>
    <bpmn:choreographyTask id="ct" name="Pay">
      <bpmn:participantRef>buyer</bpmn:participantRef><bpmn:participantRef>seller</bpmn:participantRef>
      <bpmn:participantRef>bank</bpmn:participantRef>
    </bpmn:choreographyTask>
  </bpmn:choreography>
  <bpmndi:BPMNDiagram id="D"><bpmndi:BPMNPlane bpmnElement="ch">
    <bpmndi:BPMNShape id="ct_di" bpmnElement="ct"><dc:Bounds x="100" y="100" width="100" height="120"/></bpmndi:BPMNShape>
    <bpmndi:BPMNShape id="b1" bpmnElement="bank" choreographyActivityShape="ct_di" participantBandKind="middle_non_initiating"><dc:Bounds x="100" y="150" width="100" height="20"/></bpmndi:BPMNShape>
    <bpmndi:BPMNShape id="b2" bpmnElement="buyer" choreographyActivityShape="ct_di" participantBandKind="bottom_non_initiating"><dc:Bounds x="100" y="200" width="100" height="20"/></bpmndi:BPMNShape>
    <bpmndi:BPMNShape id="b3" bpmnElement="seller" choreographyActivityShape="ct_di" participantBandKind="top_initiating"><dc:Bounds x="100" y="100" width="100" height="20"/></bpmndi:BPMNShape>
  </bpmndi:BPMNPlane></bpmndi:BPMNDiagram>
</bpmn:definitions>)";
    ImportResult r = import_bpmn(xml);
    for (const auto& d : r.report.dropped) {
        ADD_FAILURE() << d.message;
    }
    auto id_of = [&](std::string_view bpmn_id) {
        for (const auto& e : r.model.elements) {
            if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>(bpmn_id)) {
                return e.id;
            }
        }
        return ElementId { };
    };
    const Element* ct = r.model.elements.find(id_of("ct"));
    ASSERT_TRUE(ct);
    const Fact* party = find_fact(ct->facts, "party");
    ASSERT_TRUE(party);
    EXPECT_EQ(party->values,
        (std::vector<std::string> { id_of("seller"), id_of("buyer"), id_of("bank") }));
    const Fact* initiator = find_fact(ct->facts, "initiator");
    ASSERT_TRUE(initiator);
    EXPECT_EQ(initiator->values, std::vector<std::string> { id_of("seller") });
    // The view draws the activity, not a pool for each band.
    ASSERT_EQ(r.model.views.size(), 1u);
    std::size_t pins = 0;
    for (const auto& h : r.model.views.begin()->hints) {
        if (std::get_if<PinAtHint>(&h)) {
            ++pins;
        }
    }
    EXPECT_EQ(pins, 1u);
    const std::string out = export_bpmn(r.model, fixed_pages(r.model));
    for (const char* expected : { "initiatingParticipantRef=\"seller\"",
             "bpmnElement=\"seller\" choreographyActivityShape=\"ct_di\" "
             "participantBandKind=\"top_initiating\"",
             "bpmnElement=\"buyer\" choreographyActivityShape=\"ct_di\" "
             "participantBandKind=\"bottom_non_initiating\"",
             "bpmnElement=\"bank\" choreographyActivityShape=\"ct_di\" "
             "participantBandKind=\"middle_non_initiating\"" }) {
        EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
    }
    // Read back, the bands order the facts the same way.
    ImportResult again = import_bpmn(out);
    const Element* back = nullptr;
    for (const auto& e : again.model.elements) {
        if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("ct")) {
            back = &e;
        }
    }
    ASSERT_TRUE(back);
    const Fact* f = find_fact(back->facts, "party");
    ASSERT_TRUE(f);
    EXPECT_EQ(f->values, party->values);
}

// Only an association ends on a flow: a sequence flow that names a flow at an end is reported as
// before, even when an association names that flow too.
TEST(Bpmn, OnlyAnAssociationEndsOnAFlow)
{
    const char* xml = R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL">
  <bpmn:process id="p">
    <bpmn:task id="a"/><bpmn:task id="b"/>
    <bpmn:textAnnotation id="n"><bpmn:text>Note</bpmn:text></bpmn:textAnnotation>
    <bpmn:sequenceFlow id="f1" sourceRef="a" targetRef="b"/>
    <bpmn:association id="as" sourceRef="n" targetRef="f1"/>
    <bpmn:sequenceFlow id="f2" sourceRef="f1" targetRef="b"/>
  </bpmn:process>
</bpmn:definitions>)";
    ImportResult r = import_bpmn(xml);
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_EQ(r.report.dropped[0].message,
        "sequenceFlow f2 connects f1 → b, which are not both drawn elements");
    EXPECT_EQ(r.model.relationships.size(), 2u);
}

// A process property keeps its state, and a view that draws it (one laid out, not from the
// diagram) still writes no shape or edge for it.
TEST(Bpmn, AProcessPropertyKeepsItsStateAndIsNeverDrawnInTheExport)
{
    const char* xml = R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL">
  <bpmn:process id="p">
    <bpmn:property id="orders" name="Orders"><bpmn:dataState name="open"/></bpmn:property>
    <bpmn:task id="t">
      <bpmn:dataInputAssociation id="in"><bpmn:sourceRef>orders</bpmn:sourceRef></bpmn:dataInputAssociation>
    </bpmn:task>
  </bpmn:process>
</bpmn:definitions>)";
    ImportResult r = import_bpmn(xml);
    for (const auto& d : r.report.dropped) {
        ADD_FAILURE() << d.message;
    }
    BpmnPage page;
    page.view = "process";
    ElementId orders, task;
    for (const auto& e : r.model.elements) {
        if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("orders")) {
            orders = e.id;
        }
        if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("t")) {
            task = e.id;
        }
    }
    ASSERT_FALSE(orders.empty());
    ASSERT_FALSE(task.empty());
    page.nodes.set(orders, Box { 0, 0, 36, 50 });
    page.nodes.set(task, Box { 100, 0, 100, 80 });
    ASSERT_EQ(r.model.relationships.size(), 1u);
    page.edges.set(
        r.model.relationships.begin()->id, EdgeRoute { { { 36, 25 }, { 100, 40 } }, std::nullopt });
    const std::string out = export_bpmn(r.model, { page });
    EXPECT_NE(out.find("<bpmn:property id=\"orders\" name=\"Orders\"><bpmn:dataState "
                       "name=\"open\"/></bpmn:property>"),
        std::string::npos)
        << out;
    EXPECT_EQ(out.find("bpmnElement=\"orders\""), std::string::npos) << out;
    EXPECT_EQ(out.find("bpmnElement=\"in\""), std::string::npos) << out;
    EXPECT_NE(out.find("bpmnElement=\"t\""), std::string::npos) << out;
}

} // namespace bpmn_test
