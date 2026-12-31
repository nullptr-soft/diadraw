// View-level notes, free text and boxes: parse, print, JSON, layout, render, edits and completion.

#include <gtest/gtest.h>

#include <algorithm>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace decorations_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    const char* const kSource = R"(model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    api = container "API"
    db  = database "Orders DB"
  }
  customer -> shop.web "places order"
  shop.web -> shop.api "calls"
  shop.api -> shop.db "writes"
}

view checkout of shop {
  include *
  layout layered direction right
  text "Checkout" { fontSize 18 bold true }
  note consistency "Eventually consistent" below db
  note "Owned by Web" left of web
  box pci "PCI scope" around api db
  note "Remember the cache"
  note "Pinned" at 10, -90 size 120, 40
  box at 0, 0 size 50, 50 { dashed false }
}
)";

    std::vector<std::string> messages(const ParseResult& r)
    {
        std::vector<std::string> out;
        for (const auto& d : r.diagnostics) {
            out.push_back(d.message);
        }
        return out;
    }

    const View& checkout(const ParseResult& r) { return *r.model.views.find("checkout"); }

    Geometry lay_out(const Model& model, const char* view)
    {
        auto resolved = test::ok(resolve_view(model, view));
        return test::ok(layout(resolved, create_measure()));
    }

    bool has(const std::string& s, std::string_view part)
    {
        return s.find(part) != std::string::npos;
    }

} // namespace

TEST(Decorations, LowerIntoTheView)
{
    auto r = parse(kSource);
    EXPECT_TRUE(r.diagnostics.empty()) << ::testing::PrintToString(messages(r));
    const auto& d = checkout(r).decorations;
    ASSERT_EQ(d.size(), 7u);

    EXPECT_EQ(d[0].kind, DecorationKind::Text);
    EXPECT_EQ(d[0].text, "Checkout");
    ASSERT_TRUE(d[0].style);
    EXPECT_EQ(*d[0].style->find("fontSize"), "18");

    EXPECT_EQ(d[1].kind, DecorationKind::Note);
    EXPECT_EQ(d[1].name, "consistency");
    EXPECT_EQ(d[1].placement, Placement::Below);
    EXPECT_EQ(d[1].reference, "shop.db"); // resolved in the view's scope

    EXPECT_EQ(d[2].placement, Placement::LeftOf);
    EXPECT_EQ(d[2].reference, "shop.web");
    EXPECT_FALSE(d[2].name);

    EXPECT_EQ(d[3].kind, DecorationKind::Box);
    EXPECT_EQ(d[3].name, "pci");
    EXPECT_EQ(d[3].around, (std::vector<std::string> { "shop.api", "shop.db" }));

    EXPECT_FALSE(d[4].placement);
    EXPECT_FALSE(d[4].at);

    ASSERT_TRUE(d[5].at);
    EXPECT_EQ(d[5].at->y, -90);
    EXPECT_EQ(d[5].width, 120);

    EXPECT_EQ(d[6].kind, DecorationKind::Box);
    EXPECT_FALSE(d[6].text);
    EXPECT_EQ(d[6].height, 50);

    ASSERT_EQ(r.source_map.views.at("checkout").decorations.size(), 7u);
    auto span = r.source_map.views.at("checkout").decorations[3];
    EXPECT_EQ(std::string(kSource).substr(span.from, span.to - span.from),
        "box pci \"PCI scope\" around api db");
}

TEST(Decorations, PrintParseRoundTrip)
{
    auto r = parse(kSource);
    std::string printed = print(r.model);
    EXPECT_TRUE(has(printed, "  note consistency \"Eventually consistent\" below shop.db\n"));
    EXPECT_TRUE(has(printed, "  box pci \"PCI scope\" around shop.api shop.db\n"));
    EXPECT_TRUE(has(printed, "  note \"Pinned\" at 10, -90 size 120, 40\n"));
    auto again = parse(printed);
    EXPECT_TRUE(again.diagnostics.empty()) << ::testing::PrintToString(messages(again));
    EXPECT_TRUE(again.model == r.model);
    EXPECT_EQ(print(again.model), printed);
}

// `size W, H` follows any place of a note, a text or a legend, and stands alone without one.
TEST(Decorations, HaveASizeOfTheirOwn)
{
    const std::string lines = R"(  note "Beside" right of a size 200, 80
  note "Anywhere" size 160, 60
  text title "Title" size 300, 40 { bold true }
  legend size 240, 120
  legend key below a size 240, 120
  legend spacing size 90, 60
  note "At" at 10, 20 size 200, 80
)";
    const std::string source
        = "model {\n  a = process\n}\n\nview v {\n  include *\n" + lines + "}\n";
    const auto r = parse(source);
    EXPECT_TRUE(r.diagnostics.empty()) << ::testing::PrintToString(messages(r));
    const auto& d = r.model.views.find("v")->decorations;
    ASSERT_EQ(d.size(), 7u);
    EXPECT_EQ(d[0].reference, "a");
    EXPECT_EQ(d[0].width, 200);
    EXPECT_EQ(d[0].height, 80);
    EXPECT_FALSE(d[1].placement || d[1].at);
    EXPECT_EQ(d[1].width, 160);
    EXPECT_EQ(d[2].height, 40);
    ASSERT_TRUE(d[2].style);
    EXPECT_FALSE(d[3].name);
    EXPECT_EQ(d[3].width, 240);
    EXPECT_EQ(d[4].name, "key");
    EXPECT_EQ(d[4].height, 120);
    EXPECT_EQ(d[5].name, "spacing");
    EXPECT_EQ(d[5].width, 90);
    EXPECT_TRUE(has(print(r.model), lines)) << print(r.model);
    EXPECT_TRUE(test::ok(model_from_json(to_json(r.model))) == r.model);

    // Drawn that large, still beside its element and joined to it.
    const Geometry g = lay_out(r.model, "v");
    const Box& a = *g.nodes.find("a");
    const auto& beside = g.decorations[0];
    EXPECT_EQ(beside.box.width, 200);
    EXPECT_EQ(beside.box.height, 80);
    EXPECT_GE(beside.box.x, a.x + a.width);
    EXPECT_EQ(beside.connector.size(), 2u);
    EXPECT_EQ(g.decorations[1].box.width, 160);
    EXPECT_EQ(g.decorations[3].box.height, 120);
}

TEST(Decorations, ASizeSaysWhatItLacks)
{
    const auto said = [](const std::string& line) {
        const auto r = parse("model { a = process }\nview v {\n  include *\n  " + line + "\n}\n");
        return r.diagnostics.empty() ? std::string() : r.diagnostics.front().message;
    };
    const std::string both = "Expected a width and a height, as size 200, 80, found \"}\"";
    for (const char* line : { "note \"x\" size", "note \"x\" below a size", "legend size",
             "legend key at 1, 2 size", "note \"x\"\n    size", "pin a at 1, 2 size" }) {
        EXPECT_EQ(said(line), both) << line;
    }
    EXPECT_EQ(said("legend size below a"),
        "Expected a width and a height, as size 200, 80, found \"below\"");
    // An element's size names it.
    EXPECT_EQ(said("size"),
        "Expected an element, its width and its height, as size a 200, 80, found \"}\"");
    EXPECT_EQ(said("size a"), "Expected a width and a height, as size a 200, 80, found \"}\"");
    EXPECT_EQ(
        said("size a 200 80"), "Expected \",\" and a height, as size a 200, 80, found \"80\"");
    for (const char* line : { "note \"x\" size 200", "text \"x\" at 1, 2 size 200",
             "legend size 200", "legend below a size 200" }) {
        EXPECT_EQ(said(line), "Expected \",\" and a height, as size 200, 80, found \"}\"") << line;
    }
    for (const char* line : { "note \"x\" size 0, 80", "text \"x\" below a size 200, -1",
             "legend size -5, -5", "box \"x\" at 1, 2 size 0, 0" }) {
        EXPECT_EQ(said(line), "A size must be wider and taller than 0") << line;
    }
    EXPECT_EQ(said("box \"x\" around a size 200, 80"),
        "A box around elements is as large as they need: delete its size");
    // Where it goes comes first.
    EXPECT_EQ(said("note \"x\" size 200, 80 right of a"),
        "Unexpected \"right\"; a place goes before the size, as in note \"…\" right of a size 200, "
        "80");
    EXPECT_EQ(said("legend size 200, 80 below a"),
        "Unexpected \"below\"; a place goes before the size, as in legend below a size 200, 80");
    EXPECT_EQ(said("text \"x\" size 200, 80 at 1, 2"),
        "Unexpected \"at\"; a place goes before the size, as in text \"…\" at 40, 60 size 200, 80");
    EXPECT_EQ(said("note \"x\" { bold true } size 200, 80"),
        "Unexpected \"size\"; a size goes before the look, as in note \"…\" size 200, 80 { fill "
        "\"#ffffff\" }");
    EXPECT_EQ(said("legend { italic true }\n    left of a"),
        "Unexpected \"left\"; a place goes before the look, as in legend left of a { fill "
        "\"#ffffff\" }");
    EXPECT_EQ(
        said("note \"x\" size 200, 80 size 100, 50"), "Unexpected \"size\"; a note has one size");
    EXPECT_EQ(said("note \"x\" below a size 200, 80 at 1, 2"),
        "Unexpected \"at\"; a note goes in one place");
    EXPECT_EQ(said("box \"x\" around a { fill \"#fee\" } size 200, 80"),
        "Unexpected \"size\"; a box around elements is as large as they need: delete its size");
    // On a line that does not go on with the note, it is no place of the note's.
    EXPECT_EQ(said("note \"x\" size 200, 80\n  below a"),
        "Unexpected \"below\"; expected a view statement, such as include, layout, pin or route");
    // A hint on the next line is not the note's size, and one indented under it is told so.
    for (const char* line : { "note \"x\" below a\n  size a 200, 80", "legend\n  size a 200, 80",
             "note \"x\"\n    size 200, 80" }) {
        EXPECT_EQ(said(line), "") << line;
    }
    for (const char* line : { "note \"x\"", "note \"x\" size 200, 80", "note \"x\" { bold true }",
             "pin a at 1, 2", "legend below a" }) {
        for (const char* size : { "\n    size a 200, 80", "\n    size .a 200, 80" }) {
            EXPECT_TRUE(has(said(std::string(line) + size), "a line indented under a statement"))
                << line << size;
        }
    }
}

TEST(Decorations, SurviveJson)
{
    auto r = parse(kSource);
    auto back = test::ok(model_from_json(to_json(r.model)));
    EXPECT_TRUE(back == r.model);
    // Views without decorations keep their JSON as it was.
    auto plain = parse("model { a = process }\nview v { include * }\n");
    EXPECT_FALSE(has(to_json(plain.model).dump(), "decorations"));
}

TEST(Decorations, ReportProblems)
{
    auto r = parse(R"(model {
  a = process
  b = process
}
view v {
  include *
  note n "one" below a
  note n "two" below b
  note "three" right of nope
  box "nothing to frame"
}
)");
    auto m = messages(r);
    EXPECT_NE(std::find(m.begin(), m.end(), "Duplicate decoration \"n\" in view \"v\""), m.end());
    EXPECT_NE(std::find(m.begin(), m.end(), "Unknown element \"nope\""), m.end());
    EXPECT_EQ(r.model.views.find("v")->decorations.size(), 1u);
}

TEST(Decorations, KeywordsStayContextual)
{
    // Elements may still be called text or box (note is the base of the comment kinds): a list
    // ends with its line.
    auto r = parse(R"(model {
  text = process
  box = process
  memo = process "memo"
}
view v {
  include text box
  note "about text" right of text
  align text box
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << ::testing::PrintToString(messages(r));
    const auto& v = *r.model.views.find("v");
    EXPECT_EQ(v.include, (std::vector<std::string> { "text", "box" }));
    ASSERT_EQ(v.decorations.size(), 1u);
    EXPECT_EQ(v.decorations[0].reference, "text");
    EXPECT_EQ(v.hints.size(), 1u);
}

// A note is the view's: an element of kind note is an error that shows the line to write, with
// its words and the element it was on, by its id. A kind built on note is no error.
TEST(Decorations, AnElementHasNoKindNote)
{
    auto r = parse("kind remark = note { }\nmodel {\n  a = process\n  m = note \"x\"\n  r = remark "
                   "\"y\"\n}\n");
    ASSERT_EQ(r.diagnostics.size(), 1u) << ::testing::PrintToString(messages(r));
    EXPECT_EQ(r.diagnostics[0].severity, Severity::Error);
    EXPECT_EQ(r.diagnostics[0].line, 4);
    EXPECT_NE(r.diagnostics[0].message.find("in a view, note \"x\";"), std::string::npos)
        << r.diagnostics[0].message;
    EXPECT_NE(r.diagnostics[0].message.find("uml:comment"), std::string::npos);
    auto on = parse("model {\n  a = process\n  m = note \"why\" on a\n}\n");
    ASSERT_EQ(on.diagnostics.size(), 1u) << ::testing::PrintToString(messages(on));
    EXPECT_NE(on.diagnostics[0].message.find("note \"why\" right of a;"), std::string::npos)
        << on.diagnostics[0].message;
    // A nested element by its id; a line anchors no view's note, so none is named.
    auto nested = parse("model {\n  s = system {\n    w = container\n    n = note \"why\" on w\n  "
                        "}\n  a = process\n  l = a -> s\n  m = note \"line\" on l\n}\n");
    ASSERT_EQ(nested.diagnostics.size(), 2u) << ::testing::PrintToString(messages(nested));
    EXPECT_NE(nested.diagnostics[0].message.find("note \"why\" right of s.w;"), std::string::npos)
        << nested.diagnostics[0].message;
    EXPECT_NE(nested.diagnostics[1].message.find("in a view, note \"line\";"), std::string::npos)
        << nested.diagnostics[1].message;
}

// A document's `style note` styles the elements of kinds built on note; with none, it warns,
// since a view's notes take their look from the theme. An id cannot be note, the base's name.
TEST(Decorations, ADocumentsStyleNoteNeedsAKindBuiltOnNote)
{
    auto alone = parse("style note { fill \"#ff0000\" }\nmodel {\n  a = process\n}\n");
    ASSERT_EQ(alone.diagnostics.size(), 1u) << ::testing::PrintToString(messages(alone));
    EXPECT_NE(alone.diagnostics[0].message.find("theme's `style note`"), std::string::npos);
    auto built = parse(
        "kind remark = note { }\nstyle note { fill \"#ff0000\" }\nmodel {\n  r = remark\n}\n");
    EXPECT_TRUE(built.diagnostics.empty()) << ::testing::PrintToString(messages(built));
    auto chained = parse("kind remark = note { }\nkind aside = remark { }\nstyle note { fill "
                         "\"#ff0000\" }\nmodel {\n  r = aside\n}\n");
    EXPECT_TRUE(chained.diagnostics.empty()) << ::testing::PrintToString(messages(chained));
    // A library's comment keeps its library's look: the rule that styles it names it.
    auto library = parse("import \"uml\"\nstyle note { fill \"#ff0000\" }\nmodel {\n  c = "
                         "uml:comment \"x\"\n}\n");
    ASSERT_EQ(library.diagnostics.size(), 1u) << ::testing::PrintToString(messages(library));
    EXPECT_NE(library.diagnostics[0].message.find("style uml:comment"), std::string::npos);
    auto themed
        = parse("theme t {\n  style note { fill \"#ff0000\" }\n}\nmodel {\n  a = process\n}\n");
    EXPECT_TRUE(themed.diagnostics.empty()) << ::testing::PrintToString(messages(themed));
    auto typo
        = parse("theme t {\n  style nte { fill \"#ff0000\" }\n}\nmodel {\n  a = process\n}\n");
    ASSERT_EQ(typo.diagnostics.size(), 1u) << ::testing::PrintToString(messages(typo));
    EXPECT_NE(typo.diagnostics[0].message.find("note"), std::string::npos)
        << typo.diagnostics[0].message;
    auto named = parse("model {\n  note = process\n}\n");
    ASSERT_EQ(named.diagnostics.size(), 1u) << ::testing::PrintToString(messages(named));
    EXPECT_NE(named.diagnostics[0].message.find("is the base of the kinds drawn as a note"),
        std::string::npos)
        << named.diagnostics[0].message;
}

TEST(Decorations, AreLaidOutBesideWhatTheyAnnotate)
{
    auto r = parse(kSource);
    Geometry g = lay_out(r.model, "checkout");
    ASSERT_EQ(g.decorations.size(), 7u);
    for (std::size_t i = 0; i < g.decorations.size(); ++i) {
        EXPECT_EQ(g.decorations[i].index, i);
    }
    const Box& web = *g.nodes.find("shop.web");
    const Box& api = *g.nodes.find("shop.api");
    const Box& db = *g.nodes.find("shop.db");

    const auto& below = g.decorations[1];
    EXPECT_GE(below.box.y, db.y + db.height);
    EXPECT_EQ(below.connector.size(), 2u);

    const auto& left = g.decorations[2];
    EXPECT_LE(left.box.x + left.box.width, web.x);

    const Box& pci = g.decorations[3].box;
    for (const Box* b : { &api, &db }) {
        EXPECT_LT(pci.x, b->x);
        EXPECT_LT(pci.y, b->y);
        EXPECT_GT(pci.x + pci.width, b->x + b->width);
        EXPECT_GT(pci.y + pci.height, b->y + b->height);
    }

    // Unanchored: text above everything, notes to the right of everything.
    double top = std::numeric_limits<double>::infinity(), right = -top;
    for (const auto& n : g.nodes) {
        top = std::min(top, n.y);
        right = std::max(right, n.x + n.width);
    }
    EXPECT_LT(g.decorations[0].box.y + g.decorations[0].box.height, top);
    EXPECT_GT(g.decorations[4].box.x, right);

    EXPECT_EQ(g.decorations[5].box, (Box { 10, -90, 120, 40 }));
    EXPECT_EQ(g.decorations[6].box, (Box { 0, 0, 50, 50 }));

    // Notes and text never cover a node.
    for (const auto& d : g.decorations) {
        if (r.model.views.find("checkout")->decorations[d.index].kind == DecorationKind::Box) {
            continue;
        }
        if (d.index == 5) {
            continue; // placed by hand
        }
        for (const auto& n : g.nodes) {
            EXPECT_FALSE(d.box.overlaps(n)) << d.index;
        }
    }
}

TEST(Decorations, AttachedNotesStepAwayFromEachOther)
{
    auto r = parse(R"(model { a = process }
view v {
  include *
  note "first" right of a
  note "second" right of a
}
)");
    Geometry g = lay_out(r.model, "v");
    ASSERT_EQ(g.decorations.size(), 2u);
    EXPECT_FALSE(g.decorations[0].box.overlaps(g.decorations[1].box));
}

TEST(Decorations, WorkInSequenceAndFixedViews)
{
    auto r = parse(R"(model {
  a = process
  b = process
  hi = scenario { a -> b "hi" }
}
view s of hi {
  include a b
  layout sequence
  note "about b" right of b
}
view f {
  include *
  layout fixed
  pin a at 0, 0
  text "caption" below a
}
)");
    EXPECT_TRUE(r.diagnostics.empty());
    EXPECT_EQ(lay_out(r.model, "s").decorations.size(), 1u);
    Geometry f = lay_out(r.model, "f");
    ASSERT_EQ(f.decorations.size(), 1u);
    EXPECT_GE(f.decorations[0].box.y, f.nodes.find("a")->y + f.nodes.find("a")->height);
}

TEST(Decorations, Render)
{
    auto r = parse(kSource);
    auto resolved = test::ok(resolve_view(r.model, "checkout"));
    Geometry g = test::ok(layout(resolved, create_measure()));
    std::string svg = render_svg(resolved, g);
    EXPECT_TRUE(has(
        svg, "class=\"dd-decoration dd-note\" data-decoration=\"1\" data-name=\"consistency\""));
    EXPECT_TRUE(has(svg, "class=\"dd-decoration dd-box\" data-decoration=\"3\" data-name=\"pci\""));
    EXPECT_TRUE(has(svg, ">PCI scope</text>"));
    EXPECT_TRUE(has(svg, ">Eventually consistent</text>"));
    EXPECT_TRUE(has(svg, "font-size=\"18\" font-weight=\"600\""));
    EXPECT_TRUE(has(svg, "class=\"dd-note-connector\""));
    // The frame takes in the text above the diagram.
    auto vb = svg.find("viewBox=\"");
    ASSERT_NE(vb, std::string::npos);
    double min_y = std::stod(svg.substr(svg.find(' ', vb + 9) + 1));
    EXPECT_LE(min_y, g.decorations[0].box.y);
    // Boxes are drawn before nodes, notes after them.
    EXPECT_LT(svg.find("dd-box"), svg.find("dd-node"));
    EXPECT_GT(svg.find("dd-note\""), svg.find("dd-node"));
}

TEST(Decorations, GoWithARemovedElement)
{
    auto r = test::ok(update_source(kSource, op::RemoveElement { "shop.db" }));
    EXPECT_FALSE(has(r.source, "Eventually consistent"));
    EXPECT_FALSE(has(r.source, "PCI scope"));
    EXPECT_TRUE(has(r.source, "note \"Owned by Web\" left of web"));
    auto again = parse(r.source);
    EXPECT_TRUE(again.diagnostics.empty()) << ::testing::PrintToString(messages(again));
    // The model operation agrees with the text patch.
    auto model = test::apply_ok(parse(kSource).model, op::RemoveElement { "shop.db" });
    EXPECT_EQ(model.views.find("checkout")->decorations.size(), 5u);
}

TEST(Decorations, Complete)
{
    std::string text = std::string(kSource);
    auto at = [&](const std::string& insert) {
        std::string src = text;
        auto pos = src.rfind("}\n");
        src.insert(pos, insert);
        auto parsed = parse(src);
        std::vector<std::string> labels;
        for (const auto& c : lsp::completions(src, pos + insert.size(), parsed)) {
            labels.push_back(c.label);
        }
        return labels;
    };
    auto view_keywords = at("  ");
    EXPECT_NE(std::find(view_keywords.begin(), view_keywords.end(), "note"), view_keywords.end());
    EXPECT_NE(std::find(view_keywords.begin(), view_keywords.end(), "box"), view_keywords.end());
    auto anchors = at("  note \"x\" ");
    EXPECT_NE(std::find(anchors.begin(), anchors.end(), "right of"), anchors.end());
    auto box = at("  box \"x\" ");
    EXPECT_NE(std::find(box.begin(), box.end(), "around"), box.end());
    // Named as the view's scope reads them: `web` in a view of shop.
    auto elements = at("  box \"x\" around ");
    EXPECT_NE(std::find(elements.begin(), elements.end(), "web"), elements.end());
}

TEST(Decorations, TakeTheirLookAsABlock)
{
    auto r = parse(R"(model {
  a = system "A"
}
view v {
  include *
  note legacy "Legacy: remove in Q3" below a {
    fill "#fee2e2"
    stroke "#dc2626"
  }
  text draft "Draft" at 40, 200 size 160, 40 { fontSize 24 italic true fontColor "#94a3b8" }
  box frame around a { dashed false strokeWidth 2 }
  note "Plain"
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << ::testing::PrintToString(messages(r));
    const auto& d = r.model.views.find("v")->decorations;
    ASSERT_EQ(d.size(), 4u);
    EXPECT_EQ(*d[0].style->find("fill"), "#fee2e2");
    EXPECT_EQ(*d[1].style->find("italic"), "1");
    EXPECT_EQ(*d[2].style->find("dashed"), "0");
    EXPECT_FALSE(d[3].style);
    // The printer writes the block on the decoration's line, and the text reads back the same.
    std::string printed = print(r.model);
    EXPECT_TRUE(has(printed,
        "note legacy \"Legacy: remove in Q3\" below a { fill \"#fee2e2\" stroke \"#dc2626\" }\n"))
        << printed;
    EXPECT_TRUE(has(printed, "{ fontSize 24 italic true fontColor \"#94a3b8\" }\n")) << printed;
    EXPECT_TRUE(has(printed, "box frame around a { dashed false strokeWidth 2 }\n")) << printed;
    EXPECT_TRUE(has(printed, "  note \"Plain\"\n")) << printed;
    auto again = parse(printed);
    EXPECT_TRUE(again.diagnostics.empty()) << ::testing::PrintToString(messages(again));
    EXPECT_EQ(again.model.views.find("v")->decorations, d);
}

TEST(Decorations, AStyleStringIsAnErrorThatShowsTheBlock)
{
    auto r = parse(R"(model {
  a = system "A"
}
view v {
  include *
  text "Checkout" style "fontSize=18;fontStyle=3;fontColor=#94a3b8"
  box around a style "dashed=0"
}
)");
    EXPECT_EQ(messages(r),
        (std::vector<std::string> { "A decoration's look is a block of style keys: write `{ "
                                    "fontSize 18 bold true italic true "
                                    "fontColor \"#94a3b8\" }`",
            "A decoration's look is a block of style keys: write `{ dashed false }`" }));
    for (const auto& d : r.diagnostics) {
        EXPECT_EQ(d.severity, Severity::Error);
    }
    // A fontStyle too large to read is shown as written.
    auto big = parse("model {\n  a = system\n}\nview v {\n  text \"T\" style "
                     "\"fontStyle=99999999999999999999999\"\n}\n");
    ASSERT_EQ(messages(big).size(), 1u);
    EXPECT_NE(messages(big)[0].find("fontStyle 99999999999999999999999"), std::string::npos)
        << messages(big)[0];
}

TEST(Decorations, ABlockKeyIsCheckedAsAStyleBlocksIs)
{
    auto r = parse("model {\n  a = system\n}\nview v {\n  include *\n  note \"N\" below a { fil "
                   "\"#fff\" dashed maybe }\n}\n");
    auto m = messages(r);
    ASSERT_EQ(m.size(), 2u) << ::testing::PrintToString(m);
    EXPECT_NE(m[0].find("fill"), std::string::npos) << m[0];
    EXPECT_NE(m[1].find("true"), std::string::npos) << m[1];
}

TEST(Decorations, CompleteTheKeysAndValuesOfALook)
{
    auto at = [](const std::string& head, const std::string& tail) {
        std::string src
            = "model {\n  a = system\n}\nview v {\n  include *\n  " + head + tail + "\n}\n";
        auto parsed = parse(src);
        std::vector<std::string> labels;
        auto offset = src.find(head) + head.size();
        for (const auto& c : lsp::completions(src, offset, parsed)) {
            labels.push_back(c.label);
        }
        return labels;
    };
    auto contains = [](const std::vector<std::string>& v, std::string_view s) {
        return std::find(v.begin(), v.end(), s) != v.end();
    };
    auto keys = at("note \"N\" below a { fill \"#fff\" ", " }");
    EXPECT_TRUE(contains(keys, "bold")) << ::testing::PrintToString(keys);
    EXPECT_TRUE(contains(keys, "fontSize"));
    // What is typed narrows them.
    auto typed = at("note \"N\" below a { fill \"#fff\" b", " }");
    EXPECT_TRUE(contains(typed, "bold")) << ::testing::PrintToString(typed);
    EXPECT_FALSE(contains(typed, "fontSize"));
    EXPECT_FALSE(contains(keys, "shape"));
    EXPECT_FALSE(contains(keys, "a")); // not the view's selectors
    auto values = at("note \"N\" below a { fill \"#f f\" bold ", " }");
    EXPECT_TRUE(contains(values, "true")) << ::testing::PrintToString(values);
    auto commented
        = at("box around a {\n    // the outline\n    dashed true /* on */\n    ", "\n  }");
    EXPECT_TRUE(contains(commented, "strokeWidth")) << ::testing::PrintToString(commented);
    auto dotted = at("note \"N\" below a { fill acme.blue b", " }");
    EXPECT_TRUE(contains(dotted, "bold")) << ::testing::PrintToString(dotted);
    auto after_dotted = at("note \"N\" below a { fill acme.blue bold ", " }");
    EXPECT_TRUE(contains(after_dotted, "true")) << ::testing::PrintToString(after_dotted);
    auto in_dotted = at("note \"N\" below a { fill acme.bl", " }");
    EXPECT_FALSE(contains(in_dotted, "bold")) << ::testing::PrintToString(in_dotted);
    auto spaced = at("note \"N\" below a { fill acme . blue bold ", " }");
    EXPECT_TRUE(contains(spaced, "true")) << ::testing::PrintToString(spaced);
    auto at_dot = at("note \"N\" below a { fill acme.", " }");
    EXPECT_FALSE(contains(at_dot, "bold")) << ::testing::PrintToString(at_dot);
    auto block_string = at("note \"N\" below a { fill \"\"\"x\"\"\" bold ", " }");
    EXPECT_TRUE(contains(block_string, "true")) << ::testing::PrintToString(block_string);
    auto next_line = at("box around a {\n    dashed true\n    ", "\n  }");
    EXPECT_TRUE(contains(next_line, "strokeWidth")) << ::testing::PrintToString(next_line);
}

TEST(Decorations, ABrokenLookStaysInsideTheDecoration)
{
    auto r = parse("model {\n  a = system\n}\nview v {\n  include *\n  note \"N\" below a { fill: "
                   "\"#fff\" }\n  layout grid\n}\n");
    auto m = messages(r);
    EXPECT_EQ(m.size(), 1u) << ::testing::PrintToString(m);
    const auto& view = *r.model.views.find("v");
    ASSERT_EQ(view.decorations.size(), 1u);
    EXPECT_EQ(view.layout.algorithm, "grid");
}

TEST(Decorations, AnEmptyLookIsNoLook)
{
    auto r
        = parse("model {\n  a = system\n}\nview v {\n  include *\n  note \"N\" below a { }\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << ::testing::PrintToString(messages(r));
    EXPECT_FALSE(r.model.views.find("v")->decorations[0].style);
    EXPECT_TRUE(has(print(r.model), "  note \"N\" below a\n")) << print(r.model);
}

TEST(Decorations, ALongLookIsWrittenOneKeyToALine)
{
    auto r = parse(
        "model {\n  a = system\n}\nview v {\n  include *\n  note \"A note with a rather long "
        "text\" below a { fill "
        "\"#fee2e2\" stroke \"#dc2626\" fontColor \"#7f1d1d\" fontSize 14 bold true }\n}\n");
    ASSERT_TRUE(r.diagnostics.empty()) << ::testing::PrintToString(messages(r));
    std::string printed = print(r.model);
    EXPECT_TRUE(has(printed, "below a {\n    fill \"#fee2e2\"\n")) << printed;
    EXPECT_TRUE(has(printed, "    bold true\n  }\n")) << printed;
    auto again = parse(printed);
    EXPECT_TRUE(again.diagnostics.empty());
    EXPECT_EQ(again.model.views.find("v")->decorations, r.model.views.find("v")->decorations);
}

TEST(Decorations, ALookKeyADecorationDoesNotDrawWarnsAndIsLeftOut)
{
    auto r = parse("model {\n  a = system\n}\nview v {\n  include *\n  note \"N\" below a { shape "
                   "cylinder fil \"#fff\" "
                   "fontStyle 1 fontColor \"#111111\" }\n}\n");
    auto m = messages(r);
    ASSERT_EQ(m.size(), 3u) << ::testing::PrintToString(m);
    EXPECT_EQ(
        m[0].rfind("A note, text or box does not draw \"shape\"; its look takes fill, stroke", 0),
        0u)
        << m[0];
    EXPECT_EQ(m[1], "A note, text or box does not draw \"fil\"; did you mean fill?");
    EXPECT_EQ(m[2], "On a decoration, bold and italic are keys of their own: write bold true");
    const auto& look = *r.model.views.find("v")->decorations[0].style;
    EXPECT_EQ(look.find("shape"), nullptr);
    EXPECT_EQ(*look.find("bold"), "1");
    EXPECT_EQ(look.find("fontStyle"), nullptr);
    // The bits left over stay as fontStyle; a synonym gets the key to write.
    auto rest = parse("model {\n  a = system\n}\nview v {\n  include *\n  note \"N\" below a { "
                      "fontStyle 5 color \"#fff\" }\n}\n");
    EXPECT_EQ(messages(rest),
        (std::vector<std::string> {
            "On a decoration, bold and italic are keys of their own: write bold true fontStyle 4",
            "A note, text or box does not draw \"color\": the key is fontColor (text) or fill" }));
    EXPECT_EQ(*rest.model.views.find("v")->decorations[0].style->find("fontStyle"), "4");
    EXPECT_EQ(*look.find("fontColor"), "#111111");
    // weight, in any case, is bold.
    auto weight = parse(
        "model {\n  a = system\n}\nview v {\n  include *\n  note \"N\" below a { Weight 1 }\n}\n");
    EXPECT_EQ(messages(weight),
        (std::vector<std::string> {
            "A note, text or box does not draw \"Weight\": the key is bold" }));
    // The block an old string should become holds only what a decoration draws.
    auto old = parse("model {\n  a = system\n}\nview v {\n  text \"T\" style "
                     "\"fontSize=18;html=1;whiteSpace=wrap\"\n}\n");
    EXPECT_EQ(messages(old),
        (std::vector<std::string> {
            "A decoration's look is a block of style keys: write `{ fontSize 18 }`" }));
    // With the block already there, the string is only to be deleted.
    auto both = parse("model {\n  a = system\n}\nview v {\n  text \"T\" style \"fontSize=18\" { "
                      "fontSize 20 }\n}\n");
    EXPECT_EQ(messages(both),
        (std::vector<std::string> { "A decoration's look is its block: delete the style string" }));
    EXPECT_EQ(*both.model.views.find("v")->decorations[0].style->find("fontSize"), "20");
}

TEST(Decorations, AnOnOffKeyWrittenAsANumberShowsTrueOrFalse)
{
    auto r = parse("style relationship { endFill 1 startFill \"0\" curved 2 }\nkind k = process { "
                   "rounded 0 }\nmodel {\n  a = "
                   "system\n}\nview v {\n  include *\n  box around a { dashed 0 }\n}\n");
    EXPECT_EQ(messages(r),
        (std::vector<std::string> { "\"endFill\" is on or off: write true, not 1",
            "\"startFill\" is on or off: write false, not \"0\"",
            "\"curved\" is on or off: write true or false, not 2",
            "\"rounded\" is on or off: write false, not 0",
            "\"dashed\" is on or off: write false, not 0" }));
}

TEST(Decorations, ALookInAnElementsBodyPointsToAStyleRule)
{
    auto r
        = parse("model {\n  shop = system {\n    db = process \"A\" { fill \"#f00\" }\n  }\n}\n");
    auto m = messages(r);
    ASSERT_FALSE(m.empty());
    EXPECT_EQ(m[0],
        "An element's look goes in a style rule that names it: write style shop.db { fill \"#f00\" "
        "}")
        << ::testing::PrintToString(m);
    auto top = parse("model {\n  fill \"#f00\"\n  a = system\n}\n");
    ASSERT_FALSE(messages(top).empty());
    EXPECT_EQ(
        messages(top)[0].rfind(
            "A look goes in a style rule, not in the model: write style * { fill \"#f00\" }", 0),
        0u)
        << messages(top)[0];
    // The entry is the tokens: a comment stays out, a `}` in a string stays in.
    auto commented = parse("model {\n  a = process { fontColor \"}\" // red\n  }\n}\n");
    ASSERT_FALSE(messages(commented).empty());
    EXPECT_EQ(messages(commented)[0],
        "An element's look goes in a style rule that names it: write style a { fontColor \"}\" }");
    // A look after a declaration on its line is that element's; in a group's body it is no
    // element's.
    auto after = parse("model {\n  shop = system {\n    db = process \"A\" fill \"#f00\"\n  }\n  c "
                       "= process fill \"#0f0\"\n}\n");
    EXPECT_EQ(messages(after),
        (std::vector<std::string> { "An element's look goes in a style rule that names it: write "
                                    "style shop.db { fill \"#f00\" }",
            "An element's look goes in a style rule that names it: write style c { fill \"#0f0\" "
            "}" }));
    auto group = parse("model {\n  a = system {\n    group \"g\" { fill \"#f00\" }\n  }\n}\n");
    ASSERT_FALSE(messages(group).empty());
    EXPECT_EQ(messages(group)[0].find("style a"), std::string::npos) << messages(group)[0];
    // A group adds no level to an id, and a look after a declaration in a group is still its own.
    auto in_group = parse("model {\n  a = system {\n    group \"g\" {\n      b = container {\n     "
                          "   fill \"#f00\"\n      }\n      c = "
                          "process \"C\" fill \"#0f0\" -> b\n    }\n  }\n}\n");
    // The look is read as a clause of `c` (as a fact would be), so the arrow after it is reported
    // too.
    EXPECT_EQ(messages(in_group),
        (std::vector<std::string> { "An element's look goes in a style rule that names it: write "
                                    "style a.b { fill \"#f00\" }",
            "An element's look goes in a style rule that names it: write style a.c { fill \"#0f0\" "
            "}",
            "Unexpected \"->\"; one relationship per statement: write each -> on its own "
            "line" }));
    // A word on its own line is a declaration being typed, not a look.
    auto typing = parse("model {\n  anchor\n  b = system\n}\n");
    ASSERT_FALSE(messages(typing).empty());
    EXPECT_EQ(messages(typing)[0].find("style"), std::string::npos) << messages(typing)[0];
}

} // namespace decorations_test
