// The DMN and CMMN importers: the dmn and cmmn libraries' kinds, facts and lines, membership,
// sentries, and fixed views from their diagram interchange.

#include <gtest/gtest.h>

#include <string>
#include <variant>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/import.hpp"
#include "helpers.hpp"

namespace dmn_cmmn_import_test {

namespace {

    using namespace dd;
    using namespace dd::io;

    /// The imported model printed as text parses back without a diagnostic.
    void expect_clean(const ImportResult& r)
    {
        SCOPED_TRACE(dsl::print(r.model));
        test::parse_clean(dsl::print(r.model));
    }

    /// The constructs the import reported, in order.
    std::vector<std::string> constructs(const ImportResult& r)
    {
        std::vector<std::string> out;
        for (const auto& d : r.report.dropped) {
            out.push_back(d.construct.value_or(""));
        }
        return out;
    }

    const Relationship* line(const Model& m, std::string_view from, std::string_view to)
    {
        for (const Relationship& r : m.relationships) {
            if (r.source.element == from && r.target.element == to) {
                return &r;
            }
        }
        return nullptr;
    }

    template <class Hint> const Hint* hint_for(const View& v, std::string_view id)
    {
        for (const auto& h : v.hints) {
            if (const Hint* hint = std::get_if<Hint>(&h)) {
                if constexpr (std::is_same_v<Hint, PinAtHint>) {
                    if (hint->element == id) {
                        return hint;
                    }
                } else if (hint->relationship == id) {
                    return hint;
                }
            }
        }
        return nullptr;
    }

    constexpr const char* kDmn = R"(<?xml version="1.0" encoding="UTF-8"?>
<definitions xmlns="https://www.omg.org/spec/DMN/20191111/MODEL/" xmlns:dmndi="https://www.omg.org/spec/DMN/20191111/DMNDI/"
    xmlns:dc="http://www.omg.org/spec/DMN/20180521/DC/" xmlns:di="http://www.omg.org/spec/DMN/20180521/DI/" id="defs" name="Loans">
  <decision id="eligibility" name="Eligibility">
    <question>Is the applicant eligible?</question>
    <informationRequirement id="ir1"><requiredInput href="#applicant"/></informationRequirement>
    <informationRequirement id="ir2"><requiredDecision href="#risk"/></informationRequirement>
    <knowledgeRequirement id="kr1"><requiredKnowledge href="#rules"/></knowledgeRequirement>
    <authorityRequirement id="ar1"><requiredAuthority href="#policy"/></authorityRequirement>
    <decisionTable id="dt"><input id="i"/><output id="o"/></decisionTable>
  </decision>
  <decision id="risk" name="Risk"><literalExpression id="le"><text>1</text></literalExpression></decision>
  <businessKnowledgeModel id="rules" name="Eligibility
      rules"/>
  <inputData id="applicant" name="Applicant"><description>From the form</description></inputData>
  <knowledgeSource id="policy" name="Lending policy"/>
  <decisionService id="svc" name="Scoring">
    <outputDecision href="#eligibility"/>
    <encapsulatedDecision href="#risk"/>
    <inputData href="#applicant"/>
  </decisionService>
  <textAnnotation id="note"><text>Checked monthly</text></textAnnotation>
  <association id="as1"><sourceRef href="#note"/><targetRef href="#policy"/></association>
  <itemDefinition id="tAmount" name="tAmount"/>
  <dmndi:DMNDI><dmndi:DMNDiagram id="drd" name="Main">
    <dmndi:DMNShape dmnElementRef="svc"><dc:Bounds x="0" y="0" width="400" height="300"/>
      <dmndi:DMNDecisionServiceDividerLine><di:waypoint x="0" y="150"/><di:waypoint x="400" y="150"/></dmndi:DMNDecisionServiceDividerLine>
    </dmndi:DMNShape>
    <dmndi:DMNShape dmnElementRef="eligibility"><dc:Bounds x="100" y="40" width="180" height="80"/></dmndi:DMNShape>
    <dmndi:DMNShape dmnElementRef="risk"><dc:Bounds x="100" y="180" width="180" height="80"/></dmndi:DMNShape>
    <dmndi:DMNShape dmnElementRef="applicant"><dc:Bounds x="500" y="200" width="125" height="45"/></dmndi:DMNShape>
    <dmndi:DMNShape dmnElementRef="rules"><dc:Bounds x="500" y="40" width="135" height="46"/></dmndi:DMNShape>
    <dmndi:DMNShape dmnElementRef="policy"><dc:Bounds x="700" y="40" width="100" height="63"/></dmndi:DMNShape>
    <dmndi:DMNShape dmnElementRef="note"><dc:Bounds x="700" y="200" width="100" height="40"/></dmndi:DMNShape>
    <dmndi:DMNEdge dmnElementRef="ir2"><di:waypoint x="190" y="180"/><di:waypoint x="190" y="120"/></dmndi:DMNEdge>
    <dmndi:DMNEdge dmnElementRef="kr1"><di:waypoint x="500" y="63"/><di:waypoint x="420" y="63"/><di:waypoint x="280" y="80"/></dmndi:DMNEdge>
  </dmndi:DMNDiagram></dmndi:DMNDI>
</definitions>)";

} // namespace

TEST(Dmn, ImportsTheRequirementsGraphAsTheLibrarysKinds)
{
    const ImportResult r = import_dmn(kDmn);
    const Model& m = r.model;
    ASSERT_TRUE(m.libraries);
    ASSERT_EQ(m.libraries->size(), 1u);
    EXPECT_EQ((*m.libraries)[0].name, "dmn");
    const Element* elig = m.elements.find("eligibility");
    ASSERT_TRUE(elig);
    EXPECT_EQ(elig->kind, "dmn:decision");
    EXPECT_EQ(elig->facts,
        (Facts { { "question", { "Is the applicant eligible?" }, FactValueKind::Text } }));
    ASSERT_TRUE(m.elements.find("rules"));
    EXPECT_EQ(m.elements.find("rules")->kind, "dmn:businessknowledgemodel");
    EXPECT_EQ(m.elements.find("rules")->name, "Eligibility rules");
    ASSERT_TRUE(
        m.elements.find("applicant") && m.elements.find("policy") && m.elements.find("note1"));
    EXPECT_EQ(m.elements.find("applicant")->kind, "dmn:inputdata");
    EXPECT_EQ(
        m.elements.find("applicant")->description, std::optional<std::string>("From the form"));
    EXPECT_EQ(m.elements.find("policy")->kind, "dmn:knowledgesource");
    EXPECT_EQ(m.elements.find("note1")->kind, "dmn:annotation");
    EXPECT_EQ(m.elements.find("note1")->name, "Checked monthly");
    EXPECT_FALSE(m.elements.find("tAmount"));
    // A requirement runs from what is required to what requires it.
    const Relationship* info = line(m, "risk", "eligibility");
    ASSERT_TRUE(info);
    EXPECT_EQ(info->kind, std::optional<std::string>("dmn:information"));
    ASSERT_TRUE(line(m, "applicant", "eligibility"));
    ASSERT_TRUE(line(m, "rules", "eligibility") && line(m, "policy", "eligibility")
        && line(m, "note1", "policy"));
    EXPECT_EQ(line(m, "rules", "eligibility")->kind, std::optional<std::string>("dmn:knowledge"));
    EXPECT_EQ(line(m, "policy", "eligibility")->kind, std::optional<std::string>("dmn:authority"));
    EXPECT_EQ(line(m, "note1", "policy")->kind, std::optional<std::string>("dmn:association"));
    // The service's decisions are `in` it, and the one it does not output says so. Its input is
    // the requirement into its decisions.
    ASSERT_TRUE(m.elements.find("svc") && m.elements.find("risk"));
    const Element& svc = *m.elements.find("svc");
    EXPECT_EQ(svc.kind, "dmn:decisionservice");
    EXPECT_TRUE(svc.facts.empty());
    EXPECT_EQ(elig->member_of, std::vector<ElementId> { "svc" });
    EXPECT_EQ(m.elements.find("risk")->member_of, std::vector<ElementId> { "svc" });
    EXPECT_EQ(m.elements.find("risk")->facts,
        (Facts { { "encapsulated", { "true" }, FactValueKind::Word } }));
    EXPECT_FALSE(elig->parent);
    // Decision logic is reported, each decision's once.
    int logic = 0;
    for (const auto& d : r.report.dropped) {
        logic += d.construct && d.construct->starts_with("logic ");
    }
    EXPECT_EQ(logic, 2);
    EXPECT_EQ(r.report.dropped.size(), 2u);
    ASSERT_EQ(r.report.notes.size(), 1u);
    EXPECT_NE(r.report.notes[0].find("divider"), std::string::npos);
    expect_clean(r);
}

TEST(Dmn, EachDiagramIsAFixedView)
{
    const ImportResult r = import_dmn(kDmn);
    ASSERT_EQ(r.model.views.size(), 1u);
    ASSERT_TRUE(r.model.views.find("Main"));
    const View& v = *r.model.views.find("Main");
    EXPECT_EQ(v.layout.algorithm, "fixed");
    const PinAtHint* pin = hint_for<PinAtHint>(v, "applicant");
    ASSERT_TRUE(pin);
    EXPECT_EQ(pin->x, 500);
    EXPECT_EQ(pin->width, std::optional<double>(125));
    const Relationship* kr = line(r.model, "rules", "eligibility");
    ASSERT_TRUE(kr);
    const RouteHint* route = hint_for<RouteHint>(v, kr->id);
    ASSERT_TRUE(route);
    EXPECT_EQ(route->points, (std::vector<Point> { { 420, 63 } }));
    EXPECT_EQ(route->exit, std::optional<Point>(Point { 0, 0.5 }));
    EXPECT_EQ(route->entry, std::optional<Point>(Point { 1, 0.5 }));
}

TEST(Dmn, ReadsCamundasBoundsInADmn11File)
{
    const char* xml
        = R"(<definitions xmlns="http://www.omg.org/spec/DMN/20151101/dmn.xsd" xmlns:biodi="http://bpmn.io/schema/dmn/biodi/1.0" id="d" name="Dish">
  <decision id="dish" name="Dish">
    <extensionElements>
      <biodi:bounds x="150" y="80" width="180" height="80"/>
      <biodi:edge source="season"><biodi:waypoints x="240" y="200"/><biodi:waypoints x="240" y="160"/></biodi:edge>
    </extensionElements>
    <informationRequirement><requiredInput href="#season"/></informationRequirement>
  </decision>
  <inputData id="season" name="Season">
    <extensionElements><biodi:bounds x="180" y="200" width="125" height="45"/></extensionElements>
  </inputData>
</definitions>)";
    ASSERT_EQ(detect_format("x.xml", xml), std::optional<Format>(Format::Dmn));
    const ImportResult r = import_dmn(xml);
    EXPECT_TRUE(r.report.dropped.empty());
    ASSERT_EQ(r.model.views.size(), 1u);
    ASSERT_TRUE(r.model.views.find("Dish"));
    const View& v = *r.model.views.find("Dish");
    EXPECT_EQ(v.layout.algorithm, "fixed");
    ASSERT_TRUE(hint_for<PinAtHint>(v, "dish") && hint_for<PinAtHint>(v, "season"));
    EXPECT_EQ(hint_for<PinAtHint>(v, "season")->y, 200);
    // The requirement has no id, so its edge is found by its two ends.
    ASSERT_EQ(r.model.relationships.size(), 1u);
    EXPECT_TRUE(hint_for<RouteHint>(v, r.model.relationships.begin()->id));
    expect_clean(r);
}

TEST(Dmn, LaysOutOneViewWithoutGeometry)
{
    const ImportResult dropped = import_dmn(kDmn, false);
    ASSERT_EQ(dropped.model.views.size(), 1u);
    EXPECT_EQ(dropped.model.views.begin()->layout.algorithm, "layered");
    EXPECT_TRUE(dropped.report.notes.empty());
    const ImportResult none = import_dmn(
        R"(<definitions xmlns="https://www.omg.org/spec/DMN/20191111/MODEL/"><decision id="a" name="A"/></definitions>)");
    ASSERT_EQ(none.model.views.size(), 1u);
    ASSERT_EQ(none.report.notes.size(), 1u);
}

TEST(Dmn, ReportsWhatItCannotDraw)
{
    const ImportResult r
        = import_dmn(R"(<definitions xmlns="https://www.omg.org/spec/DMN/20191111/MODEL/">
  <decision id="a" name="A"><informationRequirement id="ir"><requiredDecision href="#missing"/></informationRequirement></decision>
  <decision name="no id"/>
  <somethingElse id="x"/>
  <association id="as" associationDirection="One"><sourceRef href="#a"/><targetRef href="#a2"/></association>
</definitions>)");
    EXPECT_EQ(constructs(r),
        (std::vector<std::string> { "element decision", "element somethingElse",
            "requirement informationRequirement", "associationDirection",
            "requirement association" }));
    // A service's input that no requirement brings, and a shape of an imported model's element.
    const ImportResult service
        = import_dmn(R"(<definitions xmlns="https://www.omg.org/spec/DMN/20191111/MODEL/"
    xmlns:dmndi="https://www.omg.org/spec/DMN/20191111/DMNDI/" xmlns:dc="http://www.omg.org/spec/DMN/20180521/DC/"
    xmlns:this="urn:loans" xmlns:other="urn:rates" namespace="urn:loans">
  <decision id="a" name="A"/>
  <inputData id="in" name="In"/>
  <decisionService id="svc"><outputDecision href="#a"/><inputData href="#in"/></decisionService>
  <dmndi:DMNDI><dmndi:DMNDiagram id="d">
    <dmndi:DMNShape dmnElementRef="this:a"><dc:Bounds x="0" y="0" width="180" height="80"/></dmndi:DMNShape>
    <dmndi:DMNShape dmnElementRef="other:a"><dc:Bounds x="300" y="0" width="180" height="80"/></dmndi:DMNShape>
  </dmndi:DMNDiagram></dmndi:DMNDI>
</definitions>)");
    EXPECT_EQ(constructs(service),
        (std::vector<std::string> { "decisionService input", "di shape of an imported model" }));
    ASSERT_EQ(service.model.views.size(), 1u);
    const PinAtHint* own = hint_for<PinAtHint>(*service.model.views.begin(), "a");
    ASSERT_TRUE(own);
    EXPECT_EQ(own->x, 0);
    // A decision an output of one service and encapsulated in another is written as an output.
    const ImportResult roles
        = import_dmn(R"(<definitions xmlns="https://www.omg.org/spec/DMN/20191111/MODEL/">
  <decision id="x" name="X"/>
  <decision id="y" name="Y"/>
  <decisionService id="s1"><outputDecision href="#x"/><encapsulatedDecision href="#y"/></decisionService>
  <decisionService id="s2"><encapsulatedDecision href="#x"/><encapsulatedDecision href="#y"/></decisionService>
</definitions>)");
    EXPECT_EQ(constructs(roles), std::vector<std::string> { "decisionService roles" });
    ASSERT_TRUE(roles.model.elements.find("x") && roles.model.elements.find("y"));
    EXPECT_EQ(roles.model.elements.find("x")->member_of, (std::vector<ElementId> { "s1", "s2" }));
    EXPECT_TRUE(roles.model.elements.find("x")->facts.empty());
    EXPECT_EQ(roles.model.elements.find("y")->facts,
        (Facts { { "encapsulated", { "true" }, FactValueKind::Word } }));
    expect_clean(roles);
    const ImportResult other = import_dmn("<root/>");
    ASSERT_EQ(other.report.dropped.size(), 1u);
    EXPECT_EQ(other.report.dropped[0].construct, std::optional<std::string>("definitions"));
}

namespace {

    constexpr const char* kCmmn = R"(<?xml version="1.0" encoding="UTF-8"?>
<cmmn:definitions xmlns:cmmn="http://www.omg.org/spec/CMMN/20151109/MODEL" xmlns:cmmndi="http://www.omg.org/spec/CMMN/20151109/CMMNDI"
    xmlns:dc="http://www.omg.org/spec/CMMN/20151109/DC" xmlns:di="http://www.omg.org/spec/CMMN/20151109/DI" id="defs">
  <cmmn:case id="c" name="Claim">
    <cmmn:caseFileModel><cmmn:caseFileItem id="form" name="Claim form"/></cmmn:caseFileModel>
    <cmmn:casePlanModel id="plan" name="Claim handling" autoComplete="true">
      <cmmn:planItem id="pi_review" definitionRef="review">
        <cmmn:itemControl><cmmn:requiredRule/></cmmn:itemControl>
      </cmmn:planItem>
      <cmmn:planItem id="pi_pay" definitionRef="pay">
        <cmmn:entryCriterion id="ec" sentryRef="s1"/>
      </cmmn:planItem>
      <cmmn:planItem id="pi_stage" definitionRef="investigate"/>
      <cmmn:planItem id="pi_done" definitionRef="settled"/>
      <cmmn:planItem id="pi_timer" definitionRef="late"/>
      <cmmn:sentry id="s1">
        <cmmn:planItemOnPart id="op1" sourceRef="pi_review"><cmmn:standardEvent>complete</cmmn:standardEvent></cmmn:planItemOnPart>
        <cmmn:caseFileItemOnPart id="op2" sourceRef="form"><cmmn:standardEvent>addChild</cmmn:standardEvent></cmmn:caseFileItemOnPart>
        <cmmn:ifPart><cmmn:condition>approved</cmmn:condition></cmmn:ifPart>
      </cmmn:sentry>
      <cmmn:humanTask id="review" name="Review claim">
        <cmmn:planningTable id="pt"><cmmn:discretionaryItem id="di_call" definitionRef="call"/></cmmn:planningTable>
      </cmmn:humanTask>
      <cmmn:humanTask id="pay" name="Pay claim" isBlocking="false">
        <cmmn:defaultControl><cmmn:repetitionRule/><cmmn:manualActivationRule/></cmmn:defaultControl>
      </cmmn:humanTask>
      <cmmn:processTask id="call" name="Call witness"/>
      <cmmn:stage id="investigate" name="Investigate">
        <cmmn:planItem id="pi_score" definitionRef="score"/>
        <cmmn:decisionTask id="score" name="Score"/>
      </cmmn:stage>
      <cmmn:milestone id="settled" name="Claim settled"/>
      <cmmn:timerEventListener id="late" name="30 days"/>
      <cmmn:exitCriterion id="xc" sentryRef="s2"/>
      <cmmn:sentry id="s2">
        <cmmn:planItemOnPart id="op3" sourceRef="pi_timer"><cmmn:standardEvent>occur</cmmn:standardEvent></cmmn:planItemOnPart>
      </cmmn:sentry>
    </cmmn:casePlanModel>
  </cmmn:case>
  <cmmn:textAnnotation id="note"><cmmn:text>Within a week</cmmn:text></cmmn:textAnnotation>
  <cmmn:association id="as1" sourceRef="note" targetRef="pi_pay"/>
  <cmmndi:CMMNDI><cmmndi:CMMNDiagram id="dia" name="Claim">
    <cmmndi:CMMNShape cmmnElementRef="plan"><dc:Bounds x="0" y="0" width="800" height="500"/></cmmndi:CMMNShape>
    <cmmndi:CMMNShape cmmnElementRef="pi_review"><dc:Bounds x="50" y="50" width="100" height="80"/></cmmndi:CMMNShape>
    <cmmndi:CMMNShape cmmnElementRef="pi_pay"><dc:Bounds x="300" y="50" width="100" height="80"/></cmmndi:CMMNShape>
    <cmmndi:CMMNShape cmmnElementRef="ec"><dc:Bounds x="290" y="76" width="20" height="28"/></cmmndi:CMMNShape>
    <cmmndi:CMMNShape cmmnElementRef="di_call"><dc:Bounds x="50" y="200" width="100" height="80"/></cmmndi:CMMNShape>
    <cmmndi:CMMNShape cmmnElementRef="form"><dc:Bounds x="600" y="50" width="36" height="50"/></cmmndi:CMMNShape>
    <cmmndi:CMMNEdge cmmnElementRef="op1" targetCMMNElementRef="ec"><di:waypoint x="150" y="90"/><di:waypoint x="220" y="90"/><di:waypoint x="290" y="90"/></cmmndi:CMMNEdge>
    <cmmndi:CMMNEdge sourceCMMNElementRef="pi_review" targetCMMNElementRef="di_call"><di:waypoint x="100" y="130"/><di:waypoint x="100" y="200"/></cmmndi:CMMNEdge>
  </cmmndi:CMMNDiagram></cmmndi:CMMNDI>
</cmmn:definitions>)";

} // namespace

TEST(Cmmn, ImportsThePlanAsTheLibrarysKindsAndFacts)
{
    const ImportResult r = import_cmmn(kCmmn);
    const Model& m = r.model;
    ASSERT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
    for (const char* id :
        { "plan", "plan.pi_review", "plan.pi_pay", "plan.pi_stage", "plan.pi_stage.pi_score",
            "plan.pi_done", "plan.pi_timer", "plan.di_call", "plan.ec", "xc", "form", "note1" }) {
        ASSERT_TRUE(m.elements.find(id)) << id;
    }
    ASSERT_TRUE(line(m, "plan.pi_review", "plan.di_call") && line(m, "form", "plan.ec")
        && line(m, "note1", "plan.pi_pay"));
    const Element& plan = *m.elements.find("plan");
    EXPECT_EQ(plan.kind, "cmmn:caseplan");
    EXPECT_EQ(plan.name, "Claim handling");
    EXPECT_EQ(plan.facts, (Facts { { "autocomplete", { "true" }, FactValueKind::Word } }));
    // A plan item is its definition's kind, named by it, in its stage.
    const Element& review = *m.elements.find("plan.pi_review");
    EXPECT_EQ(review.kind, "cmmn:humantask");
    EXPECT_EQ(review.name, "Review claim");
    EXPECT_EQ(review.facts, (Facts { { "required", { "true" }, FactValueKind::Word } }));
    const Element& pay = *m.elements.find("plan.pi_pay");
    EXPECT_EQ(pay.facts,
        (Facts { { "repetition", { "true" }, FactValueKind::Word },
            { "manual", { "true" }, FactValueKind::Word },
            { "blocking", { "false" }, FactValueKind::Word } }));
    EXPECT_EQ(m.elements.find("plan.pi_stage")->kind, "cmmn:stage");
    EXPECT_EQ(m.elements.find("plan.pi_stage.pi_score")->kind, "cmmn:decisiontask");
    EXPECT_EQ(m.elements.find("plan.pi_done")->kind, "cmmn:milestone");
    EXPECT_EQ(m.elements.find("plan.pi_timer")->kind, "cmmn:timereventlistener");
    // A human task's planning table offers a discretionary item, in the task's stage.
    const Element& call = *m.elements.find("plan.di_call");
    EXPECT_EQ(call.kind, "cmmn:processtask");
    EXPECT_EQ(call.facts, (Facts { { "discretionary", { "true" }, FactValueKind::Word } }));
    EXPECT_EQ(line(m, "plan.pi_review", "plan.di_call")->kind,
        std::optional<std::string>("cmmn:planning"));
    // A criterion sits on its plan item; its sentry's on parts are lines to it.
    const Element& ec = *m.elements.find("plan.ec");
    EXPECT_EQ(ec.kind, "cmmn:entrycriterion");
    EXPECT_EQ(ec.on, std::optional<ElementId>("plan.pi_pay"));
    EXPECT_EQ(ec.facts, (Facts { { "condition", { "approved" }, FactValueKind::Text } }));
    const Relationship* on = line(m, "plan.pi_review", "plan.ec");
    ASSERT_TRUE(on);
    EXPECT_EQ(on->kind, std::optional<std::string>("cmmn:onpart"));
    EXPECT_EQ(on->facts, (Facts { { "event", { "complete" }, FactValueKind::Word } }));
    EXPECT_EQ(line(m, "form", "plan.ec")->facts,
        (Facts { { "event", { "addchild" }, FactValueKind::Word } }));
    // The case plan model's own exit criterion.
    EXPECT_EQ(m.elements.find("xc")->on, std::optional<ElementId>("plan"));
    ASSERT_TRUE(line(m, "plan.pi_timer", "xc"));
    EXPECT_EQ(m.elements.find("form")->kind, "cmmn:casefileitem");
    EXPECT_EQ(m.elements.find("note1")->kind, "cmmn:annotation");
    EXPECT_EQ(
        line(m, "note1", "plan.pi_pay")->kind, std::optional<std::string>("cmmn:association"));
    expect_clean(r);
}

TEST(Cmmn, EachDiagramIsAFixedView)
{
    const ImportResult r = import_cmmn(kCmmn);
    ASSERT_EQ(r.model.views.size(), 1u);
    ASSERT_TRUE(r.model.views.find("Claim"));
    const View& v = *r.model.views.find("Claim");
    EXPECT_EQ(v.layout.algorithm, "fixed");
    ASSERT_TRUE(hint_for<PinAtHint>(v, "plan.ec"));
    int routes = 0;
    for (const auto& h : v.hints) {
        routes += std::holds_alternative<RouteHint>(h);
    }
    // The on part's edge by its id, the planning edge by its two ends.
    EXPECT_EQ(routes, 2);
}

TEST(Cmmn, ReportsWhatItCannotImport)
{
    const ImportResult r
        = import_cmmn(R"(<definitions xmlns="http://www.omg.org/spec/CMMN/20151109/MODEL">
  <case id="c"><casePlanModel id="p">
    <planItem id="a" definitionRef="nowhere"/>
    <planItem id="b" definitionRef="t"><entryCriterion id="e" sentryRef="missing"/></planItem>
    <humanTask id="t"/>
    <sentry id="s"><planItemOnPart id="o" sourceRef="b"><standardEvent>explode</standardEvent></planItemOnPart></sentry>
    <entryCriterion id="e2" sentryRef="s"/>
  </casePlanModel></case>
  <process id="proc"/>
  <somethingElse id="x"/>
</definitions>)");
    EXPECT_EQ(constructs(r),
        (std::vector<std::string> {
            "plan item definitionRef", "standardEvent", "sentryRef", "element somethingElse" }));
    // An unnamed criterion is written without a name.
    EXPECT_NE(dsl::print(r.model).find("e2 = cmmn:entrycriterion on p prop"), std::string::npos)
        << dsl::print(r.model);
    EXPECT_EQ(import_cmmn("<root/>").report.dropped.size(), 1u);
}

TEST(Cmmn, LaysOutEachStageDefinitionOnce)
{
    // A stage that holds a plan item of itself, and a stage two plan items use: each is laid out
    // in its first plan item, and the later use is reported, so the import ends and draws each
    // line once.
    const ImportResult r
        = import_cmmn(R"(<definitions xmlns="http://www.omg.org/spec/CMMN/20151109/MODEL">
  <case id="c"><casePlanModel id="p">
    <planItem id="p1" definitionRef="s"/>
    <planItem id="p2" definitionRef="s"/>
    <stage id="s" name="S">
      <planItem id="t0" definitionRef="t"/>
      <planItem id="again" definitionRef="s"/>
      <planItem id="t1" definitionRef="t"><entryCriterion id="ec" sentryRef="sn"/></planItem>
      <sentry id="sn"><planItemOnPart id="op" sourceRef="t0"><standardEvent>complete</standardEvent></planItemOnPart></sentry>
      <task id="t" name="T"/>
    </stage>
  </casePlanModel></case>
</definitions>)");
    EXPECT_EQ(constructs(r),
        (std::vector<std::string> {
            "plan item definition reused", "plan item definition reused" }));
    EXPECT_TRUE(r.model.elements.find("p.p1.t1"));
    EXPECT_TRUE(r.model.elements.find("p.p2"));
    EXPECT_EQ(r.model.relationships.size(), 1u);
    expect_clean(r);
}

namespace {

    /// A plan whose item `p0` uses stage `s0`, which holds an item `p1` of stage `s1`, and so on
    /// for `count` stages, the last one empty. They all sit side by side in the file. `more` goes
    /// into the plan after `p0`.
    std::string chained_stages(int count, const std::string& more = "")
    {
        std::string xml = "<definitions><case id=\"c\"><casePlanModel id=\"plan\">"
                          "<planItem id=\"p0\" definitionRef=\"s0\"/>"
            + more;
        for (int i = 0; i < count; ++i) {
            const std::string next = std::to_string(i + 1);
            xml += "<stage id=\"s" + std::to_string(i) + "\">";
            if (i + 1 < count) {
                xml += "<planItem id=\"p" + next + "\" definitionRef=\"s" + next + "\"/>";
            }
            xml += "</stage>";
        }
        return xml + "</casePlanModel></case></definitions>";
    }

} // namespace

TEST(Cmmn, StopsAtStagesChainedTooDeep)
{
    const ImportResult fits = import_cmmn(chained_stages(129));
    EXPECT_TRUE(fits.report.dropped.empty());
    EXPECT_EQ(fits.model.elements.size(), 130U); // the plan and its stages
    expect_clean(fits);

    // Long enough to overflow the stack, were each stage laid out in the one before.
    const ImportResult chain = import_cmmn(chained_stages(3000));
    EXPECT_EQ(constructs(chain), std::vector<std::string> { "stage nested too deep" });
    EXPECT_EQ(chain.model.elements.size(), 130U);
    expect_clean(chain);

    // A stage already laid out is reported as such, however deep it is used again.
    std::string reused = chained_stages(129);
    const std::string last = "<stage id=\"s127\">";
    reused.insert(reused.find(last) + last.size(), "<planItem id=\"again\" definitionRef=\"s5\"/>");
    EXPECT_EQ(constructs(import_cmmn(reused)),
        std::vector<std::string> { "plan item definition reused" });

    // What was too deep there is still laid out where a later item uses it higher up.
    const ImportResult later
        = import_cmmn(chained_stages(140, "<planItem id=\"late\" definitionRef=\"s130\"/>"));
    EXPECT_EQ(constructs(later), std::vector<std::string> { "stage nested too deep" });
    EXPECT_TRUE(later.model.elements.find("plan.late.p131"));
    EXPECT_EQ(later.model.elements.size(), 140U); // the plan, p0 to p128, late, p131 to p139
}

TEST(Cmmn, AnOnPartCanListenToAnExitCriterion)
{
    const ImportResult r
        = import_cmmn(R"(<definitions xmlns="http://www.omg.org/spec/CMMN/20151109/MODEL">
  <case id="c"><casePlanModel id="p">
    <planItem id="a" definitionRef="t"><entryCriterion id="go" sentryRef="s"/></planItem>
    <planItem id="b" definitionRef="t"><exitCriterion id="halt"/></planItem>
    <sentry id="s"><planItemOnPart id="op" sourceRef="b" exitCriterionRef="halt"><standardEvent>exit</standardEvent></planItemOnPart></sentry>
    <task id="t" name="T"/>
  </casePlanModel></case>
  <association id="as" sourceRef="a" targetRef="b" associationDirection="One"/>
</definitions>)");
    EXPECT_TRUE(line(r.model, "p.halt", "p.go"));
    EXPECT_EQ(constructs(r), std::vector<std::string> { "associationDirection" });
    // An unnamed criterion is written without a name, as its kind hides it.
    EXPECT_NE(dsl::print(r.model).find("halt = cmmn:exitcriterion on b"), std::string::npos)
        << dsl::print(r.model);
    expect_clean(r);
}

TEST(DmnCmmn, AreDetectedByNameAndContent)
{
    EXPECT_EQ(detect_format("a.dmn11", ""), std::optional<Format>(Format::Dmn));
    EXPECT_EQ(detect_format("a.cmmn11.xml", ""), std::optional<Format>(Format::Cmmn));
    // By the root's namespace, whatever other standards the file names.
    EXPECT_EQ(detect_format("case.xml", R"(<?xml version="1.0"?>
<!-- a case -->
<definitions xmlns="http://www.omg.org/spec/CMMN/20151109/MODEL">
  <import importType="http://www.omg.org/spec/DMN/20151101/dmn.xsd" location="d.dmn"/>
  <import importType="http://www.omg.org/spec/BPMN/20100524/MODEL" location="p.bpmn"/>
</definitions>)"),
        std::optional<Format>(Format::Cmmn));
    EXPECT_EQ(
        detect_format("d.xml", R"(<definitions xmlns="https://www.omg.org/spec/DMN/20230324/MODEL/">
  <import importType="http://www.omg.org/spec/BPMN/20100524/MODEL"/></definitions>)"),
        std::optional<Format>(Format::Dmn));
    EXPECT_EQ(detect_format(
                  "d.xml", R"(<definitions xmlns="https://www.omg.org/spec/DMN/2023/MODEL/"/>)"),
        std::nullopt);
    // The root's own namespace, not another the root binds a prefix to.
    EXPECT_EQ(detect_format("p.xml",
                  R"(<bpmn:definitions xmlns:dmn="https://www.omg.org/spec/DMN/20191111/MODEL/"
    xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL"><bpmn:process id="p"/></bpmn:definitions>)"),
        std::optional<Format>(Format::Bpmn));
    EXPECT_EQ(detect_format("c.xml",
                  R"(<c:definitions xmlns:c='http://www.omg.org/spec/CMMN/20151109/MODEL'/>)"),
        std::optional<Format>(Format::Cmmn));
    EXPECT_EQ(detect_format("a.dmn", ""), std::optional<Format>(Format::Dmn));
    EXPECT_EQ(detect_format("a.DMN13.xml", ""), std::optional<Format>(Format::Dmn));
    EXPECT_EQ(detect_format("a.cmmn", ""), std::optional<Format>(Format::Cmmn));
    EXPECT_EQ(detect_format("a.xml", kDmn), std::optional<Format>(Format::Dmn));
    EXPECT_EQ(detect_format("a.xml", kCmmn), std::optional<Format>(Format::Cmmn));
    const auto r = import_diagram(kCmmn, Format::Cmmn);
    ASSERT_TRUE(r);
    EXPECT_EQ(r->model.views.size(), 1u);
}

} // namespace dmn_cmmn_import_test
