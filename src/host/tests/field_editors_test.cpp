// The inspector's pickers and visual style editor (host/field_editors.hpp): the choices a document
// offers, and the style text each control writes.

#include "host/field_editors.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <span>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/render/svg.hpp"
#include "host/document.hpp"
#include "host/styles.hpp"

namespace field_editors_test {

using namespace dd;
using namespace dd::host;

namespace {

    const std::string kSource = R"(model {
  shop = system "Shop" tag "internal" {
    web = container "Web app" classifier "React" tag "external" tag "legacy"
    db = database "Orders" classifier "Postgres" shape cylinder
    odd = gadget "Odd one"
  }
  shop.web -> shop.db "reads" classifier "SQL" tag "async"
}
)";

    bool has(const std::vector<Choice>& choices, const std::string& value)
    {
        return std::any_of(
            choices.begin(), choices.end(), [&](const Choice& c) { return c.value == value; });
    }

} // namespace

TEST(FieldChoices, OffersBuiltInsAndWhatTheModelUses)
{
    Document doc(kSource, "/nonexistent/shop.draw");
    FieldChoices c = doc.choices();
    ASSERT_GE(c.kinds.size(), builtin_kinds().size());
    EXPECT_EQ(c.kinds.front().value, "person");
    EXPECT_TRUE(has(c.kinds, "database"));
    // A kind no picker entry has still shows, so the picker can display it.
    ASSERT_TRUE(has(c.kinds, "gadget"));
    EXPECT_EQ(c.kinds.back().group, "Used");
    EXPECT_TRUE(has(c.shapes, "cylinder"));
    EXPECT_EQ(c.shapes.size(), base_shapes().size());
    EXPECT_EQ(c.tags, (std::vector<std::string> { "async", "external", "internal", "legacy" }));
    EXPECT_EQ(c.classifiers, (std::vector<std::string> { "Postgres", "React", "SQL" }));
}

TEST(FieldChoices, ALibrarysKindsAreKindsButNotTheOnesOnlyBuiltOn)
{
    Document doc("use \"bpmn@^1\" as bpmn\nmodel {\n}\n", "/nonexistent/x.draw");
    FieldChoices c = doc.choices();
    EXPECT_TRUE(has(c.kinds, "bpmn:usertask"));
    EXPECT_TRUE(has(c.kinds, "bpmn:boundary"));
    EXPECT_FALSE(has(c.kinds, "bpmn:event"));
}

TEST(FieldChoices, RelationshipKindsComeFromTheLibrariesAndTheDocument)
{
    Document doc(R"(use "uml@^1" as uml
kind weak = relationship { dashed true }
kind part = uml:composes {}
kind box2 = process {}
model {
  a = class
  b = class
  a -[odd]-> b
}
)",
        "/nonexistent/x.draw");
    FieldChoices c = doc.choices();
    auto group_of = [&](const std::string& value) {
        auto it = std::find_if(c.relationship_kinds.begin(), c.relationship_kinds.end(),
            [&](const Choice& k) { return k.value == value; });
        return it == c.relationship_kinds.end() ? std::string("missing") : it->group;
    };
    ASSERT_FALSE(c.relationship_kinds.empty());
    EXPECT_EQ(c.relationship_kinds.front().value, "async");
    EXPECT_EQ(group_of("uml:inherits"), "uml");
    EXPECT_EQ(group_of("weak"), "Declared");
    // A declared kind of a library's relationship kind is a relationship kind, not an element kind.
    EXPECT_EQ(group_of("part"), "Declared");
    EXPECT_FALSE(has(c.kinds, "part"));
    EXPECT_EQ(group_of("box2"), "missing");
    EXPECT_TRUE(has(c.kinds, "box2"));
    EXPECT_EQ(group_of("odd"), "Used");
}

TEST(RelationshipFields, TheKindIsAFieldOfItsOwnAndPartOfTheArrow)
{
    Relationship r;
    r.id = "a->b";
    r.source = Endpoint { "a" };
    r.target = Endpoint { "b" };
    r.kind = "uml:inherits";
    RelationshipFields f = fields_of(r);
    EXPECT_EQ(f.arrow, "->");
    EXPECT_EQ(f.kind, "uml:inherits");
    EXPECT_EQ(f.written_arrow(), "-[uml:inherits]->");
    f.kind = "async";
    EXPECT_EQ(f.written_arrow(), "->>");
    f.arrow = "<->";
    EXPECT_EQ(f.written_arrow(), "<-[async]->");
    f.kind = "  ";
    EXPECT_EQ(f.written_arrow(), "<->");
    Relationship back = apply_fields(r, f);
    EXPECT_FALSE(back.kind);
    EXPECT_TRUE(back.bidirectional);

    Document doc("model {\n  a = process\n  b = process\n  a -> b\n}\n", "/nonexistent/x.draw");
    doc.refresh();
    RelationshipFields edit = *doc.relationship_fields("a->b");
    edit.kind = "async";
    ASSERT_TRUE(doc.update(edit));
    EXPECT_NE(doc.text().find("a ->> b"), std::string::npos) << doc.text();
}

TEST(FieldChoices, SplitsAndJoinsTags)
{
    EXPECT_EQ(split_tags(" external,legacy , ,external"),
        (std::vector<std::string> { "external", "legacy" }));
    EXPECT_EQ(split_tags(""), std::vector<std::string> { });
    EXPECT_EQ(join_tags({ "external", " legacy ", "" }), "external, legacy");
}

TEST(StyleEditor, SetsAndRemovesKeysInPlace)
{
    std::string style = "fill=#dae8fc;stroke=#6c8ebf;rounded=1";
    EXPECT_EQ(style_value(style, "stroke"), std::optional<std::string>("#6c8ebf"));
    EXPECT_EQ(style_value(style, "dashed"), std::nullopt);
    EXPECT_EQ(
        with_style_value(style, "stroke", "#000000"), "fill=#dae8fc;stroke=#000000;rounded=1");
    EXPECT_EQ(with_style_value(style, "dashed", "1"), style + ";dashed=1");
    EXPECT_EQ(with_style_value(style, "fill", std::nullopt), "stroke=#6c8ebf;rounded=1");
    EXPECT_EQ(with_style_value("", "fill", "#ffffff"), "fill=#ffffff");
    // Unchanged text stays exactly as written.
    EXPECT_EQ(with_style_value("fill=#fff;;", "fill", "#fff"), "fill=#fff;;");
    EXPECT_EQ(with_style_value("fill=#fff;;", "dashed", std::nullopt), "fill=#fff;;");
}

TEST(StyleEditor, ControlsBackAtTheirDefaultRemoveTheKey)
{
    const auto& keys = style_keys(StyleTarget::Elements);
    auto key = [&](const std::string& name) {
        return *std::find_if(
            keys.begin(), keys.end(), [&](const StyleKey& k) { return k.key == name; });
    };
    EXPECT_EQ(key("rounded").setting("0"), std::nullopt);
    EXPECT_EQ(key("rounded").setting("1"), std::optional<std::string>("1"));
    EXPECT_EQ(key("align").setting(""), std::nullopt);
    EXPECT_EQ(key("align").setting("left"), std::optional<std::string>("left"));
    EXPECT_EQ(key("fontStyle").setting("0"), std::nullopt);
    EXPECT_EQ(key("fill").setting(""), std::nullopt);
    EXPECT_EQ(key("fontSize").setting("14"), std::optional<std::string>("14"));

    const auto& edge = style_keys(StyleTarget::Relationships);
    auto end_fill = *std::find_if(
        edge.begin(), edge.end(), [](const StyleKey& k) { return k.key == "endFill"; });
    EXPECT_EQ(end_fill.setting("1"), std::nullopt); // filled is the default
    EXPECT_EQ(end_fill.setting("0"), std::optional<std::string>("0"));
}

TEST(StyleEditor, APortsSideIsAPopUpOfItsOwn)
{
    const auto& keys = style_keys(StyleTarget::Elements);
    auto side
        = std::find_if(keys.begin(), keys.end(), [](const StyleKey& k) { return k.key == "side"; });
    ASSERT_NE(side, keys.end());
    EXPECT_EQ(side->section, "Port");
    // Shown for ports only: on another element `side` only warns.
    EXPECT_TRUE(side->port_only);
    EXPECT_EQ(
        std::count_if(keys.begin(), keys.end(), [](const StyleKey& k) { return k.port_only; }), 1);
    // The editors hide a section with its port keys, so a section is all port keys or none.
    for (const auto& k : keys) {
        for (const auto& other : keys) {
            if (k.section == other.section) {
                EXPECT_EQ(k.port_only, other.port_only) << k.key << " and " << other.key;
            }
        }
    }
    std::vector<std::string> values;
    for (const auto& c : side->choices) {
        values.push_back(c.value);
    }
    EXPECT_EQ(values, (std::vector<std::string> { "", "north", "south", "east", "west" }));
    EXPECT_EQ(side->setting(""), std::nullopt); // from its line: no key
    // The editor writes it into the port's own style block, as the text spells it.
    Document doc("model {\n  api = component \"API\" {\n    http = port \"HTTP\"\n  }\n}\n",
        "/nonexistent/x.draw");
    doc.refresh();
    ElementFields f = *doc.fields("api.http");
    EXPECT_TRUE(f.port);
    EXPECT_FALSE(doc.fields("api")->port);
    f.style = with_style_setting(f.style, *side, "north");
    ASSERT_TRUE(doc.update(f));
    EXPECT_NE(doc.text().find("style api.http {\n  side north\n}"), std::string::npos)
        << doc.text();
    EXPECT_EQ(other_style(doc.fields("api.http")->style, StyleTarget::Elements), "");
}

TEST(StyleEditor, BodyFillIsShownForShapesWithABody)
{
    const auto& keys = style_keys(StyleTarget::Elements);
    auto body = std::find_if(
        keys.begin(), keys.end(), [](const StyleKey& k) { return k.key == "bodyFill"; });
    ASSERT_NE(body, keys.end());
    EXPECT_EQ(body->control, StyleControl::Color);
    EXPECT_EQ(body->section, "Fill and line");
    EXPECT_TRUE(body->body_only);
    EXPECT_FALSE(body->port_only);
    EXPECT_EQ(
        std::count_if(keys.begin(), keys.end(), [](const StyleKey& k) { return k.body_only; }), 1);
    // Right under Fill, which colours the header or tab.
    ASSERT_NE(body, keys.begin());
    EXPECT_EQ(std::prev(body)->key, "fill");

    Document doc("use \"uml@^1\"\n\nkind lane = group { shape swimlane }\n\nmodel {\n"
                 "  shop = uml:package \"Shop\" {\n    cart = uml:class \"Cart\"\n  }\n"
                 "  empty = uml:package \"Empty\"\n  f = group \"Frame\"\n  pool = lane \"Lane\"\n "
                 " box = process \"Box\"\n}\n\n"
                 "style f {\n  shape frame\n}\n",
        "/nonexistent/x.draw");
    doc.refresh();
    EXPECT_TRUE(doc.fields("shop")->body); // a package's folder holding a class
    EXPECT_FALSE(doc.fields("empty")->body); // a package holding nothing is one filled folder
    EXPECT_FALSE(doc.fields("shop.cart")->body);
    EXPECT_TRUE(doc.fields("f")->body); // its style block's shape
    EXPECT_TRUE(doc.fields("pool")->body); // a declared kind's shape
    EXPECT_FALSE(doc.fields("box")->body);
    // The editor writes it into the package's own style block.
    ElementFields f = *doc.fields("shop");
    f.style = with_style_setting(f.style, *body, "#ffcc00");
    ASSERT_TRUE(doc.update(f));
    EXPECT_NE(doc.text().find("bodyFill \"#ffcc00\""), std::string::npos) << doc.text();
    // A bodyFill where it does nothing stays in view, so it can be cleared.
    ElementFields b = *doc.fields("box");
    b.style = with_style_setting(b.style, *body, "#ffcc00");
    ASSERT_TRUE(doc.update(b));
    EXPECT_TRUE(doc.fields("box")->body);
}

TEST(StyleEditor, BodyFillIsNotShownWhereTheContainerDrawsNoBody)
{
    Document doc(
        "use \"uml@^1\"\n\nmodel {\n"
        "  ports = uml:component \"Ports only\" {\n    p = port \"P\"\n  }\n"
        "  imported = uml:package \"Imported\" style \"shape=folder\" prop \"drawio.id\" \"x\" {\n"
        "    c = uml:class \"C\"\n  }\n"
        "  life = uml:package \"Life\" {\n    d = uml:class \"D\"\n  }\n"
        "  st = uml:state \"State\" {\n    s = uml:state \"Inner\"\n  }\n}\n\n"
        "style life {\n  shape lifeline\n}\n",
        "/nonexistent/x.draw");
    doc.refresh();
    EXPECT_FALSE(doc.fields("ports")->body); // its ports do not make it a container
    EXPECT_FALSE(doc.fields("imported")->body); // an imported look is drawn as draw.io draws it
    EXPECT_FALSE(doc.fields("life")->body); // a lifeline is drawn before a package's folder
    EXPECT_TRUE(doc.fields("st")->body);
}

TEST(StyleEditor, OnePopUpPicksTheLineStyle)
{
    // Elements and relationships both get the pop-up instead of a Dashed box and a Pattern pop-up.
    for (auto target : { StyleTarget::Elements, StyleTarget::Relationships }) {
        const auto& keys = style_keys(target);
        EXPECT_TRUE(std::none_of(keys.begin(), keys.end(),
            [](const StyleKey& k) { return k.key == "dashed" || k.key == "dashPattern"; }));
        auto line = std::find_if(
            keys.begin(), keys.end(), [](const StyleKey& k) { return k.key == kLineStyleKey; });
        ASSERT_NE(line, keys.end());
        std::vector<std::string> labels;
        for (const auto& c : line->choices) {
            labels.push_back(c.label);
        }
        EXPECT_EQ(labels,
            (std::vector<std::string> { "Solid", "Dashed", "Dotted", "Short dashes", "Long dashes",
                "Dash and dot", "Dash and two dots" }));
    }
    const auto& edge = style_keys(StyleTarget::Relationships);
    auto key = [&](std::string_view name) {
        return *std::find_if(
            edge.begin(), edge.end(), [&](const StyleKey& k) { return k.key == name; });
    };
    auto line = key(kLineStyleKey);
    // A pattern turns dashing on; the plain dashes drop the pattern; solid removes both keys.
    EXPECT_EQ(
        with_style_setting("stroke=#c00", line, "1 3"), "stroke=#c00;dashed=1;dashPattern=1 3");
    EXPECT_EQ(with_style_setting("dashed=1;dashPattern=1 3", line, "8 3 1 3"),
        "dashed=1;dashPattern=8 3 1 3");
    EXPECT_EQ(with_style_setting("dashed=1;dashPattern=1 3", line, "dashed"), "dashed=1");
    EXPECT_EQ(with_style_setting("stroke=#c00", line, "dashed"), "stroke=#c00;dashed=1");
    EXPECT_EQ(with_style_setting("stroke=#c00;dashed=1;dashPattern=1 3", line, ""), "stroke=#c00");
    EXPECT_EQ(with_style_setting("dashed=0", line, ""), "");
    // Unchanged text stays exactly as written.
    EXPECT_EQ(
        with_style_setting("dashPattern=1 3;dashed=1", line, "1 3"), "dashPattern=1 3;dashed=1");
    // What the pop-up shows: both keys read together; a pattern on a solid line does not show.
    EXPECT_EQ(style_control_value("stroke=#c00", line), std::nullopt);
    EXPECT_EQ(style_control_value("dashed=0;dashPattern=1 3", line), std::nullopt);
    EXPECT_EQ(style_control_value("dashed=1", line), std::optional<std::string>("dashed"));
    EXPECT_EQ(
        style_control_value("dashed=1;dashPattern=", line), std::optional<std::string>("dashed"));
    EXPECT_EQ(
        style_control_value("dashPattern=1 3;dashed=1", line), std::optional<std::string>("1 3"));
    EXPECT_EQ(
        style_control_value("stroke=#c00", key("stroke")), std::optional<std::string>("#c00"));
    // Both keys belong to the pop-up, so Other leaves them out and keeps them when edited.
    EXPECT_EQ(other_style("dashed=1;dashPattern=1 3;shadow=1", StyleTarget::Elements), "shadow=1");
    EXPECT_EQ(with_other_style("dashed=1;dashPattern=1 3;shadow=1", StyleTarget::Elements, ""),
        "dashed=1;dashPattern=1 3");
    EXPECT_EQ(with_style_setting("", key("double"), "1"), "double=1");
    EXPECT_EQ(with_style_setting("double=1", key("double"), "0"), "");
}

TEST(StyleEditor, CornersAndRoutingArePopUpsOfTheirOwn)
{
    const auto& edge = style_keys(StyleTarget::Relationships);
    auto key = [&](std::string_view name) {
        return *std::find_if(
            edge.begin(), edge.end(), [&](const StyleKey& k) { return k.key == name; });
    };
    // Corners stands for rounded and curved: one of them at most, sharp removes both.
    auto corners = key(kCornersKey);
    EXPECT_EQ(with_style_setting("stroke=#c00", corners, "curved"), "stroke=#c00;curved=1");
    EXPECT_EQ(with_style_setting("rounded=1", corners, "curved"), "curved=1");
    EXPECT_EQ(with_style_setting("curved=1;rounded=1", corners, "rounded"), "rounded=1");
    EXPECT_EQ(with_style_setting("stroke=#c00;curved=1", corners, ""), "stroke=#c00");
    EXPECT_EQ(style_control_value("stroke=#c00", corners), std::nullopt);
    EXPECT_EQ(style_control_value("rounded=1", corners), std::optional<std::string>("rounded"));
    EXPECT_EQ(
        style_control_value("rounded=1;curved=1", corners), std::optional<std::string>("curved"));
    EXPECT_EQ(style_control_value("curved=0", corners), std::nullopt);
    EXPECT_EQ(other_style("curved=1;rounded=1;shadow=1", StyleTarget::Relationships), "shadow=1");
    EXPECT_TRUE(std::none_of(
        edge.begin(), edge.end(), [](const StyleKey& k) { return k.key == "curved"; }));
    // Routing offers the line's edge styles, Default first.
    std::vector<std::string> routings;
    for (const auto& c : key("edgeStyle").choices) {
        routings.push_back(c.value);
    }
    ASSERT_EQ(routings,
        (std::vector<std::string> { "", "none", "perpendicular", "orthogonalEdgeStyle" }));
    // After Default, the values the language reads, in its order.
    EXPECT_TRUE(std::ranges::equal(std::span(routings).subspan(1), edge_styles()));
    EXPECT_EQ(with_style_setting("", key("edgeStyle"), "perpendicular"), "edgeStyle=perpendicular");
}

TEST(StyleEditor, EndsAreGroupedAndUseDrawIoNames)
{
    const auto& edge = style_keys(StyleTarget::Relationships);
    auto end = *std::find_if(
        edge.begin(), edge.end(), [](const StyleKey& k) { return k.key == "endArrow"; });
    std::vector<std::string> crows_foot;
    for (const auto& c : end.choices) {
        if (c.group == "Crow's foot") {
            crows_foot.push_back(c.value);
        }
    }
    EXPECT_EQ(crows_foot,
        (std::vector<std::string> {
            "ERone", "ERmandOne", "ERzeroToOne", "ERmany", "ERoneToMany", "ERzeroToMany" }));
    // Default and None come first, without a group.
    EXPECT_EQ(end.choices[0].value, "");
    EXPECT_EQ(end.choices[1].value, "none");
    EXPECT_EQ(end.choices[1].group, "");
    // Each end previews as a line with that end; Default as the arrow it draws.
    EXPECT_EQ(end.sample(""), (Style { { "endArrow", "classic" } }));
    EXPECT_EQ(end.sample("ERmany"), (Style { { "endArrow", "ERmany" } }));
    auto start = *std::find_if(
        edge.begin(), edge.end(), [](const StyleKey& k) { return k.key == "startArrow"; });
    EXPECT_EQ(start.sample(""), (Style { { "startArrow", "none" }, { "endArrow", "none" } }));
    EXPECT_EQ(
        start.sample("diamond"), (Style { { "startArrow", "diamond" }, { "endArrow", "none" } }));
    auto line = *std::find_if(
        edge.begin(), edge.end(), [](const StyleKey& k) { return k.key == kLineStyleKey; });
    EXPECT_EQ(line.sample(""), (Style { { "endArrow", "none" } }));
    EXPECT_EQ(line.sample("dashed"), (Style { { "endArrow", "none" }, { "dashed", "1" } }));
    EXPECT_EQ(line.sample("1 3"),
        (Style { { "endArrow", "none" }, { "dashed", "1" }, { "dashPattern", "1 3" } }));
    const auto stroke = std::find_if(
        edge.begin(), edge.end(), [](const StyleKey& k) { return k.key == "stroke"; });
    ASSERT_NE(stroke, edge.end());
    EXPECT_FALSE(stroke->sample("#000"));
}

TEST(StyleEditor, APreviewIsRenderedAgainOnlyWhenItsColoursOrSizeChange)
{
    LinePreview preview(Style { { "endArrow", "block" }, { "endFill", "0" } });
    auto stroke_of = [](const draw::DisplayList& list) {
        for (const auto& item : list.items) {
            if (item.kind == draw::Item::Path && item.paint.stroke) {
                return *item.paint.stroke;
            }
        }
        return draw::Rgb { -1, -1, -1 };
    };
    // The hollow end is filled with the surface.
    auto has_fill = [](const draw::DisplayList& list, draw::Rgb c) {
        return std::any_of(list.items.begin(), list.items.end(), [&](const draw::Item& item) {
            return item.kind == draw::Item::Path && item.paint.fill
                && std::abs(item.paint.fill->r - c.r) < 1e-6
                && std::abs(item.paint.fill->g - c.g) < 1e-6
                && std::abs(item.paint.fill->b - c.b) < 1e-6;
        });
    };
    const auto& first = preview.list("#ff0000", "#ffffff", 48, 14);
    ASSERT_TRUE(first);
    EXPECT_EQ(stroke_of(*first).r, 1);
    EXPECT_EQ(first->width, 48);
    EXPECT_TRUE(has_fill(*first, { 1, 1, 1 }));
    // The same colours and size give the list already drawn: a new one would have new storage.
    const draw::Item* drawn = first->items.data();
    const auto& again = preview.list("#ff0000", "#ffffff", 48, 14);
    ASSERT_TRUE(again);
    EXPECT_EQ(again->items.data(), drawn);
    // Another ink, surface or size draws it again.
    const auto& inked = preview.list("#0000ff", "#ffffff", 48, 14);
    ASSERT_TRUE(inked);
    EXPECT_EQ(stroke_of(*inked).b, 1);
    const auto& dark = preview.list("#0000ff", "#2d2d2d", 48, 14);
    ASSERT_TRUE(dark);
    EXPECT_TRUE(has_fill(*dark, { 0x2d / 255.0, 0x2d / 255.0, 0x2d / 255.0 }));
    EXPECT_FALSE(has_fill(*dark, { 1, 1, 1 }));
    const auto& wider = preview.list("#0000ff", "#2d2d2d", 60, 14);
    ASSERT_TRUE(wider);
    EXPECT_EQ(wider->width, 60);
}

TEST(StyleEditor, EveryEndThePickerOffersIsDrawnAndCompleted)
{
    // The end names live in the picker, the renderer and the language server's completions; an end
    // added to one must be added to the others.
    const auto& edge = style_keys(StyleTarget::Relationships);
    auto end = *std::find_if(
        edge.begin(), edge.end(), [](const StyleKey& k) { return k.key == "endArrow"; });
    std::string text = "style relationship {\n  endArrow \n}\n";
    auto parsed = dsl::parse(text);
    std::vector<std::string> completed;
    for (const auto& c : lsp::completions(text,
             text.find("endArrow ") + std::string_view("endArrow ").size(), parsed, nullptr)) {
        completed.push_back(c.label);
    }
    for (const auto& c : end.choices) {
        if (c.value.empty()) {
            continue;
        }
        EXPECT_NE(std::find(completed.begin(), completed.end(), c.value), completed.end())
            << c.value;
        std::string svg = line_sample_svg(Style { { "endArrow", c.value } }, 60, 20);
        if (c.value == "none") {
            EXPECT_EQ(svg.find("<marker"), std::string::npos);
        } else {
            EXPECT_NE(svg.find("id=\"dd-m-" + c.value + "-"), std::string::npos) << c.value;
        }
    }
}

TEST(StyleEditor, OtherHoldsTheKeysWithoutAControl)
{
    std::string style = "fill=#dae8fc;shadow=1;stroke=#6c8ebf;whiteSpace=wrap";
    EXPECT_EQ(other_style(style, StyleTarget::Elements), "shadow=1;whiteSpace=wrap");
    // Unchanged: the text stays as written.
    EXPECT_EQ(with_other_style(style, StyleTarget::Elements, "shadow=1;whiteSpace=wrap"), style);
    EXPECT_EQ(with_other_style(style, StyleTarget::Elements, "whiteSpace=wrap ; shadow=1"), style);
    EXPECT_EQ(with_other_style(style, StyleTarget::Elements, "shadow=0"),
        "fill=#dae8fc;stroke=#6c8ebf;shadow=0");
    EXPECT_EQ(with_other_style(style, StyleTarget::Elements, ""), "fill=#dae8fc;stroke=#6c8ebf");
    // A key with a control typed in Other sets it.
    EXPECT_EQ(with_other_style("fill=#fff", StyleTarget::Elements, "fill=#000;glass=1"),
        "fill=#000;glass=1");
    // endArrow has a control on relationships only.
    EXPECT_EQ(other_style("endArrow=open;edgeStyle=orthogonalEdgeStyle;jettySize=auto",
                  StyleTarget::Relationships),
        "jettySize=auto");
    EXPECT_EQ(other_style("endArrow=open", StyleTarget::Elements), "endArrow=open");
}

TEST(StyleEditor, ReadsColoursAndFontStyles)
{
    EXPECT_EQ(normalized_color("#ABC"), std::optional<std::string>("#aabbcc"));
    EXPECT_EQ(normalized_color(" #DAE8FC "), std::optional<std::string>("#dae8fc"));
    EXPECT_EQ(normalized_color("none"), std::nullopt);
    EXPECT_EQ(normalized_color("#12345"), std::nullopt);
    EXPECT_EQ(normalized_color("#ggg"), std::nullopt);
    EXPECT_EQ(font_style_bits("5"), 5);
    EXPECT_EQ(font_style_bits("bold"), 0);
    EXPECT_EQ(font_style_bits(""), 0);
}

TEST(StyleEditor, EveryKeyIsWellFormed)
{
    for (auto target : { StyleTarget::Elements, StyleTarget::Relationships }) {
        for (const auto& k : style_keys(target)) {
            EXPECT_FALSE(k.label.empty()) << k.key;
            EXPECT_FALSE(k.section.empty()) << k.key;
            if (k.control == StyleControl::Choice) {
                ASSERT_GE(k.choices.size(), 2u) << k.key;
                EXPECT_EQ(k.choices.front().value, "") << k.key;
            }
            if (k.control == StyleControl::Number) {
                EXPECT_LT(k.min, k.max) << k.key;
            }
            if (k.control == StyleControl::Flag) {
                EXPECT_TRUE(k.fallback == "0" || k.fallback == "1") << k.key;
            }
        }
    }
}

TEST(Properties, ReadAsTheFieldIsRead)
{
    using Rows = std::vector<std::pair<std::string, std::string>>;
    EXPECT_EQ(property_rows(" owner = Ann \n\ntier=1\nflag\n=orphan\nowner=Bob"),
        (Rows { { "owner", "Bob" }, { "tier", "1" }, { "flag", "" } }));
    EXPECT_EQ(property_rows(""), Rows { });
    EXPECT_EQ(property_rows("url=https://x?a=b"), (Rows { { "url", "https://x?a=b" } }));
}

TEST(Properties, WriteOneLinePerRow)
{
    EXPECT_EQ(property_text({ { "owner", "Ann" }, { "", "dropped" }, { "a=b", "two\nlines" },
                  { " tier ", " 1 " } }),
        "owner=Ann\na_b=two lines\ntier=1");
    EXPECT_EQ(property_text({ }), "");
    // A round trip keeps the text the field shows.
    EXPECT_EQ(property_text(property_rows("owner=Ann\ntier=1")), "owner=Ann\ntier=1");
}

TEST(StyleBlocks, SplitAtTheFirstColonOutsideQuotes)
{
    auto rows = block_rows("container: fill=#438dd5\n\n  tag \"a:b\" :dashed=1\nrelationship\n");
    ASSERT_EQ(rows.size(), 3u);
    EXPECT_EQ(rows[0], (BlockRow { "container", "fill=#438dd5" }));
    EXPECT_EQ(rows[1], (BlockRow { "tag \"a:b\"", "dashed=1" }));
    EXPECT_EQ(rows[2], (BlockRow { "relationship", "" }));
    EXPECT_EQ(block_text(rows), "container: fill=#438dd5\ntag \"a:b\": dashed=1\nrelationship: ");
    EXPECT_EQ(block_text({ { "", "fill=#fff" }, { "person", "fill=#08427b;text=#ffffff" } }),
        "person: fill=#08427b;text=#ffffff");
    // A block just added is written once it has a key; one read from the text is written without.
    EXPECT_EQ(block_text({ { "relationship", "", true }, { "person", "" } }), "person: ");
    EXPECT_EQ(block_text({ { "relationship", "dashed=1", true } }), "relationship: dashed=1");
    EXPECT_FALSE((BlockRow { "relationship", " ", true }).written());
    EXPECT_FALSE((BlockRow { "", "dashed=1", true }).written());
    EXPECT_TRUE((BlockRow { "relationship", "dashed=1", true }).written());
}

TEST(StyleBlocks, ABlockOnceWrittenIsNoLongerFresh)
{
    std::vector<BlockRow> rows { { "person", "fill=#fff" }, { "relationship", "", true } };
    EXPECT_EQ(write_blocks(rows), "person: fill=#fff");
    EXPECT_TRUE(rows[1].fresh);
    rows[1].style = "dashed=1";
    EXPECT_EQ(write_blocks(rows), "person: fill=#fff\nrelationship: dashed=1");
    EXPECT_FALSE(rows[1].fresh);
    rows[1].style.clear(); // emptying its keys keeps it
    EXPECT_EQ(write_blocks(rows), "person: fill=#fff\nrelationship: ");
}

TEST(StyleBlocks, AListKeepsABlockBeingAddedOnlyWhileTheTextIsItsOwn)
{
    const std::vector<BlockRow> adding { { "person", "fill=#fff" }, { "relationship", "", true } };
    // Its own text, written again (another block changed, or the text was shown once more).
    EXPECT_TRUE(keeps_unwritten(adding, "person: fill=#fff", true));
    // Another block removed meanwhile: the text says the rest.
    EXPECT_TRUE(keeps_unwritten({ { "relationship", "", true } }, "", true));
    // Text from elsewhere (an undo, another theme's rules), or set from outside: the rows go.
    EXPECT_FALSE(keeps_unwritten(adding, "person: fill=#000", true));
    EXPECT_FALSE(keeps_unwritten(adding, "person: fill=#fff", false));
    // Nothing being added: nothing to keep.
    EXPECT_FALSE(keeps_unwritten({ { "person", "fill=#fff" } }, "person: fill=#fff", true));
    // A selector cleared on a written block: the text no longer has it, so the rows stay.
    EXPECT_TRUE(keeps_unwritten(
        { { "person", "fill=#fff" }, { "", "dashed=1" } }, "person: fill=#fff", true));
}

TEST(StyleBlocks, KnowWhatTheyStyle)
{
    EXPECT_EQ(selector_target("relationship"), StyleTarget::Relationships);
    EXPECT_EQ(selector_target(" relationship tag \"async\""), StyleTarget::Relationships);
    EXPECT_EQ(selector_target("relationships"), StyleTarget::Elements);
    EXPECT_EQ(selector_target("tag \"external\""), StyleTarget::Elements);
    EXPECT_EQ(selector_target("*"), StyleTarget::Elements);
    FieldChoices c;
    c.kinds = { { "container", "container", "" } };
    c.relationship_kinds = { { "async", "Asynchronous", "" } };
    c.tags = { "a\"b" };
    EXPECT_EQ(c.selectors(),
        (std::vector<std::string> { "*", "relationship", "container", "relationship async",
            "tag \"a\\\"b\"", "relationship tag \"a\\\"b\"" }));
    EXPECT_EQ(selector_target("relationship async"), StyleTarget::Relationships);
}

TEST(FieldChoices, OfferBuiltInAndDeclaredThemes)
{
    Document doc(
        "theme brand extends dark { background \"#101418\" }\nmodel { a = person \"A\" }\n",
        "/nonexistent/t.draw");
    FieldChoices c = doc.choices();
    ASSERT_GE(c.themes.size(), 4u);
    EXPECT_EQ(c.themes.front().value, "default");
    EXPECT_TRUE(has(c.themes, "dark"));
    EXPECT_TRUE(has(c.themes, "mono"));
    EXPECT_EQ(c.themes.back(), (Choice { "brand", "brand", "Declared" }));
    EXPECT_TRUE(is_color_key("background"));
    EXPECT_FALSE(is_color_key("fontFamily"));
}

TEST(StyleEditor, NewLineStylesGoToDrawIo)
{
    Document doc(R"(style a { dashed true dashPattern "8 3 1 3" }
style ab { dashed true dashPattern "1 3" curved true rounded true }
model {
  a = process "A"
  b = process "B"
  c = process "C"
  ab = a -> b
  a -> c
}
view v { include * }
)",
        "/nonexistent/t.draw");
    (void)doc.refresh();
    std::string out = doc.drawio();
    EXPECT_NE(out.find("rounded=1;html=1;dashed=1;dashPattern=1 3;curved=1;"), std::string::npos)
        << out;
    // An element's outline keeps its pattern too.
    EXPECT_NE(out.find("dashed=1;dashPattern=8 3 1 3;"), std::string::npos) << out;
    // A line without them is exported as before.
    EXPECT_NE(out.find("edgeStyle=orthogonalEdgeStyle;rounded=0;html=1;"), std::string::npos)
        << out;
}

TEST(OwnLooks, TheInspectorEditsTheBlockThatNamesTheElement)
{
    Document doc("style container { fill \"#eee\" }\nmodel {\n  db = container \"DB\"\n}\n",
        "/nonexistent/t.draw");
    (void)doc.refresh();
    ElementFields f = *doc.fields("db");
    EXPECT_EQ(f.shape, "");
    // The kind's block is a shared style.
    EXPECT_EQ(f.shared_styles, "container: fill=#eee");

    f.shape = "cylinder";
    f.style = "fill=#fff";
    ASSERT_TRUE(doc.update(f));
    EXPECT_NE(doc.text().find("style db {"), std::string::npos) << doc.text();
    EXPECT_EQ(doc.text().find("shape cylinder style"), std::string::npos) << doc.text();
    f = *doc.fields("db");
    EXPECT_EQ(f.shape, "cylinder");
    EXPECT_EQ(f.style, "fill=#fff");
    // Its own block is the Shape and Style fields, not a shared style.
    EXPECT_EQ(f.shared_styles, "container: fill=#eee");

    f.shape.clear();
    f.style.clear();
    ASSERT_TRUE(doc.update(f));
    EXPECT_EQ(doc.text().find("style db"), std::string::npos) << doc.text();
}

TEST(OwnLooks, AStyledLineIsNamedFromItsLabelOrItsEnds)
{
    Document doc("model {\n  a = process\n  b = process\n  c = process\n  a -> b\n  b -> c \"sends "
                 "orders\"\n}\n",
        "/nonexistent/t.draw");
    (void)doc.refresh();
    RelationshipFields f = *doc.relationship_fields("a->b");
    f.style = "strokeWidth=5";
    std::string renamed;
    ASSERT_TRUE(doc.update(f, &renamed)) << doc.text();
    EXPECT_EQ(renamed, "a_b");
    EXPECT_NE(doc.text().find("a_b = a -> b"), std::string::npos) << doc.text();
    EXPECT_NE(doc.text().find("style a_b {"), std::string::npos) << doc.text();
    EXPECT_EQ(doc.relationship_fields("a_b")->style, "strokeWidth=5");

    RelationshipFields g = *doc.relationship_fields("b->c");
    g.style = "dashed=1";
    ASSERT_TRUE(doc.update(g, &renamed)) << doc.text();
    EXPECT_EQ(renamed, "sends_orders");
    EXPECT_NE(doc.text().find("style sends_orders {"), std::string::npos) << doc.text();
}

TEST(OwnLooks, AStyledLineSkipsANameTaken)
{
    Document doc(
        "style a_b2 { }\nmodel {\n  a = process\n  b = process\n  a_b = process\n  a -> b\n}\n",
        "/nonexistent/t.draw");
    (void)doc.refresh();
    RelationshipFields f = *doc.relationship_fields("a->b");
    f.style = "strokeWidth=5";
    std::string renamed;
    ASSERT_TRUE(doc.update(f, &renamed)) << doc.text();
    EXPECT_EQ(renamed, "a_b3"); // `a_b` is an element, `a_b2` a style block
    EXPECT_NE(doc.text().find("a_b3 = a -> b"), std::string::npos) << doc.text();
}

TEST(OwnLooks, AStyledLineRefusesANameTypedThatIsNoName)
{
    std::string text = "model {\n  a = process\n  b = process\n  a -> b\n}\n";
    Document doc(text, "/nonexistent/t.draw");
    (void)doc.refresh();
    RelationshipFields f = *doc.relationship_fields("a->b");
    f.style = "strokeWidth=5";
    f.name = "my line";
    auto refused = doc.update(f);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.error().message.find("is not a name"), std::string::npos)
        << refused.error().message;
    EXPECT_EQ(doc.text(), text);
}

TEST(OwnLooks, AStyledLineKeepsItsName)
{
    std::string text = "model {\n  a = process\n  b = process\n  ab = a -> b\n}\n";
    Document doc(text, "/nonexistent/t.draw");
    (void)doc.refresh();
    RelationshipFields f = *doc.relationship_fields("ab");
    f.name.clear();
    f.style = "dashed=1";
    auto refused = doc.update(f);
    ASSERT_FALSE(refused);
    EXPECT_EQ(refused.error().message,
        "A styled line keeps its name: its look is the style block that names it");
    EXPECT_EQ(doc.text(), text);
}

TEST(OwnLooks, ALineGetsAStyleUnderTheNameTyped)
{
    Document doc("model {\n  a = process\n  b = process\n  a -> b\n}\n", "/nonexistent/t.draw");
    (void)doc.refresh();
    RelationshipFields f = *doc.relationship_fields("a->b");
    f.style = "dashed=1";
    f.name = "calls";
    std::string renamed;
    ASSERT_TRUE(doc.update(f, &renamed)) << doc.text();
    EXPECT_EQ(renamed, "calls");
    EXPECT_NE(doc.text().find("style calls {"), std::string::npos) << doc.text();
    EXPECT_NE(doc.text().find("calls = a -> b"), std::string::npos) << doc.text();
    EXPECT_EQ(doc.relationship_fields("calls")->style, "dashed=1");
}

TEST(OwnLooks, ADrawIoImportKeepsItsLookOnTheLine)
{
    Document doc(
        "model {\n  db = container \"DB\" prop \"drawio.id\" \"2\"\n}\n", "/nonexistent/t.draw");
    (void)doc.refresh();
    ElementFields f = *doc.fields("db");
    f.style = "fill=#fff";
    ASSERT_TRUE(doc.update(f));
    EXPECT_NE(doc.text().find("style \"fill=#fff\""), std::string::npos) << doc.text();
    EXPECT_EQ(doc.text().find("style db"), std::string::npos) << doc.text();
}

TEST(OwnLooks, ALineLosesItsNameOnlyWithItsStyle)
{
    Document doc(
        "style ab { dashed true }\nmodel {\n  a = process\n  b = process\n  ab = a -> b\n}\n",
        "/nonexistent/t.draw");
    (void)doc.refresh();
    RelationshipFields f = *doc.relationship_fields("ab");
    f.name.clear();
    auto refused = doc.update(f);
    ASSERT_FALSE(refused);
    EXPECT_EQ(refused.error().message,
        "A style block names \"ab\": the line keeps a name while it has a style");
    EXPECT_NE(doc.text().find("ab = a -> b"), std::string::npos) << doc.text();
    // Clearing both is one edit: the block goes, then the name.
    f.style.clear();
    ASSERT_TRUE(doc.update(f));
    EXPECT_EQ(doc.text(), "model {\n  a = process\n  b = process\n  a -> b\n}\n");
}

TEST(OwnLooks, AnIdThatIsAKindHasNoLookOfItsOwn)
{
    Document doc("model {\n  database = container\n  x = database\n}\n", "/nonexistent/t.draw");
    (void)doc.refresh();
    ElementFields f = *doc.fields("database");
    f.shape = "cylinder";
    auto refused = doc.update(f);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.error().message.find("is also a kind"), std::string::npos)
        << refused.error().message;
    EXPECT_EQ(doc.text().find("style database"), std::string::npos) << doc.text();
}

TEST(OwnLooks, AnInspectorEditIsAppliedWholeOrNotAtAll)
{
    Document doc("model {\n  a = process\n}\n", "/nonexistent/t.draw");
    (void)doc.refresh();
    ElementFields f = *doc.fields("a");
    f.kind = "container";
    f.shape = "not a shape";
    ASSERT_FALSE(doc.update(f));
    EXPECT_EQ(doc.text(), "model {\n  a = process\n}\n");
}

// A kind's block applies to the kinds built on it, so Shared styles lists it and accepts it.
TEST(SharedStyles, AKindsBlockAppliesToTheKindsBuiltOnIt)
{
    auto parsed = dsl::parse(R"(use "bpmn@^1" as bpmn
kind store = container { }
style container { fill "#ff0000" }
style bpmn:task { stroke "#00ff00" }
model {
  db = store
  check = bpmn:usertask "Check"
}
)");
    const Model& model = parsed.model;
    EXPECT_EQ(styles_for(model, *model.elements.find("db")), (std::vector<std::size_t> { 0 }));
    EXPECT_EQ(styles_for(model, *model.elements.find("check")), (std::vector<std::size_t> { 1 }));
    EXPECT_TRUE(
        shared_styles_operation(model, *model.elements.find("db"), "container: fill=#0000ff").ok());
}

TEST(ElementFields, AnEmptiedNameDrawsNone)
{
    // An emptied Name is an empty label, so a port (UML 2.5.1, 11.3.4: a port may be unnamed) has
    // no name, and it stays so while another field changes. The identifier typed as the name draws
    // it again.
    Document doc("model {\n  c = component \"Shop\" {\n    p = port \"New port\"\n  }\n}\n",
        "/nonexistent/x.draw");
    doc.refresh();
    ElementFields port = *doc.fields("c.p");
    port.name = " ";
    ASSERT_TRUE(doc.update(port));
    EXPECT_NE(doc.text().find("p = port \"\"\n"), std::string::npos) << doc.text();
    port = *doc.fields("c.p");
    EXPECT_EQ(port.name, "");
    port.tags = "edge";
    ASSERT_TRUE(doc.update(port));
    EXPECT_NE(doc.text().find("p = port \"\" tag \"edge\""), std::string::npos) << doc.text();
    port = *doc.fields("c.p");
    port.name = "p";
    ASSERT_TRUE(doc.update(port));
    EXPECT_NE(doc.text().find("p = port \"p\" tag \"edge\""), std::string::npos) << doc.text();

    // A name cleared on the canvas, of a port written without a label.
    Document bare("model {\n  c = component {\n    q = port\n  }\n}\n", "/nonexistent/y.draw");
    bare.refresh();
    ASSERT_TRUE(bare.rename("c.q", ""));
    EXPECT_NE(bare.text().find("q = port \"\"\n"), std::string::npos) << bare.text();
}

TEST(ElementFields, MembersAndOnAreFieldsAndClausesInTheText)
{
    Document doc("use \"uml@^1\"\nmodel {\n  ship = process\n  t = bpmn:timer\n  Order = "
                 "uml:class\n    attribute \"+ id: Int\"\n}\n",
        "/nonexistent/x.draw");
    doc.refresh();
    ElementFields order = *doc.fields("Order");
    EXPECT_EQ(order.compartments, "attribute + id: Int");
    order.compartments = "attribute + id: Int\n\n  attribute   + total: Money  \nmethod + pay()";
    EXPECT_TRUE(doc.problems(order).empty());
    ASSERT_TRUE(doc.update(order));
    EXPECT_NE(doc.text().find("attribute \"+ total: Money\""), std::string::npos) << doc.text();
    EXPECT_NE(doc.text().find("method \"+ pay()\""), std::string::npos) << doc.text();
    EXPECT_EQ(doc.fields("Order")->compartments,
        "attribute + id: Int\nattribute + total: Money\nmethod + pay()");
    // A compartment the kind lacks is outlined, with the ones it has.
    order = *doc.fields("Order");
    order.compartments += "\nliteral RED";
    auto problems = doc.problems(order);
    ASSERT_EQ(problems.size(), 1u);
    EXPECT_EQ(problems[0].field, "compartments");
    EXPECT_EQ(problems[0].message,
        "\"uml:class\" has no compartment \"literal\"; its compartments are parameter, attribute, "
        "method");
    // A style key is a look, not a compartment.
    order = *doc.fields("Order");
    order.compartments += "\nfill #f00";
    problems = doc.problems(order);
    ASSERT_EQ(problems.size(), 1u);
    EXPECT_EQ(
        problems[0].message, "\"fill\" is a style key: an element's look goes in its Style field");

    ElementFields t = *doc.fields("t");
    EXPECT_EQ(t.on, "");
    t.on = "ship";
    ASSERT_TRUE(doc.update(t));
    EXPECT_NE(doc.text().find("t = bpmn:timer on ship"), std::string::npos) << doc.text();
    EXPECT_EQ(doc.fields("t")->on, "ship");
    t.on = "";
    ASSERT_TRUE(doc.update(t));
    EXPECT_EQ(doc.text().find(" on ship"), std::string::npos) << doc.text();
}

TEST(RelationshipFields, TheRolesAndMultiplicitiesAreFieldsAndEndsInTheText)
{
    Document doc("model {\n  a = uml:class\n  b = uml:class\n  a -> b\n}\n", "/nonexistent/x.draw");
    doc.refresh();
    RelationshipFields f = *doc.relationship_fields("a->b");
    EXPECT_EQ(f.source_multiplicity, "");
    EXPECT_EQ(f.source_role, "");
    f.source_multiplicity = " 1 ";
    f.target_multiplicity = "*";
    f.target_role = "items";
    ASSERT_TRUE(doc.update(f));
    EXPECT_NE(
        doc.text().find(
            "  a -> b\n    source multiplicity \"1\"\n    target \"items\" multiplicity \"*\"\n"),
        std::string::npos)
        << doc.text();
    f = *doc.relationship_fields("a->b");
    EXPECT_EQ(f.source_multiplicity, "1");
    EXPECT_EQ(f.target_multiplicity, "*");
    EXPECT_EQ(f.target_role, "items");
    f.source_multiplicity = "";
    ASSERT_TRUE(doc.update(f));
    EXPECT_EQ(doc.text().find("source"), std::string::npos) << doc.text();
    f.target_multiplicity = "";
    f.target_role = "";
    ASSERT_TRUE(doc.update(f));
    EXPECT_EQ(doc.text().find("target"), std::string::npos) << doc.text();
}

TEST(RelationshipFields, TheEndsOtherFactsStayAsWritten)
{
    Document doc(
        "model {\n  a = uml:class\n  b = uml:class\n  a -> b\n    source composite owned\n}\n",
        "/nonexistent/x.draw");
    doc.refresh();
    RelationshipFields f = *doc.relationship_fields("a->b");
    f.source_role = "whole";
    ASSERT_TRUE(doc.update(f));
    EXPECT_NE(doc.text().find("    source \"whole\" composite owned\n"), std::string::npos)
        << doc.text();
}

TEST(RelationshipFields, EveryEndFactIsAField)
{
    Document doc("model {\n  a = uml:class\n  b = uml:class\n  a -[uml:associates]-> b\n}\n",
        "/nonexistent/x.draw");
    doc.refresh();
    RelationshipFields f = *doc.relationship_fields("a->b");
    EXPECT_EQ(f.source_navigable, "");
    EXPECT_EQ(f.source_aggregation, "");
    EXPECT_EQ(f.source_owned, "");
    EXPECT_EQ(f.source_qualifiers, "");
    f.source_aggregation = "composite";
    f.source_qualifiers = "id: UUID\n\n  kind: Text ";
    f.target_navigable = "navigable";
    f.target_owned = "owned";
    ASSERT_TRUE(doc.update(f));
    EXPECT_NE(
        doc.text().find("    source composite qualifier \"id: UUID\" qualifier \"kind: Text\"\n"),
        std::string::npos)
        << doc.text();
    EXPECT_NE(doc.text().find("    target navigable owned\n"), std::string::npos) << doc.text();
    f = *doc.relationship_fields("a->b");
    EXPECT_EQ(f.source_aggregation, "composite");
    EXPECT_EQ(f.source_qualifiers, "id: UUID\nkind: Text");
    EXPECT_EQ(f.target_navigable, "navigable");
    EXPECT_EQ(f.target_owned, "owned");

    f.source_aggregation = "shared";
    f.target_navigable = "not navigable";
    ASSERT_TRUE(doc.update(f));
    EXPECT_NE(doc.text().find("    source shared qualifier"), std::string::npos) << doc.text();
    EXPECT_NE(doc.text().find("    target not navigable owned\n"), std::string::npos) << doc.text();

    // Back to unsaid: the ends go once they say nothing.
    f = *doc.relationship_fields("a->b");
    f.source_aggregation = "";
    f.source_qualifiers = "";
    f.target_navigable = "";
    f.target_owned = "";
    ASSERT_TRUE(doc.update(f));
    EXPECT_EQ(
        doc.text(), "model {\n  a = uml:class\n  b = uml:class\n  a -[uml:associates]-> b\n}\n");
}

TEST(RelationshipFields, AChoiceTheFieldDoesNotOfferLeavesTheFactAsWritten)
{
    Document doc(
        "model {\n  a = uml:class\n  b = uml:class\n  a -> b\n    source navigable shared\n}\n",
        "/nonexistent/x.draw");
    doc.refresh();
    RelationshipFields f = *doc.relationship_fields("a->b");
    f.source_navigable = "sometimes";
    f.source_aggregation = "diamond";
    f.source_owned = "yes";
    f.label = "has";
    ASSERT_TRUE(doc.update(f));
    EXPECT_NE(doc.text().find("  a -> b \"has\"\n    source navigable shared\n"), std::string::npos)
        << doc.text();
}

TEST(RelationshipFields, CommittingAnotherFieldLeavesTheQualifiersAsWritten)
{
    const std::string text
        = "model {\n  a = uml:class\n  b = uml:class\n  a -> b\n"
          "    source qualifier \"  id\" qualifier \"\" qualifier \"x\\ny\"\n}\n";
    Document doc(text, "/nonexistent/x.draw");
    doc.refresh();
    RelationshipFields f = *doc.relationship_fields("a->b");
    f.label = "has";
    ASSERT_TRUE(doc.update(f));
    EXPECT_NE(
        doc.text().find(
            "  a -> b \"has\"\n    source qualifier \"  id\" qualifier \"\" qualifier \"x\\ny\"\n"),
        std::string::npos)
        << doc.text();
    // A qualifier typed with a quote and a backslash is written escaped and reads back as typed.
    f = *doc.relationship_fields("a->b");
    const std::string qualifiers = R"(key: "a\b")"; // outside the macro, for MSVC (see editor_test)
    f.source_qualifiers = qualifiers;
    ASSERT_TRUE(doc.update(f));
    EXPECT_EQ(doc.relationship_fields("a->b")->source_qualifiers, qualifiers) << doc.text();
}

TEST(RelationshipFields, AnEndFactLeavesTheLinesKindFactsAndGroupsAsWritten)
{
    Document doc("model {\n  g = group\n  a = er:entity\n  b = er:entity\n  a -[er:relates]-> b "
                 "identifying true in g\n"
                 "    source multiplicity \"1\"\n}\n",
        "/nonexistent/x.draw");
    doc.refresh();
    RelationshipFields f = *doc.relationship_fields("a->b");
    EXPECT_EQ(f.facts, "identifying true");
    EXPECT_EQ(f.in, "g");
    f.source_aggregation = "composite";
    f.target_owned = "owned";
    f.target_qualifiers = "id";
    ASSERT_TRUE(doc.update(f));
    EXPECT_NE(doc.text().find("  a -[er:relates]-> b identifying true in g\n"), std::string::npos)
        << doc.text();
    EXPECT_NE(doc.text().find("    source multiplicity \"1\" composite\n"), std::string::npos)
        << doc.text();
    EXPECT_NE(doc.text().find("    target owned qualifier \"id\"\n"), std::string::npos)
        << doc.text();
    f = *doc.relationship_fields("a->b");
    EXPECT_EQ(f.facts, "identifying true");
    EXPECT_EQ(f.in, "g");
    EXPECT_EQ(f.source_aggregation, "composite");
    EXPECT_EQ(f.target_owned, "owned");
}

TEST(RelationshipFields, TheEndChoicesStartWithTheUnsaidValue)
{
    for (const auto* choices : { &navigable_choices(), &aggregation_choices(), &owned_choices() }) {
        ASSERT_FALSE(choices->empty());
        EXPECT_EQ(choices->front().value, "");
    }
    EXPECT_EQ(navigable_choices().size(), 3U);
    EXPECT_EQ(aggregation_choices()[2].value, "composite");
    EXPECT_EQ(owned_choices()[1].value, "owned");
}

TEST(RelationshipFields, AChoiceListSplitsIntoValuesAndLabelsInOrder)
{
    const auto& choices = navigable_choices();
    const auto values = choice_values(choices), labels = choice_labels(choices);
    ASSERT_EQ(values.size(), choices.size());
    ASSERT_EQ(labels.size(), choices.size());
    for (std::size_t i = 0; i < choices.size(); ++i) {
        EXPECT_EQ(values[i], choices[i].value);
        EXPECT_EQ(labels[i], choices[i].label);
    }
    EXPECT_TRUE(choice_values({ }).empty());
}

TEST(ElementFields, TheGroupsAreAFieldAndAClauseInTheText)
{
    Document doc("model {\n  lane = group \"Lane\"\n  zone = group \"Zone\"\n  a = process\n  b = "
                 "process\n  a -> b\n}\n",
        "/nonexistent/x.draw");
    doc.refresh();
    ElementFields a = *doc.fields("a");
    EXPECT_EQ(a.in, "");
    a.in = " lane , zone";
    ASSERT_TRUE(doc.update(a));
    EXPECT_NE(doc.text().find("a = process in lane zone"), std::string::npos) << doc.text();
    EXPECT_EQ(doc.fields("a")->in, "lane, zone");
    a.in = "nowhere";
    EXPECT_FALSE(doc.update(a));
    a.in = "";
    ASSERT_TRUE(doc.update(a));
    EXPECT_EQ(doc.text().find(" in lane"), std::string::npos) << doc.text();

    RelationshipFields line = *doc.relationship_fields("a->b");
    EXPECT_EQ(line.in, "");
    line.in = "zone";
    ASSERT_TRUE(doc.update(line));
    EXPECT_NE(doc.text().find("a -> b in zone"), std::string::npos) << doc.text();
    EXPECT_EQ(doc.relationship_fields("a->b")->in, "zone");
}

TEST(ElementFields, CommittingAnotherFieldLeavesTheMembersAndMultiplicitiesAsWritten)
{
    const std::string text = "model {\n  a = uml:class\n    attribute \"\"\n    attribute \"  "
                             "padded\"\n    attribute \"x\\ny\"\n"
                             "  b = uml:class\n  a -> b\n    source multiplicity \" 1\"\n}\n";
    Document doc(text, "/nonexistent/x.draw");
    doc.refresh();
    ElementFields a = *doc.fields("a");
    a.name = "A";
    ASSERT_TRUE(doc.update(a));
    EXPECT_EQ(doc.text(),
        "model {\n  a = uml:class \"A\"\n    attribute \"\"\n    attribute \"  padded\"\n"
        "    attribute \"x\\ny\"\n  b = uml:class\n  a -> b\n    source multiplicity \" 1\"\n}\n");
    RelationshipFields r = *doc.relationship_fields("a->b");
    r.label = "has";
    ASSERT_TRUE(doc.update(r));
    EXPECT_NE(
        doc.text().find("a -> b \"has\"\n    source multiplicity \" 1\"\n"), std::string::npos)
        << doc.text();
}

TEST(Fields, TheOnFieldTakesANamedLine)
{
    const Model model
        = dsl::parse("model {\n  a = class\n  b = class\n  enrol = a -> b\n  c = class on enrol\n"
                     "  d = class\n}\n")
              .model;
    const Element& c = *model.elements.find("c");
    ElementFields f = fields_of(c);
    EXPECT_EQ(f.on, "enrol");
    EXPECT_EQ(apply_fields(c, f, &model), c); // left as it was, it stays
    f.on = "d";
    Element on_d = apply_fields(c, f, &model);
    EXPECT_EQ(on_d.on, std::optional<std::string>("d"));
    EXPECT_FALSE(on_d.on_relationship);
    const Element& d = *model.elements.find("d");
    ElementFields g = fields_of(d);
    g.on = "enrol";
    EXPECT_EQ(apply_fields(d, g, &model).on_relationship, std::optional<std::string>("enrol"));
    // Without the model, and for a derived id, the text is an element's.
    EXPECT_EQ(apply_fields(d, g).on, std::optional<std::string>("enrol"));
    g.on = "a->b";
    EXPECT_EQ(apply_fields(d, g, &model).on, std::optional<std::string>("a->b"));
}

TEST(FieldChoices, NotationsComeFromTheLibraries)
{
    auto bundle = std::make_shared<const Json>(*library::parse_bundle(
        R"({"format":"diadraw-library","formatVersion":1,"name":"acme","version":"1.0.0","license":"MIT",
          "kinds":{"thing":{"base":"rect"}},"notations":{"chen":{"label":"Chen"},"idef1x":{}}})"));
    auto set
        = library::resolve_uses({ { "acme", "^1", "a" } }, { library::memory_source({ bundle }) })
              .set;
    FieldChoices c = library_choices(set);
    ASSERT_EQ(c.notations.size(), 2u);
    EXPECT_EQ(c.notations[0].value, "a:chen");
    EXPECT_EQ(c.notations[0].label, "Chen");
    EXPECT_EQ(c.notations[0].group, "a");
    EXPECT_EQ(c.notations[1].label, "Idef1x");
    EXPECT_TRUE(library_choices(library::LibrarySet { }).notations.empty());
}

TEST(FieldChoices, TheDocumentListsTheNotationsItsChoicesHave)
{
    // No built-in library declares notations yet; the list is the choices' own, kept between calls.
    Document doc("use \"bpmn@^1\" as bpmn\nmodel {\n}\n", "/nonexistent/x.draw");
    const auto& notations = doc.notations();
    EXPECT_EQ(notations, doc.choices().notations);
    EXPECT_EQ(&notations, &doc.notations());
}

} // namespace field_editors_test
