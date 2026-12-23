// Members and references written as language, not as property strings: a class's `attribute`
// and `method` clauses, and `on`, the element a boundary event is attached to (a line's ends are in
// ends_test.cpp).
// How each lowers, prints and patches, and the errors for the property keys they replace.

#include <gtest/gtest.h>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace members_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    const char* const kSource = R"dd(model {
  order = class "Order"
    attribute "- id: UUID"  // the key
    attribute "- total: Money"
    method "+ place()"
  line = class "Line" attribute "- qty: int"
  order -> line "has"
    source multiplicity "1"
    target multiplicity "1..*"
  flow = system "Flow" {
    late = event "2 days" on ship
    ship = task "Ship"
  }
}
)dd";

    using test::errors;

    std::string first_error(const std::string& source)
    {
        auto e = errors(parse(source));
        return e.empty() ? std::string() : e[0];
    }

    SourceUpdate patched(const std::string& source, const Operation& op)
    {
        ParseResult parsed = parse(source);
        auto r = test::ok(update_source(source, op, &parsed));
        for (const auto& d : r.result.diagnostics) {
            EXPECT_NE(d.severity, Severity::Error) << d.message;
        }
        EXPECT_EQ(print(r.result.model), print(r.model));
        EXPECT_TRUE(r.minimal) << r.source;
        // Disjoint and in order, as an editor transaction takes them.
        for (std::size_t i = 1; i < r.edits.size(); ++i) {
            EXPECT_LE(r.edits[i - 1].to, r.edits[i].from) << r.source;
            EXPECT_FALSE(r.edits[i - 1].from == r.edits[i].from && r.edits[i].from != r.edits[i].to)
                << r.source;
        }
        return r;
    }

} // namespace

TEST(Members, LowerIntoTheModel)
{
    ParseResult r = parse(kSource);
    EXPECT_TRUE(errors(r).empty()) << errors(r)[0];
    const Element& order = *r.model.elements.find("order");
    EXPECT_EQ(order.compartments,
        (std::vector<Compartment> {
            { "attribute", { "- id: UUID", "- total: Money" } }, { "method", { "+ place()" } } }));
    EXPECT_TRUE(order.properties.empty());
    const Relationship& has = *r.model.relationships.begin();
    EXPECT_EQ(has.source_end.multiplicity, std::optional<std::string>("1"));
    EXPECT_EQ(has.target_end.multiplicity, std::optional<std::string>("1..*"));
    // `on` names an element in scope, declared before or after.
    EXPECT_EQ(r.model.elements.find("flow.late")->on, std::optional<ElementId>("flow.ship"));
}

TEST(Members, PrintAndReadBack)
{
    Model model = parse(kSource).model;
    std::string printed = print(model);
    EXPECT_NE(printed.find("late = event \"2 days\" on ship"), std::string::npos) << printed;
    EXPECT_NE(printed.find("  order = class \"Order\"\n    attribute \"- id: UUID\"\n    attribute "
                           "\"- total: Money\"\n"
                           "    method \"+ place()\"\n"),
        std::string::npos)
        << printed;
    ParseResult again = parse(printed);
    EXPECT_TRUE(errors(again).empty());
    EXPECT_EQ(print(again.model), printed);
    EXPECT_EQ(*again.model.elements.find("flow.late"), *model.elements.find("flow.late"));
    EXPECT_EQ(*again.model.relationships.begin(), *model.relationships.begin());
}

TEST(Members, ANewClassIsWrittenWithItsMembersUnderIt)
{
    Element added = make_element("shop.item", "class", "Item");
    added.parent = "shop";
    added.compartments = { { "attribute", { "- id: int" } }, { "method", { "+ price(): Money" } } };
    const std::string source = "model {\n  shop = system {\n    web = container\n  }\n}\n";
    auto r = patched(source, op::AddElement { added });
    EXPECT_NE(r.source.find("    item = class \"Item\"\n      attribute \"- id: int\"\n"
                            "      method \"+ price(): Money\"\n"),
        std::string::npos)
        << r.source;
}

TEST(Members, TravelThroughJson)
{
    Model model = parse(kSource).model;
    const Element& late = *model.elements.find("flow.late");
    EXPECT_EQ(test::ok(element_from_json(to_json(late))), late);
    const Element& order = *model.elements.find("order");
    EXPECT_EQ(test::ok(element_from_json(to_json(order))), order);
    const Relationship& has = *model.relationships.begin();
    EXPECT_EQ(test::ok(relationship_from_json(to_json(has))), has);
}

TEST(Members, TheOldPropertyKeysAreErrorsThatShowTheClause)
{
    EXPECT_EQ(first_error("model {\n  a = class prop \"uml.attributes\" \"x: int\\ny: int\"\n}\n"),
        "\"uml.attributes\" is written as a clause now: write attribute \"x: int\" attribute \"y: "
        "int\"");
    EXPECT_EQ(first_error("model {\n  a = class prop \"uml.methods\" \"f()\"\n}\n"),
        "\"uml.methods\" is written as a clause now: write method \"f()\"");
    EXPECT_NE(first_error("model {\n  a = class\n  b = class\n  a -> b prop "
                          "\"uml.targetMultiplicity\" \"*\"\n}\n")
                  .find("write target multiplicity \"*\""),
        std::string::npos);
    EXPECT_EQ(first_error("model {\n  t = task\n  e = event prop \"bpmn.attachedTo\" \"t\"\n}\n"),
        "\"bpmn.attachedTo\" is written as a clause now: write on t");
    // The key is dropped: nothing reads it.
    EXPECT_TRUE(parse("model {\n  a = class prop \"uml.methods\" \"f()\"\n}\n")
            .model.elements.find("a")
            ->properties.empty());
}

TEST(Members, TheOldKeysGetTheClauseThatFitsWhereTheyAre)
{
    EXPECT_EQ(
        first_error(
            "model {\n  a = class\n  b = class\n  a -> b prop \"uml.sourceMultiplicity\" \"1\" "
            "prop \"uml.targetMultiplicity\" \"*\"\n}\n"),
        "\"uml.sourceMultiplicity\" is written as a clause now: write source multiplicity \"1\" "
        "target "
        "multiplicity \"*\"");
    EXPECT_EQ(first_error("model {\n  a = class prop \"uml.targetMultiplicity\" \"*\"\n}\n"),
        "\"uml.targetMultiplicity\" is written as a clause now: a multiplicity belongs on a line, "
        "at its ends: "
        "remove it");
    EXPECT_EQ(first_error(
                  "model {\n  a = class\n  b = class\n  a -> b prop \"uml.attributes\" \"x\"\n}\n"),
        "\"uml.attributes\" is written as a clause now: a line has no members: remove it");
    EXPECT_EQ(
        first_error(
            "model {\n  a = class\n  b = class\n  a -> b prop \"bpmn.attachedTo\" \"a\"\n}\n"),
        "\"bpmn.attachedTo\" is written as a clause now: a line has no element it is attached to: "
        "remove it");
    EXPECT_EQ(first_error("model {\n  e = event prop \"bpmn.attachedTo\" \"Task 1\"\n}\n"),
        "\"bpmn.attachedTo\" is written as a clause now: write `on` and the name of the element "
        "this one is "
        "attached to");
    EXPECT_EQ(
        first_error("model {\n  t = task\n  e = event prop \"bpmn.attr.attachedToRef\" \"t\"\n}\n"),
        "\"bpmn.attr.attachedToRef\" is written as a clause now: write on t");
}

// The BPMN keys that kinds and facts replaced are errors that show what to write.
TEST(Members, TheOldBpmnKeysShowTheFact)
{
    auto element = [](std::string_view key, std::string_view value) {
        return first_error("model {\n  t = task prop \"" + std::string(key) + "\" \""
            + std::string(value) + "\"\n}\n");
    };
    auto line = [](std::string_view key, std::string_view value) {
        return first_error("model {\n  a = task\n  b = task\n  a -> b prop \"" + std::string(key)
            + "\" \"" + std::string(value) + "\"\n}\n");
    };
    EXPECT_EQ(element("bpmn.loop", "parallel"),
        "\"bpmn.loop\" is the loop fact now: write loop parallel");
    EXPECT_EQ(element("bpmn.loop", "often"),
        "\"bpmn.loop\" is the loop fact now: write loop standard, loop parallel or loop "
        "sequential, or nothing "
        "for its default");
    EXPECT_EQ(element("bpmn.loopType", "Sometimes"),
        "\"bpmn.loopType\" is the loop fact now: write loop standard, loop parallel or loop "
        "sequential, or "
        "nothing for its default");
    EXPECT_EQ(element("bpmn.loopType", "None"),
        "\"bpmn.loopType\" is the loop fact now, and this is its default: remove it");
    EXPECT_EQ(element("bpmn.isForCompensation", "yes"),
        "\"bpmn.isForCompensation\" is the compensation fact now: write compensation true, or "
        "nothing for its "
        "default");
    EXPECT_EQ(line("bpmn.loop", "standard"),
        "\"bpmn.loop\" is the loop fact of an element now, not of a line: remove it");
    EXPECT_EQ(element("bpmn.loopType", "MultiInstanceSequential"),
        "\"bpmn.loopType\" is the loop fact now: write loop sequential");
    EXPECT_EQ(element("bpmn.eventDefinitions", "timerEventDefinition"),
        "\"bpmn.eventDefinitions\" is the trigger fact now: write trigger timer");
    // Several triggers, and their ids, keep what the exporter needs.
    EXPECT_EQ(element("bpmn.eventDefinitions", "timerEventDefinition#t1,messageEventDefinition"),
        "\"bpmn.eventDefinitions\" is the trigger fact now: write trigger multiple prop "
        "\"bpmn.triggers\" "
        "\"timer,message\" prop \"bpmn.definitionIds\" \"t1,\"");
    EXPECT_EQ(element("bpmn.parallelMultiple", "true"),
        "\"bpmn.parallelMultiple\" is the trigger fact now: write trigger parallelmultiple");
    EXPECT_EQ(element("bpmn.cancelActivity", "false"),
        "\"bpmn.cancelActivity\" is the interrupting fact now: write interrupting false");
    EXPECT_EQ(element("bpmn.isInterrupting", "true"),
        "\"bpmn.isInterrupting\" is the interrupting fact now, and this is its default: remove it");
    EXPECT_EQ(element("bpmn.isForCompensation", "true"),
        "\"bpmn.isForCompensation\" is the compensation fact now: write compensation true");
    EXPECT_EQ(element("bpmn.instantiate", "true"),
        "\"bpmn.instantiate\" is the instantiate fact now: write instantiate true");
    EXPECT_EQ(element("bpmn.eventGatewayType", "Parallel"),
        "\"bpmn.eventGatewayType\" is the parallel fact now: write parallel true");
    EXPECT_EQ(element("bpmn.isCollection", "true"),
        "\"bpmn.isCollection\" is the collection fact now: write collection true");
    EXPECT_EQ(element("bpmn.initiatingParticipantRef", "buyer"),
        "\"bpmn.initiatingParticipantRef\" is the initiator fact now: write initiator buyer");
    EXPECT_EQ(element("bpmn.triggeredByEvent", "true"),
        "\"bpmn.triggeredByEvent\" is the kind now: write the sub-process as a "
        "bpmn:eventsubprocess");
    EXPECT_EQ(element("bpmn.default", "f2"),
        "\"bpmn.default\" is the default fact of the line it names now: write default true on that "
        "line");
    EXPECT_EQ(element("bpmn.type", "userTask"),
        "\"bpmn.type\" is the element's kind now: write it as a bpmn:usertask");
    EXPECT_EQ(element("bpmn.type", "bpmn:exclusiveGateway"),
        "\"bpmn.type\" is the element's kind now: write it as a bpmn:exclusive");
    EXPECT_EQ(line("bpmn.condition", "ok"),
        "\"bpmn.condition\" is the condition fact now: write condition \"ok\"");
    EXPECT_EQ(line("bpmn.isDefault", "true"),
        "\"bpmn.isDefault\" is the default fact now: write default true");
    EXPECT_EQ(element("bpmn.isDefault", "true"),
        "\"bpmn.isDefault\" is the default fact of a line now, not of an element: remove it");
    EXPECT_EQ(line("bpmn.associationDirection", "Both"),
        "\"bpmn.associationDirection\" is the towards fact now: write towards both");
    EXPECT_EQ(line("bpmn.associationDirection", "Sideways"),
        "\"bpmn.associationDirection\" is the towards fact now: write towards target or towards "
        "both, or nothing "
        "for its default");
    EXPECT_EQ(line("bpmn.type", "messageFlow"),
        "\"bpmn.type\" is the line's kind now: write the line as -[bpmn:messageflow]->");
    EXPECT_EQ(line("bpmn.type", "sequenceFlow"),
        "\"bpmn.type\" is the line's kind now, and a plain -> is a sequence flow: remove it");
    // On a bpmn kind without the fact, the attribute is kept as written, as the importer keeps it.
    auto bpmn = [](std::string_view decl) {
        return first_error("use \"bpmn@^1\" as bpmn\nmodel {\n  " + std::string(decl) + "\n}\n");
    };
    EXPECT_EQ(bpmn("ah = bpmn:adhocsubprocess prop \"bpmn.triggeredByEvent\" \"true\""),
        "\"bpmn.triggeredByEvent\" is the kind of a sub-process now, and a bpmn:adhocsubprocess is "
        "not one: "
        "keep the attribute as prop \"bpmn.attr.triggeredByEvent\" \"true\"");
    EXPECT_EQ(bpmn("t = bpmn:task prop \"bpmn.triggeredByEvent\" \"false\""),
        "\"bpmn.triggeredByEvent\" is the kind of a sub-process now, and a bpmn:task is not one: "
        "remove it");
    EXPECT_EQ(bpmn("es = bpmn:eventsubprocess prop \"bpmn.triggeredByEvent\" \"true\""),
        "\"bpmn.triggeredByEvent\" is the kind now, and this is a bpmn:eventsubprocess: remove it");
    // An attribute the type does not have, or a key that was never one, is removed.
    EXPECT_EQ(bpmn("g = bpmn:exclusive prop \"bpmn.isForCompensation\" \"true\""),
        "\"bpmn.isForCompensation\" is the compensation fact now, and a bpmn:exclusive has none: "
        "remove it");
    EXPECT_EQ(bpmn("g = bpmn:exclusive prop \"bpmn.loop\" \"standard\""),
        "\"bpmn.loop\" is the loop fact now, and a bpmn:exclusive has none: remove it");
    // A kept attribute is no second spelling of a fact the kind has.
    EXPECT_EQ(bpmn("u = bpmn:usertask prop \"bpmn.attr.isForCompensation\" \"true\""),
        "\"bpmn.attr.isForCompensation\" is the compensation fact now: write compensation true");
    EXPECT_EQ(bpmn("s = bpmn:start prop \"bpmn.attr.isInterrupting\" \"true\""),
        "\"bpmn.attr.isInterrupting\" is the interrupting fact now, and this is its default: "
        "remove it");
    EXPECT_EQ(bpmn("ah = bpmn:adhocsubprocess prop \"bpmn.attr.triggeredByEvent\" \"true\""), "");
    // Only where the kind's facts say the attribute on its BPMN type, the rule the export follows.
    EXPECT_EQ(bpmn("s = bpmn:start prop \"bpmn.attr.cancelActivity\" \"false\""), "");
    EXPECT_EQ(bpmn("u = bpmn:usertask prop \"bpmn.attr.loopType\" \"Standard\""), "");
    EXPECT_EQ(bpmn("g = bpmn:exclusive prop \"bpmn.attr.default\" \"f9\""),
        "\"bpmn.attr.default\" is the default fact of the line it names now: write default true on "
        "that line");
    EXPECT_EQ(bpmn("n = bpmn:annotation\n  t = bpmn:task\n  n -[bpmn:association]-> t prop "
                   "\"bpmn.attr.associationDirection\" \"Both\""),
        "\"bpmn.attr.associationDirection\" is the towards fact now: write towards both");
    // What the export writes itself is not kept.
    EXPECT_EQ(bpmn("g = bpmn:exclusive prop \"bpmn.attr.name\" \"N\""),
        "\"bpmn.attr.name\" is what the BPMN export writes itself: write it as the name: g = "
        "bpmn:exclusive "
        "\"N\"");
    EXPECT_EQ(bpmn("a = bpmn:annotation\n  b = bpmn:task\n  a -[bpmn:association]-> b prop "
                   "\"bpmn.attr.name\" \"N\""),
        "\"bpmn.attr.name\" is what the BPMN export writes itself: write it as the line's label");
    // A plain line's type comes from its ends at export (a data association has no name).
    EXPECT_EQ(bpmn("a = bpmn:task\n  b = bpmn:task\n  a -> b prop \"bpmn.attr.name\" \"N\""),
        "\"bpmn.attr.name\" is what the BPMN export writes itself: remove it");
    // Where the export reads the key for something else, the kept spelling.
    EXPECT_EQ(bpmn("t = bpmn:task \"T\" prop \"bpmn.isExecutable\" \"true\""),
        "\"bpmn.isExecutable\" is read only on a pool, as its process's: write prop "
        "\"bpmn.attr.isExecutable\" "
        "\"true\"");
    EXPECT_EQ(bpmn("c = bpmn:catch \"C\" trigger timer prop \"bpmn.messageRef\" \"Q2\""),
        "\"bpmn.messageRef\" is read only with a message trigger, as its definition's: write prop "
        "\"bpmn.attr.messageRef\" \"Q2\"");
    EXPECT_EQ(bpmn("c = bpmn:catch \"C\" trigger message prop \"bpmn.messageRef\" \"Q2\""), "");
    // As the export reads triggers: a multiple one combines a message unless its list says not.
    EXPECT_EQ(bpmn("c = bpmn:catch \"C\" trigger multiple prop \"bpmn.messageRef\" \"Q2\""), "");
    EXPECT_EQ(
        bpmn("c = bpmn:catch \"C\" trigger multiple prop \"bpmn.triggers\" \"signal,timer\" prop "
             "\"bpmn.messageRef\" \"Q2\""),
        "\"bpmn.messageRef\" is read only with a message trigger, as its definition's: write prop "
        "\"bpmn.attr.messageRef\" \"Q2\"");
    EXPECT_EQ(
        bpmn("c = bpmn:catch \"C\" trigger timer prop \"bpmn.triggers\" \"message,timer\" prop "
             "\"bpmn.messageRef\" \"Q2\""),
        "\"bpmn.messageRef\" is read only with a message trigger, as its definition's: write prop "
        "\"bpmn.attr.messageRef\" \"Q2\"");
    EXPECT_EQ(bpmn("c = bpmn:catch \"C\" prop \"bpmn.messageRef\" \"Q2\""),
        "\"bpmn.messageRef\" is read only with a message trigger, as its definition's: write "
        "trigger "
        "message, or prop \"bpmn.attr.messageRef\" \"Q2\"");
    EXPECT_EQ(bpmn("c = bpmn:end \"C\" trigger none prop \"bpmn.messageRef\" \"Q2\""),
        "\"bpmn.messageRef\" is read only with a message trigger, as its definition's: write "
        "trigger "
        "message, or prop \"bpmn.attr.messageRef\" \"Q2\"");
    EXPECT_EQ(bpmn("e = end \"E\" prop \"bpmn.messageRef\" \"Q2\""),
        "\"bpmn.messageRef\" is read only with a message trigger, as its definition's: write prop "
        "\"bpmn.attr.messageRef\" \"Q2\"");
    EXPECT_EQ(bpmn("c = bpmn:catch \"C\" trigger parallelmultiple prop \"bpmn.triggers\" "
                   "\"signal,message\" prop "
                   "\"bpmn.messageRef\" \"Q2\""),
        "");
    EXPECT_EQ(bpmn("c = bpmn:catch \"C\" trigger multiple prop \"bpmn.triggers\" \"\" prop "
                   "\"bpmn.messageRef\" \"Q2\""),
        "");
    EXPECT_EQ(
        bpmn("c = bpmn:catch \"C\" trigger timer trigger message prop \"bpmn.messageRef\" \"Q2\""),
        "\"bpmn.messageRef\" is read only with a message trigger, as its definition's: write prop "
        "\"bpmn.attr.messageRef\" \"Q2\"");
    EXPECT_EQ(bpmn("a = bpmn:task\n  b = bpmn:task\n  a -> b prop \"bpmn.isExecutable\" \"true\""),
        "\"bpmn.isExecutable\" is read only on a pool, as its process's: write prop "
        "\"bpmn.attr.isExecutable\" \"true\"");
    EXPECT_EQ(bpmn("t = process prop \"bpmn.attr.id\" \"T1\""),
        "\"bpmn.attr.id\" is what the BPMN export writes itself: write prop \"bpmn.id\" \"T1\"");
    EXPECT_EQ(bpmn("t = process prop \"bpmn.id\" \"T0\" prop \"bpmn.attr.id\" \"T1\""),
        "\"bpmn.attr.id\" is what the BPMN export writes itself: remove it");
    EXPECT_EQ(bpmn("g = bpmn:group \"G\" prop \"bpmn.attr.categoryValueRef\" \"CV1\""),
        "\"bpmn.attr.categoryValueRef\" is what the BPMN export writes itself: remove it");
    // On the other types a BPMN attribute is the import's `bpmn.<name>`, which the export writes
    // back out: one spelling.
    EXPECT_EQ(bpmn("r = bpmn:receivetask \"Wait\" prop \"bpmn.attr.messageRef\" \"Msg\""),
        "\"bpmn.attr.messageRef\" is a BPMN attribute, which the BPMN import writes as prop "
        "\"bpmn.messageRef\": write prop \"bpmn.messageRef\" \"Msg\"");
    EXPECT_EQ(bpmn("t = bpmn:task prop \"bpmn.calledElement\" \"A\" prop "
                   "\"bpmn.attr.calledElement\" \"B\""),
        "\"bpmn.attr.calledElement\" is a BPMN attribute, which the BPMN import writes as prop "
        "\"bpmn.calledElement\": remove it");
    EXPECT_EQ(bpmn("t = bpmn:task prop \"bpmn.attr.vendor\" \"V\" prop "
                   "\"bpmn.attr.cancelActivity\" \"true\""),
        "");
    // Not where the export reads `bpmn.<name>` for something else, nor on a kind with no facts.
    EXPECT_EQ(bpmn("e = bpmn:catch \"T\" trigger timer prop \"bpmn.attr.messageRef\" \"M1\""), "");
    EXPECT_EQ(bpmn("t = bpmn:task prop \"bpmn.attr.isExecutable\" \"true\""), "");
    EXPECT_EQ(bpmn("s = start \"S\" prop \"bpmn.attr.isInterrupting\" \"false\""), "");
    // A kind declared on a kind from no library is the type the export gives its base.
    EXPECT_EQ(first_error("kind mystart = start { }\nmodel {\n  e = mystart \"E\" prop "
                          "\"bpmn.attr.messageRef\" \"M1\"\n}\n"),
        "");
    EXPECT_EQ(first_error("kind box = group { }\nmodel {\n  g = box \"G\" prop "
                          "\"bpmn.attr.categoryValueRef\" \"CV1\"\n}\n"),
        "\"bpmn.attr.categoryValueRef\" is what the BPMN export writes itself: remove it");
    // A name, a line's end or a group's categoryValueRef, whichever key holds it.
    EXPECT_EQ(bpmn("g = bpmn:exclusive \"Other\" prop \"bpmn.attr.name\" \"N\""),
        "\"bpmn.attr.name\" is what the BPMN export writes itself: remove it");
    EXPECT_EQ(bpmn("g = bpmn:group \"G\" prop \"bpmn.categoryValueRef\" \"CV1\""),
        "\"bpmn.categoryValueRef\" is what the BPMN export writes itself: remove it");
    EXPECT_EQ(bpmn("g = group \"G\" prop \"bpmn.attr.categoryValueRef\" \"CV1\""),
        "\"bpmn.attr.categoryValueRef\" is what the BPMN export writes itself: remove it");
    EXPECT_EQ(bpmn("a = bpmn:task\n  b = bpmn:task\n  a -> b prop \"bpmn.sourceRef\" \"zz\""),
        "\"bpmn.sourceRef\" is what the BPMN export writes itself: remove it");
    EXPECT_EQ(bpmn("d = bpmn:dataobject\n  t = bpmn:task\n  d -[bpmn:dataassociation]-> t prop "
                   "\"bpmn.attr.name\" "
                   "\"DA\""),
        "\"bpmn.attr.name\" is what the BPMN export writes itself: remove it");
    // A message flow's message fact is the messageRef the export writes.
    EXPECT_EQ(bpmn("p = bpmn:pool { a = bpmn:task }\n  q = bpmn:pool { b = bpmn:task }\n  m = "
                   "bpmn:message\n  "
                   "p.a -[bpmn:messageflow]-> q.b message m prop \"bpmn.attr.messageRef\" \"M9\""),
        "\"bpmn.attr.messageRef\" is what the BPMN export writes itself: remove it");
    EXPECT_EQ(bpmn("p = bpmn:pool { a = bpmn:task }\n  q = bpmn:pool { b = bpmn:task }\n  m = "
                   "bpmn:message\n  "
                   "p.a -[bpmn:messageflow]-> q.b message m prop \"bpmn.messageRef\" \"M9\""),
        "\"bpmn.messageRef\" is what the message fact says: remove it");
    EXPECT_EQ(
        bpmn("c = bpmn:callactivity calls usertask prop \"bpmn.attr.calledElement\" \"Other\""),
        "\"bpmn.attr.calledElement\" is what the BPMN export writes itself: write prop "
        "\"bpmn.calledElement\" "
        "\"Other\"");
    // The BPMN type is the one `bpmn.element` names, as the export reads it.
    EXPECT_EQ(bpmn("d = bpmn:dataobject prop \"bpmn.element\" \"dataObject\" prop "
                   "\"bpmn.attr.isCollection\" \"true\""),
        "\"bpmn.attr.isCollection\" is the collection fact now: write collection true");
    EXPECT_EQ(bpmn("d = bpmn:dataobject prop \"bpmn.attr.isCollection\" \"true\""), "");
    EXPECT_EQ(bpmn("a = process\n  b = process\n  a -> b prop \"bpmn.attr.sourceRef\" \"zz\""),
        "\"bpmn.attr.sourceRef\" is what the BPMN export writes itself: remove it");
    EXPECT_EQ(bpmn("a = bpmn:task\n  b = bpmn:task\n  a -> b prop \"bpmn.attr.targetRef\" \"zz\""),
        "\"bpmn.attr.targetRef\" is what the BPMN export writes itself: remove it");
    EXPECT_EQ(first_error("use \"bpmn@^1\" as flow\nmodel {\n  s = flow:subprocess prop "
                          "\"bpmn.triggeredByEvent\" "
                          "\"true\"\n}\n"),
        "\"bpmn.triggeredByEvent\" is the kind now: write the sub-process as a "
        "flow:eventsubprocess");
    // The messages name the kind as the document's alias does, through a declared kind too.
    EXPECT_EQ(
        first_error(
            "use \"bpmn@^1\" as flow\nkind gate = flow:exclusive { }\nmodel {\n  g = gate prop "
            "\"bpmn.instantiate\" \"true\"\n}\n"),
        "\"bpmn.instantiate\" is the instantiate fact now, and a flow:exclusive has none: remove "
        "it");
    EXPECT_EQ(bpmn("s = bpmn:subprocess prop \"bpmn.triggeredByEvent\" \"true\""),
        "\"bpmn.triggeredByEvent\" is the kind now: write the sub-process as a "
        "bpmn:eventsubprocess");
    EXPECT_EQ(bpmn("u = bpmn:usertask prop \"bpmn.isForCompensation\" \"true\""),
        "\"bpmn.isForCompensation\" is the compensation fact now: write compensation true");
    EXPECT_EQ(bpmn("r = bpmn:receivetask prop \"bpmn.instantiate\" \"true\""),
        "\"bpmn.instantiate\" is the instantiate fact now: write instantiate true");
    // What a trigger names is not a fact yet: a conditional event's condition stays a property.
    EXPECT_EQ(first_error("model {\n  e = event prop \"bpmn.condition\" \"stock < 10\"\n}\n"), "");
    EXPECT_EQ(element("bpmn.timer", "timeDuration=PT5M"), "");
}

// The BPMN importer writes none of the keys lowering retires; each of them is an error, whatever
// its value (a conditional event's bpmn.condition only on a line).
TEST(Members, EveryRetiredBpmnKeyIsAnError)
{
    for (std::string_view name : library::bpmn_retired_properties()) {
        std::string key = "bpmn." + std::string(name);
        SCOPED_TRACE(key);
        std::string on_line = first_error(
            "model {\n  a = task\n  b = task\n  a -> b prop \"" + key + "\" \"x\"\n}\n");
        EXPECT_TRUE(on_line.starts_with("\"" + key + "\" ")) << on_line;
        if (name == "condition") {
            continue;
        }
        std::string on_element = first_error("model {\n  t = task prop \"" + key + "\" \"x\"\n}\n");
        EXPECT_TRUE(on_element.starts_with("\"" + key + "\" ")) << on_element;
        // Each key has a message of its own, not the one for a key added to the list without one.
        for (const auto& message : { on_line, on_element }) {
            EXPECT_FALSE(message.ends_with("of the bpmn library now: remove it")) << message;
        }
    }
}

// A bpmn.element the kind cannot be is a warning: the export writes the kind's own type.
TEST(Members, ABpmnElementTheKindCannotBeIsAWarning)
{
    auto r = parse(
        "use \"bpmn@^1\" as bpmn\nmodel {\n  t = bpmn:throw prop \"bpmn.element\" \"userTask\"\n"
        "  i = bpmn:throw prop \"bpmn.element\" \"implicitThrowEvent\"\n"
        "  e = bpmn:throw prop \"bpmn.element\" \"\"\n"
        "  s = process prop \"bpmn.element\" \"userTask\"\n}\n");
    ASSERT_EQ(r.diagnostics.size(), 2u);
    EXPECT_EQ(r.diagnostics[0].severity, Severity::Warning);
    EXPECT_EQ(r.diagnostics[0].message,
        "\"bpmn.element\" says a userTask, which a bpmn:throw is not: the BPMN export writes "
        "intermediateThrowEvent; remove it");
    EXPECT_EQ(r.diagnostics[1].severity, Severity::Warning);
    EXPECT_EQ(r.diagnostics[1].message,
        "\"bpmn.element\" is read only on a kind of the bpmn library: write s as a bpmn:usertask");
}

TEST(Members, OnNamesAnotherElementThatExists)
{
    EXPECT_NE(first_error("model {\n  e = event on nowhere\n}\n"), "");
    EXPECT_EQ(first_error("model {\n  e = event on e\n}\n"),
        "An element cannot be attached to itself or to what it contains");
    EXPECT_EQ(first_error("model {\n  e = event on e.x {\n    x = task\n  }\n}\n"),
        "An element cannot be attached to itself or to what it contains");
    EXPECT_NE(first_error("model {\n  a = task on b\n  b = task on a\n}\n").find("is attached to"),
        std::string::npos);
    ParseResult twice = parse("model {\n  a = task\n  b = task\n  e = event on a on b\n}\n");
    EXPECT_FALSE(twice.diagnostics.empty());
}

TEST(Members, OnTakesItsNameFromItsOwnLine)
{
    ParseResult r = parse("model {\n  ship = task\n  e = event on\n  ship -> e\n}\n");
    ASSERT_EQ(errors(r).size(), 1u);
    EXPECT_EQ(
        errors(r)[0], "`on` names the element this one is attached to, on the same line: on ship");
    for (const auto& d : r.diagnostics) {
        if (d.severity == Severity::Error) {
            EXPECT_EQ(d.line, 3);
        }
    }
    EXPECT_FALSE(r.model.elements.find("e")->on);
    EXPECT_EQ(r.model.relationships.size(), 1u);
}

TEST(Members, BelongWhereTheyMeanSomething)
{
    EXPECT_NE(first_error("model {\n  a = class multiplicity \"1\" \"2\"\n}\n"), "");
    EXPECT_NE(first_error("model {\n  a = class\n  b = class\n  a -> b attribute \"x\"\n}\n")
                  .find("A line has no compartments"),
        std::string::npos);
    EXPECT_NE(
        first_error("model {\n  a = class\n  b = class\n  a -> b on a\n}\n").find("not to a line"),
        std::string::npos);
    EXPECT_NE(
        first_error("model {\n  a = class\n  b = class\n  a -> b on\n}\n").find("not to a line"),
        std::string::npos);
}

TEST(Members, TheWordsStayNamesWhereANameIsWritten)
{
    // A line start followed by `=`, `.` or an arrow is a declaration or a line, not a clause.
    ParseResult r = parse("model {\n  attribute = class\n  method = class\n  on = class\n"
                          "  attribute -> method\n  on.x -> method\n}\n");
    EXPECT_EQ(r.model.elements.size(), 3u);
    EXPECT_EQ(r.model.relationships.size(), 1u);
}

TEST(Members, AnInspectorEditChangesOnlyItsClause)
{
    Element order = *parse(kSource).model.elements.find("order");
    order.compartments[0].lines[1] = "- total: Decimal";
    add_compartment_line(order, "method", "+ cancel()");
    auto r = patched(kSource, op::UpdateElement { order });
    EXPECT_TRUE(r.minimal);
    EXPECT_NE(r.source.find(
                  "    attribute \"- id: UUID\"  // the key\n    attribute \"- total: Decimal\"\n"
                  "    method \"+ place()\"\n    method \"+ cancel()\"\n"),
        std::string::npos)
        << r.source;

    Element late = *parse(kSource).model.elements.find("flow.late");
    late.on.reset();
    EXPECT_NE(
        patched(kSource, op::UpdateElement { late }).source.find("    late = event \"2 days\"\n"),
        std::string::npos);

    Element ship = *parse(kSource).model.elements.find("flow.ship");
    ship.on = "order";
    EXPECT_NE(patched(kSource, op::UpdateElement { ship })
                  .source.find("    ship = task \"Ship\" on order\n"),
        std::string::npos);
}

TEST(Members, TheOperationsCheckOn)
{
    Model model = parse(kSource).model;
    Element ship = *model.elements.find("flow.ship");
    ship.on = "flow.late";
    EXPECT_TRUE(test::contains(test::apply_error(model, op::UpdateElement { ship }),
        "is attached to \"flow.ship\" already"));
    ship.on = "nowhere";
    EXPECT_TRUE(test::contains(test::apply_error(model, op::UpdateElement { ship }), "not found"));
    Element flow = *model.elements.find("flow");
    flow.on = "flow.ship";
    EXPECT_TRUE(test::contains(
        test::apply_error(model, op::UpdateElement { flow }), "to what it contains"));
}

TEST(Members, ANewClauseGoesOnTheHeadAndANewMemberUnderTheLast)
{
    Element order = *parse(kSource).model.elements.find("order");
    order.tags.push_back("core");
    add_compartment_line(order, "attribute", "- note: String");
    auto r = patched(kSource, op::UpdateElement { order });
    EXPECT_NE(
        r.source.find(
            "  order = class \"Order\" tag \"core\"\n    attribute \"- id: UUID\"  // the key\n"
            "    attribute \"- total: Money\"\n    method \"+ place()\"\n"
            "    attribute \"- note: String\"\n"),
        std::string::npos)
        << r.source;
}

TEST(Members, RenamingTheHostRewritesOn)
{
    ParseResult parsed = parse(kSource);
    auto op = test::ok(editor::change_element_id_operation(parsed, "flow.ship", "send"));
    ASSERT_TRUE(op);
    auto r = patched(kSource, *op);
    EXPECT_NE(r.source.find("late = event \"2 days\" on send"), std::string::npos) << r.source;
    EXPECT_EQ(r.model.elements.find("flow.late")->on, std::optional<ElementId>("flow.send"));
}

TEST(Members, RemovingTheHostRemovesWhatSitsOnIt)
{
    auto r = patched(kSource, op::RemoveElement { "flow.ship" });
    EXPECT_FALSE(r.model.elements.contains("flow.late"));
    EXPECT_EQ(r.source.find("late"), std::string::npos) << r.source;
    EXPECT_EQ(removed_with(parse(kSource).model, "flow"),
        (std::vector<ElementId> { "flow", "flow.late", "flow.ship" }));
}

TEST(Members, ANewMemberLeavesALineCommentWhereItWas)
{
    const std::string commented
        = "model {\n  a = class \"A\"  // c\n    attribute \"x\"  // the key\n}\n";
    Element a = *parse(commented).model.elements.find("a");
    add_compartment_line(a, "attribute", "y");
    EXPECT_EQ(patched(commented, op::UpdateElement { a }).source,
        "model {\n  a = class \"A\"  // c\n    attribute \"x\"  // the key\n    attribute "
        "\"y\"\n}\n");
    const std::string bare = "model {\n  a = class \"A\"  // c\n}\n";
    a = *parse(bare).model.elements.find("a");
    set_compartment_lines(a, "method", { "m()" });
    EXPECT_EQ(patched(bare, op::UpdateElement { a }).source,
        "model {\n  a = class \"A\"  // c\n    method \"m()\"\n}\n");
}

// Edits that both delete member lines and add members, or move a body's `{`, stay disjoint.
TEST(Members, MemberEditsWithBodiesAndLineEndings)
{
    auto members = [](const std::string& source, std::vector<std::string> attributes,
                       std::vector<std::string> methods) {
        Element a = *parse(source).model.elements.find("a");
        set_compartment_lines(a, "attribute", std::move(attributes));
        set_compartment_lines(a, "method", std::move(methods));
        return patched(source, op::UpdateElement { a }).source;
    };
    EXPECT_EQ(members("model {\n  a = class \"A\"\n    attribute \"x\"\n    attribute \"z\"\n  b = "
                      "class\n}\n",
                  { "y" }, { }),
        "model {\n  a = class \"A\"\n    attribute \"y\"\n  b = class\n}\n");
    EXPECT_EQ(members("model {\n  a = class \"A\"\n    attribute \"x\"\n    method \"m()\" {\n    "
                      "p = port\n  }\n}\n",
                  { "x", "y" }, { }),
        "model {\n  a = class \"A\"\n    attribute \"x\"\n    attribute \"y\" {\n    p = port\n  "
        "}\n}\n");
    EXPECT_EQ(members("model {\n  a = class \"A\"\n    attribute \"x\" {\n    p = port\n  }\n}\n",
                  { "y", "z" }, { }),
        "model {\n  a = class \"A\"\n    attribute \"y\"\n    attribute \"z\" {\n    p = port\n  "
        "}\n}\n");
    // A `//` in a string is not a comment: the `{` still moves up.
    EXPECT_EQ(
        members("model {\n  a = class \"http://x\"\n    attribute \"x\" {\n    p = port\n  }\n}\n",
            { }, { }),
        "model {\n  a = class \"http://x\" {\n    p = port\n  }\n}\n");
    // Windows line endings.
    EXPECT_EQ(
        members(
            "model {\r\n  a = class \"A\"\r\n    attribute \"x\"\r\n    method \"m()\"\r\n}\r\n",
            { }, { "m()" }),
        "model {\r\n  a = class \"A\"\r\n    method \"m()\"\r\n}\r\n");
    EXPECT_EQ(
        members(
            "model {\r\n  a = class \"A\"\r\n    attribute \"x\" {\r\n    p = port\r\n  }\r\n}\r\n",
            { }, { }),
        "model {\r\n  a = class \"A\" {\r\n    p = port\r\n  }\r\n}\r\n");
    // A `{` does not move onto a line a comment ends, also when it ends a block string's last line.
    EXPECT_EQ(members("// top\nmodel {\n  a = class \"A\"  // keep\n    attribute \"x\"\n    "
                      "method \"m()\" {\n"
                      "    p = port\n  }\n}\n",
                  { }, { }),
        "// top\nmodel {\n  a = class \"A\"  // keep\n  {\n    p = port\n  }\n}\n");
    EXPECT_EQ(
        members("model {\n  a = class \"A\" description \"\"\"\n    one\n    two\"\"\"  // keep\n"
                "    attribute \"x\" {\n    p = port\n  }\n}\n",
            { }, { }),
        "model {\n  a = class \"A\" description \"\"\"\n    one\n    two\"\"\"  // keep\n  {\n"
        "    p = port\n  }\n}\n");
    // A comment after the body's `{` stays there, and a new member goes before the `{`.
    EXPECT_EQ(members("model {\n  a = class \"A\" { // c\n    p = port\n  }\n}\n", { "x" }, { }),
        "model {\n  a = class \"A\"\n    attribute \"x\" { // c\n    p = port\n  }\n}\n");
    EXPECT_EQ(
        members("model {\n  a = class \"A\"\n    attribute \"y\" { // c\n    p = port\n  }\n}\n",
            { "y", "x" }, { }),
        "model {\n  a = class \"A\"\n    attribute \"y\"\n    attribute \"x\" { // c\n    p = "
        "port\n  }\n}\n");
    // Clauses on lines of their own that are not members.
    const std::string tagged = "model {\n  t = task\n  a = event \"A\"\n    tag \"x\"\n    on t "
                               "{\n    p = port\n  }\n}\n";
    Element a = *parse(tagged).model.elements.find("a");
    a.tags.clear();
    a.on.reset();
    EXPECT_EQ(patched(tagged, op::UpdateElement { a }).source,
        "model {\n  t = task\n  a = event \"A\" {\n    p = port\n  }\n}\n");
}

TEST(Members, RemovingAMemberTakesItsLine)
{
    Element order = *parse(kSource).model.elements.find("order");
    set_compartment_lines(order, "method", { });
    auto r = patched(kSource, op::UpdateElement { order });
    EXPECT_NE(r.source.find("    attribute \"- total: Money\"\n  line = class"), std::string::npos)
        << r.source;

    const std::string with_body
        = "model {\n  a = class \"A\"\n    attribute \"x\"\n    method \"m()\" {\n"
          "    p = port\n  }\n}\n";
    Element a = *parse(with_body).model.elements.find("a");
    a.compartments.clear();
    r = patched(with_body, op::UpdateElement { a });
    EXPECT_EQ(r.source, "model {\n  a = class \"A\" {\n    p = port\n  }\n}\n");
}

TEST(Members, DeletingATaskWithWhatSitsOnItInEitherOrder)
{
    Model model = parse(kSource).model;
    for (const auto& order :
        { std::vector<ElementId> { "flow.ship", "flow.late" }, { "flow.late", "flow.ship" } }) {
        auto op = editor::delete_operation(model, { order, { } });
        ASSERT_TRUE(op);
        auto r = test::apply_ok(model, *op);
        EXPECT_FALSE(r.model.elements.contains("flow.ship"));
        EXPECT_FALSE(r.model.elements.contains("flow.late"));
        // Undo puts back both, the event on its task (a batch's undo may change their order).
        Model back = test::apply_ok(r.model, r.inverse).model;
        ASSERT_TRUE(back.elements.contains("flow.ship"));
        EXPECT_EQ(*back.elements.find("flow.late"), *model.elements.find("flow.late"));
    }
    // Removing the task alone, undo keeps the order the two were declared in.
    auto r = test::apply_ok(model, op::RemoveElement { "flow.ship" });
    EXPECT_EQ(print(test::apply_ok(r.model, r.inverse).model), print(model));
}

TEST(Members, UndoPutsBackAChildListedBeforeItsParent)
{
    // A model from JSON may list a child before its parent.
    Model model;
    Element c = make_element("g.c", "task");
    c.parent = "g";
    Element g = make_element("g", "system");
    Element ev = make_element("g.ev", "event");
    ev.parent = "g";
    ev.on = "g.c";
    model.elements.set(c.id, c);
    model.elements.set(g.id, g);
    model.elements.set(ev.id, ev);
    auto r = test::apply_ok(model, op::RemoveElement { "g" });
    Model back = test::apply_ok(r.model, r.inverse).model;
    EXPECT_EQ(back.elements.size(), 3u);
    EXPECT_EQ(*back.elements.find("g.ev"), ev);
}

TEST(Members, AddingAnElementChecksItsOn)
{
    Model model = parse(kSource).model;
    Element e = make_element("flow.x", "event");
    e.parent = "flow";
    e.on = "nowhere";
    EXPECT_TRUE(test::contains(test::apply_error(model, op::AddElement { e }), "not found"));
    e.on = "flow.x";
    EXPECT_TRUE(
        test::contains(test::apply_error(model, op::AddElement { e }), "to what it contains"));
}

TEST(Members, RemovedWithEndsOnALoopReadFromJson)
{
    Model model = parse("model {\n  a = task\n  b = task\n}\n").model;
    Element a = *model.elements.find("a");
    Element b = *model.elements.find("b");
    a.on = "b";
    b.on = "a"; // no operation allows this; JSON can say it
    model.elements.set("a", a);
    model.elements.set("b", b);
    EXPECT_EQ(removed_with(model, "a"), (std::vector<ElementId> { "a", "b" }));
}

TEST(Members, UndoReportsAParentLoopReadFromJson)
{
    // No operation makes a parent loop; JSON can. Removing one of it works, and undo says why it
    // cannot put the loop back, with or without something attached to it.
    for (bool attached : { false, true }) {
        Model model;
        Element x = make_element("x", "system");
        Element y = make_element("y", "system");
        x.parent = "y";
        y.parent = "x";
        model.elements.set(x.id, x);
        model.elements.set(y.id, y);
        if (attached) {
            Element ev = make_element("ev", "event");
            ev.on = "x";
            model.elements.set(ev.id, ev);
        }
        auto r = test::apply_ok(model, op::RemoveElement { "x" });
        EXPECT_TRUE(r.model.elements.empty());
        EXPECT_TRUE(test::contains(test::apply_error(r.model, r.inverse), "not found")) << attached;
    }
}

} // namespace members_test
