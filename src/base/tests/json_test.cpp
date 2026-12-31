#include "diadraw/base/json.hpp"

#include <cmath>

#include "diadraw/base/text.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace base_json_test {

using namespace dd;

TEST(Json, ConvertsAsJavaScriptDoes)
{
    auto j = Json::parse(R"({"list":[1,null,[2,3]],"empty":[],"one":[5],"obj":{},"name":"x",)"
                         R"("n":0,"no":false})");
    ASSERT_TRUE(j.ok());
    EXPECT_EQ(j->get("list")->js_string(), "1,,2,3");
    EXPECT_EQ(j->get("obj")->js_string(), "[object Object]");
    EXPECT_EQ(js_string(j->get("missing")), "undefined");
    EXPECT_EQ(j->get("empty")->js_number(), 0);
    EXPECT_EQ(j->get("one")->js_number(), 5);
    EXPECT_TRUE(std::isnan(j->get("obj")->js_number()));
    EXPECT_TRUE(std::isnan(js_number(j->get("missing"))));
    EXPECT_FALSE(j->get("n")->js_truthy());
    EXPECT_FALSE(j->get("no")->js_truthy());
    EXPECT_FALSE(Json(std::nan("")).js_truthy());
    EXPECT_TRUE(j->get("obj")->js_truthy());
    EXPECT_FALSE(js_truthy(j->get("missing")));
    EXPECT_EQ(j->string_at("name"), "x");
    EXPECT_EQ(j->string_at("n"), "");
    EXPECT_EQ(j->string_at("missing"), "");
}

TEST(Json, ParsesAndPrintsKeepingMemberOrder)
{
    auto j = Json::parse(R"({"b":1,"a":[true,false,null,"x\né"],"c":{"z":0.5,"y":-2}})");
    ASSERT_TRUE(j.ok());
    EXPECT_TRUE((j->dump()
        == "{\"b\":1,\"a\":[true,false,null,\"x\\n\xC3\xA9\"],\"c\":{\"z\":0.5,\"y\":-2}}"));
    EXPECT_TRUE((j->dump_sorted()
        == "{\"a\":[true,false,null,\"x\\n\xC3\xA9\"],\"b\":1,\"c\":{\"y\":-2,\"z\":0.5}}"));
}

TEST(Json, EqualityIgnoresMemberOrder)
{
    EXPECT_TRUE((*Json::parse(R"({"a":1,"b":2})") == *Json::parse(R"({"b":2,"a":1})")));
    EXPECT_FALSE(*Json::parse("[1,2]") == *Json::parse("[2,1]"));
}

TEST(Json, PrintsPlainNumbersWithoutAnExponent)
{
    EXPECT_EQ(plain_number(0), "0");
    EXPECT_EQ(plain_number(-0.5), "-0.5");
    EXPECT_EQ(plain_number(123456789012345680000.0), "123456789012345680000");
    EXPECT_EQ(plain_number(1e21), "1000000000000000000000");
    EXPECT_EQ(plain_number(-1.25e22), "-12500000000000000000000");
    EXPECT_EQ(plain_number(0.000001), "0.000001");
    EXPECT_EQ(plain_number(1e-7), "0.0000001");
    EXPECT_EQ(plain_number(-1.5e-8), "-0.000000015");
    // Every digit is kept, at both ends of what a double holds.
    for (const double d : { 1.7976931348623157e308, -1.7976931348623157e308,
             2.2250738585072014e-308, 5e-324, 5.551115123125783e-17, 1.2345678901234567e21 }) {
        const std::string text = plain_number(d);
        EXPECT_EQ(text.find('e'), std::string::npos) << text;
        double back = 0;
        const auto read = from_chars_double(text.data(), text.data() + text.size(), back);
        EXPECT_EQ(read.ptr, text.data() + text.size()) << text;
        EXPECT_EQ(back, d) << text;
    }
}

TEST(Json, PrintsNumbersAsJavaScriptDoes)
{
    EXPECT_TRUE(format_number(3) == "3");
    EXPECT_TRUE(format_number(-0.0) == "0");
    EXPECT_TRUE(format_number(0.1) == "0.1");
    EXPECT_TRUE(format_number(1e21) == "1e+21");
    EXPECT_TRUE(format_number(1e-7) == "1e-7");
    EXPECT_TRUE(format_number(123.456) == "123.456");
    EXPECT_EQ(js_number_string(0.00001), "0.00001");
    EXPECT_EQ(js_number_string(1e-7), "1e-7");
    EXPECT_EQ(js_number_string(123456789012345680000.0), "123456789012345680000");
    EXPECT_EQ(js_number_string(-1.5e300), "-1.5e+300");
    // Whole numbers, on both sides of 2^53, where doubles stop holding every one.
    EXPECT_EQ(js_number_string(-0.0), "0");
    EXPECT_EQ(js_number_string(-1), "-1");
    EXPECT_EQ(js_number_string(1200), "1200");
    EXPECT_EQ(js_number_string(-9007199254740991.0), "-9007199254740991");
    EXPECT_EQ(js_number_string(9007199254740992.0), "9007199254740992");
    EXPECT_EQ(js_number_string(9007199254740994.0), "9007199254740994");
    EXPECT_EQ(js_number_string(std::nan("")), "NaN");
    EXPECT_EQ(js_round(-2.5), -2);
    EXPECT_EQ(js_round(2.5), 3);
    EXPECT_EQ(js_round(0.49999999999999994), 0);
}

TEST(Json, DecodesSurrogatePairs)
{
    auto j = Json::parse(R"("😀")");
    ASSERT_TRUE(j.ok());
    EXPECT_TRUE(j->as_string() == "\xF0\x9F\x98\x80");
}

TEST(Json, RejectsMalformedInputWithAnOffset)
{
    for (const char* bad : { "{", "[1,]", "{\"a\" 1}", "tru", "\"abc", "1 2" }) {
        auto j = Json::parse(bad);
        EXPECT_FALSE(j.ok());
    }
    EXPECT_TRUE(dd::test::contains(Json::parse("[1,]").error().message, "offset"));
}

TEST(ModelJSON, AModelSurvivesARoundTripOrderAndOptionalFieldsIncluded)
{
    Model m;
    auto shop = make_element("shop", "system", "Shop");
    shop.style = Style { { "fill", "#dae8fc" }, { "rounded", "1" } };
    shop.properties.set("owner", "Ann");
    m.elements.set("shop", shop);
    m.elements.set("db", make_element("db", "database", { }, "shop"));
    m.elements.set("shop.api", make_element("shop.api", "port", { }, "shop"));
    auto r = make_relationship("r1", { "shop.api" }, { "db" }, "writes");
    r.kind = "uml:inherits";
    m.relationships.set("r1", r);
    m.groups.set("g", Group { "g", "Group", { } });
    View v = make_view("v", "shop");
    v.layout = { "layered", Direction::Right, 40.0 };
    v.hints = { PinHint { "db", Placement::LeftOf, "shop" }, PinAtHint { "db", 1.5, 2, 100, { } },
        RouteHint { "r1", { { 1, 2 }, { 3, 4 } }, Point { 1, 0.5 }, { } },
        AlignHint { { "a", "b" }, Axis::Vertical }, OrderHint { { "x" } } };
    m.views.set("v", v);
    m.scenarios.set("login",
        Scenario { "login", "Log in",
            {
                SequenceMessage {
                    .from = "shop", .to = "db", .label = "q", .style = MessageStyle::Async },
                SequenceActivation { false, "db" },
                SequenceNote { NotePosition::Right, { "db" }, "n" },
                SequenceDivider { },
                SequenceDelay { "5 min" },
                SequenceRef { { "shop", "db" }, "Logout" },
                SequenceFrame { FrameKind::Loop,
                    { FrameSection { "each",
                        { SequenceMessage {
                            .from = "db", .to = "shop", .style = MessageStyle::Reply } } } } },
            } });
    View steps = make_view("steps");
    steps.include.clear();
    steps.scenario = "login";
    steps.autonumber = true;
    m.views.set("steps", steps);
    m.libraries = std::vector<LibraryUse> { { "aws-icons", "^1", "aws" } };

    auto text = to_json(m).dump();
    auto parsed = Json::parse(text);
    ASSERT_TRUE(parsed.ok());
    auto back = model_from_json(*parsed);
    ASSERT_TRUE(back.ok()) << (back.ok() ? "" : back.error().message);
    EXPECT_TRUE(*back == m);
    EXPECT_TRUE(to_json(*back).dump() == text);
}

TEST(ModelJSON, ReadsTheTypeScriptShapeWithDefaultsForWhatJSONLeavesOut)
{
    auto j = Json::parse(R"({"elements":{"a":{"id":"a","kind":"process"}},
    "relationships":{},"groups":{},"views":{"v":{"id":"v","layout":{"algorithm":"fixed"}}}})");
    ASSERT_TRUE(j.ok());
    auto m = model_from_json(*j);
    ASSERT_TRUE(m.ok());
    EXPECT_TRUE(m->elements.find("a")->name == "a");
    EXPECT_TRUE((m->views.find("v")->include == std::vector<std::string> { "*" }));
    EXPECT_TRUE(m->views.find("v")->layout.direction == Direction::Down);
}

TEST(ModelJSON, NamesTheProblemInMalformedInput)
{
    auto j = Json::parse(R"({"elements":{"a":{"id":"a","kind":3}}})");
    auto m = model_from_json(*j);
    ASSERT_FALSE(m.ok());
    EXPECT_TRUE(dd::test::contains(m.error().message, "\"kind\" must be a string"));

    auto op = operation_from_json(*Json::parse(R"({"type":"explode"})"));
    ASSERT_FALSE(op.ok());
    EXPECT_TRUE(dd::test::contains(op.error().message, "unknown type"));

    op = operation_from_json(*Json::parse(R"({"type":"setAutonumber","view":"v"})"));
    ASSERT_FALSE(op.ok());
    EXPECT_TRUE(dd::test::contains(op.error().message, "needs \"autonumber\""));
}

TEST(ModelJSON, RefusesAViewWithStepsAndNamesAScenarioByItsLastPart)
{
    // Steps moved from views into scenarios; an old view's steps are refused, not dropped.
    auto old = Json::parse(R"({"elements":{},"relationships":{},"groups":{},
    "views":{"v":{"id":"v","sequence":[{"type":"message","from":"a","to":"b"}]}}})");
    ASSERT_TRUE(old.ok());
    auto m = model_from_json(*old);
    ASSERT_FALSE(m.ok());
    EXPECT_TRUE(dd::test::contains(m.error().message, "steps live in a scenario"))
        << m.error().message;

    auto s = scenario_from_json(*Json::parse(R"({"id":"shop.buy"})"));
    ASSERT_TRUE(s.ok());
    EXPECT_EQ(s->name, "buy");
}

TEST(ModelJSON, EveryOperationSurvivesARoundTrip)
{
    std::vector<Operation> ops {
        op::AddElement { make_element("a", "process") },
        op::RemoveElement { "a" },
        op::RenameElement { "a", "A" },
        op::AddRelationship { make_relationship("r", { "a" }, { "b.p" }) },
        op::RemoveRelationship { "r" },
        op::ReconnectRelationship { "r", { "a" }, { "c.p" }, { } },
        op::ReconnectRelationship {
            "a->b", { "a" }, { "c" }, { { "a->b", "a->c" }, { "a->c", "a->c#2" } } },
        op::SetRelationshipLabel { "r", std::nullopt },
        op::SetRelationshipLabel { "r", "x" },
        op::AddGroup { { "g", "G", "h" } },
        op::RemoveGroup { "g" },
        op::AddView { make_view("v") },
        op::RemoveView { "v" },
        op::RenameView { "v", "w" },
        op::ReplaceView { make_view("v", "a") },
        op::SetLayout { "v", { "layered", Direction::Up, { } } },
        op::SetSelectors { "v", { "**", "a", "kind:db tag:x" }, { "tag:y" } },
        op::SetSelectors { "v", { }, { } },
        op::SetViewOf { "v", "a", std::nullopt },
        op::SetViewOf { "v", std::nullopt, "login" },
        op::SetViewOf { "v", std::nullopt, std::nullopt },
        op::SetAutonumber { "v", true },
        op::SetAutonumber { "v", false },
        op::AddHint { "v", OrderHint { { "a" } }, 2 },
        op::AddHint { "v", OrderHint { { "a" } }, { } },
        op::RemoveHint { "v", 0 },
        op::ReplaceHint {
            "v", 1, RouteHint { "pay", { { 10, 20 } }, Point { 1, 0.5 }, std::nullopt } },
        op::AddDecoration {
            "v", Decoration { DecorationKind::Note, "memo", "Hi", Placement::Below, "a" }, 1 },
        op::AddDecoration { "v", Decoration { DecorationKind::Legend }, { } },
        op::RemoveDecoration { "v", 2 },
        op::ReplaceDecoration { "v", 0,
            Decoration { DecorationKind::Text, { }, "T", { }, { }, { }, Point { 10, -20 } } },
        op::UseLibrary { { "bpmn", "*", "bpmn" }, { } },
        op::UnuseLibrary { "bpmn" },
        op::RenameLibrary { "bpmn", "b" },
        op::SetLibraryRange { "bpmn", "^1.2" },
        op::AddImport { "people.draw" },
        op::RemoveImport { "people.draw" },
        op::ChangeElementId {
            "a.b", "a.c", { { "a.b->d", "a.c->d" } }, { { "a.b.g", "a.c.g" } }, "C" },
        op::MoveElement { "a.b", "e", "e.f", "g", { { "a.b->d", "e.b->d" } },
            { { "a.b.g", "e.b.g" } }, { "a.b->d" }, "x->y", "h" },
        op::MoveElement { "a.b", std::nullopt, std::nullopt, std::nullopt, { }, { } },
        op::MoveElement { "a.b", "e", std::nullopt, std::nullopt, { }, { }, { }, std::nullopt,
            std::nullopt, "e.f" },
        op::MoveView { "v", "w" },
        op::Batch { { op::RemoveView { "v" }, op::Batch { { op::RemoveElement { "a" } } } } },
    };
    for (const auto& o : ops) {
        auto back = operation_from_json(*Json::parse(to_json(o).dump()));
        ASSERT_TRUE(back.ok()) << (back.ok() ? "" : back.error().message);
        EXPECT_TRUE(*back == o);
    }
}

} // namespace base_json_test
