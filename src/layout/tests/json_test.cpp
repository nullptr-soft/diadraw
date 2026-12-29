#include "diadraw/layout/json.hpp"

#include <gtest/gtest.h>

namespace dd::layout_json_test {

TEST(LayoutJson, WritesGeometryInTheTypeScriptShape)
{
    Geometry g;
    g.width = 200;
    g.height = 100.5;
    g.nodes.set("a", Box { 0, 0, 40, 20 });
    g.edges.set("r", EdgeRoute { { { 40, 10 }, { 80, 10 } }, Box { 50, 0, 20, 8 } });
    g.edges.set("s", EdgeRoute { { { 0, 0 }, { 1, 1 } }, std::nullopt });
    g.rotations.set("a", 30);
    EXPECT_EQ(to_json(g).dump(),
        R"({"width":200,"height":100.5,"nodes":{"a":{"x":0,"y":0,"width":40,"height":20}},)"
        R"("edges":{"r":{"points":[{"x":40,"y":10},{"x":80,"y":10}],"label":{"x":50,"y":0,"width":20,"height":8}},)"
        R"("s":{"points":[{"x":0,"y":0},{"x":1,"y":1}]}},"rotations":{"a":30},"ignoredHints":[]})");
}

TEST(LayoutJson, ReadsBackTheSequenceGeometryItWrites)
{
    // What a draw.io export of a scenario view needs, passed through the web app as JSON.
    SequenceGeometry seq;
    seq.lifelines.set("a", Lifeline { 50, 40, 300 });
    seq.lifelines.set("b", Lifeline { 250, 40, 300 });
    seq.activations.emplace_back("b", Box { 245, 80, 10, 100 });
    seq.messages.push_back(
        { "a", "b", MessageStyle::Async, { { 50, 80 }, { 245, 80 } }, std::string("call"),
            Box { 1, 2, 3, 4 }, MessageEnd::Lifeline, MessageEnd::Lifeline, true });
    seq.messages.push_back({ "", "b", MessageStyle::Reply, { { 0, 120 }, { 245, 120 } },
        std::nullopt, std::nullopt, MessageEnd::Found, MessageEnd::Lifeline, false });
    seq.destroys.push_back({ 250, 290 });
    seq.frames.push_back({ FrameKind::Loop, Box { 20, 60, 300, 100 }, std::string("each"),
        { { 110, std::string("else") }, { 130, { } } } });
    seq.notes.emplace_back(Box { 300, 50, 80, 30 }, "a note");
    seq.refs.emplace_back(Box { 20, 200, 300, 40 }, "Log in");

    const SequenceGeometry back = sequence_from_json(*Json::parse(to_json(seq).dump()));
    ASSERT_EQ(back.lifelines.keys(), seq.lifelines.keys());
    EXPECT_EQ(back.lifelines.find("b")->x, 250);
    EXPECT_EQ(back.lifelines.find("b")->bottom, 300);
    ASSERT_EQ(back.activations.size(), 1u);
    EXPECT_EQ(back.activations[0].first, "b");
    EXPECT_EQ(back.activations[0].second.height, 100);
    ASSERT_EQ(back.messages.size(), 2u);
    EXPECT_EQ(back.messages[0].style, MessageStyle::Async);
    EXPECT_EQ(back.messages[0].text, std::optional<std::string>("call"));
    EXPECT_EQ(back.messages[0].points, seq.messages[0].points);
    EXPECT_TRUE(back.messages[0].create);
    EXPECT_FALSE(
        back.messages[0].label); // where the label sits is the renderer's, not the export's
    EXPECT_EQ(back.messages[1].style, MessageStyle::Reply);
    EXPECT_EQ(back.messages[1].from_end, MessageEnd::Found);
    EXPECT_FALSE(back.messages[1].text);
    EXPECT_EQ(back.destroys, seq.destroys);
    ASSERT_EQ(back.frames.size(), 1u);
    EXPECT_EQ(back.frames[0].frame, FrameKind::Loop);
    EXPECT_EQ(back.frames[0].label, std::optional<std::string>("each"));
    ASSERT_EQ(back.frames[0].separators.size(), 2u);
    EXPECT_EQ(back.frames[0].separators[0].label, std::optional<std::string>("else"));
    EXPECT_FALSE(back.frames[0].separators[1].label);
    ASSERT_EQ(back.notes.size(), 1u);
    EXPECT_EQ(back.notes[0].second, "a note");
    ASSERT_EQ(back.refs.size(), 1u);
    EXPECT_EQ(back.refs[0].second, "Log in");
    // Anything else reads as nothing.
    EXPECT_TRUE(sequence_from_json(Json("x")).lifelines.keys().empty());
    EXPECT_EQ(
        sequence_from_json(*Json::parse(R"({"messages":[1,{"style":7}]})")).messages.size(), 1u);
}

TEST(LayoutJson, DecorationsGoToJsonAndBack)
{
    const std::vector<DecorationGeometry> decorations {
        { 0, Box { 1, 2, 30, 40 }, { { 31, 22 }, { 50, 22 } } },
        { 3, Box { 5, 6, 7, 8 }, { } },
    };
    const Json json = to_json(decorations);
    EXPECT_EQ(json.dump(),
        R"([{"index":0,"box":{"x":1,"y":2,"width":30,"height":40},)"
        R"("connector":[{"x":31,"y":22},{"x":50,"y":22}]},)"
        R"({"index":3,"box":{"x":5,"y":6,"width":7,"height":8}}])");
    const auto back = decorations_from_json(json);
    ASSERT_EQ(back.size(), 2u);
    EXPECT_EQ(back[0].index, 0u);
    EXPECT_EQ(back[0].box.width, 30);
    EXPECT_EQ(back[0].connector, decorations[0].connector);
    EXPECT_EQ(back[1].index, 3u);
    EXPECT_TRUE(back[1].connector.empty());
    // An entry without a box, or whose index is not a whole number from 0 up to a billion, is left
    // out.
    EXPECT_TRUE(decorations_from_json(Json("x")).empty());
    EXPECT_TRUE(decorations_from_json(
        *Json::parse(
            R"([1,{"index":0},{"index":"0","box":{}},{"index":-1,"box":{}},{"index":1.5,"box":{}},)"
            R"({"index":1e20,"box":{}},{"index":2,"box":7}])"))
            .empty());
    const auto kept = decorations_from_json(
        *Json::parse(R"([{"index":4,"box":{"x":"a"},"connector":[1,{"x":2,"y":3}]}])"));
    ASSERT_EQ(kept.size(), 1u);
    EXPECT_EQ(kept[0].index, 4u);
    EXPECT_EQ(kept[0].box.x, 0);
    ASSERT_EQ(kept[0].connector.size(), 1u);
    EXPECT_EQ(kept[0].connector[0].y, 3);
}

} // namespace dd::layout_json_test
