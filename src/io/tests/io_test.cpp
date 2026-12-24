// Import infrastructure: identifiers, HTML text, codecs, the XML reader, format detection, the
// stencil reader and the model builder. The importers themselves were checked against the
// TypeScript importers over the corpus (see src/README.md); each has its own test file.

#include <gtest/gtest.h>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/codec.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/drawio_stencil.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/io/xml.hpp"
#include "helpers.hpp"
#include "io_test_helpers.hpp"

namespace io_test {

using namespace dd;
using namespace dd::io;
using test::io_helpers::deflate_bomb;
using test::io_helpers::deflate_raw;
using test::io_helpers::own_rule;

TEST(Xml, ReadsChildrenByLocalNameAndTextInOrder)
{
    auto doc = parse_xml(R"(<a:root k="v"><b:item>one<c:x>two</c:x></b:item><item/></a:root>)");
    const XmlNode* root = doc->local_child("root");
    ASSERT_TRUE(root);
    EXPECT_EQ(root->local_children("item").size(), 2U);
    EXPECT_EQ(text_of(root->local_child("item")), "onetwo");
    EXPECT_EQ(text_of(root->local_child("missing")), "");
    EXPECT_EQ(root->attr_or("k"), "v");
    EXPECT_EQ(root->attr_or("missing"), "");
    EXPECT_EQ(root->attr_or("missing", "fallback"), "fallback");
    EXPECT_TRUE(root->attr_is("k", "v"));
    EXPECT_FALSE(root->attr_is("missing", ""));
    EXPECT_EQ(local_name("bpmn:task"), "task");
    EXPECT_EQ(local_name("task"), "task");
}

TEST(Identifiers, FollowTheDslRules)
{
    EXPECT_EQ(to_identifier("Order service"), "Order_service");
    EXPECT_EQ(to_identifier("Café Ünïcödé"), "Cafe_Unicode");
    EXPECT_EQ(to_identifier("42 things"), "n42_things");
    EXPECT_EQ(to_identifier("layout"), "layout_");
    EXPECT_EQ(to_identifier("tag"), "tag_"); // starts a tag in a selector
    EXPECT_EQ(to_identifier("***"), "node");
    EXPECT_EQ(to_identifier("", "main"), "main");
    EXPECT_EQ(to_identifier("ﬁle"), "file"); // a compatibility ligature
}

TEST(Labels, PlainTextAndHtml)
{
    EXPECT_EQ(plain_text("<b>Bold</b><br/>and &amp; &#x41;&#66;  more "), "Bold and & AB more");
    EXPECT_EQ(html_to_text("<div>One</div><div>Two&nbsp;&nbsp;three</div><br><br><br><br>End"),
        "One\nTwo three\n\nEnd");
}

TEST(Codec, Base64LikeAtob)
{
    EXPECT_EQ(base64_decode("aGVs bG8=\n"), std::optional<std::string>("hello"));
    EXPECT_EQ(base64_decode("aGVsbG8"), std::optional<std::string>("hello"));
    EXPECT_FALSE(base64_decode("a").has_value());
    EXPECT_FALSE(base64_decode("a$==").has_value());
}

TEST(Codec, InflateRawAndZlib)
{
    // "hello" compressed with zlib (78 9c ...) and as raw deflate (the same without the wrapper).
    const std::string zlib("\x78\x9c\xcb\x48\xcd\xc9\xc9\x07\x00\x06\x2c\x02\x15", 13);
    EXPECT_EQ(dd::test::ok(inflate_zlib(zlib)), "hello");
    EXPECT_EQ(dd::test::ok(inflate_raw(zlib.substr(2, zlib.size() - 6))), "hello");
    auto bad = inflate_raw("not deflate");
    ASSERT_FALSE(bad);
    EXPECT_FALSE(is_too_large(bad.error()));
    EXPECT_FALSE(inflate_zlib(zlib.substr(0, 6))); // truncated
    EXPECT_EQ(dd::test::ok(gunzip("plain")), "plain");
}

TEST(Codec, InflateStopsAtItsLimit)
{
    const std::string text(5000, 'x');
    const std::string raw = deflate_raw(text);
    EXPECT_LT(raw.size(), 100u); // the kind of ratio a decompression bomb relies on
    EXPECT_EQ(dd::test::ok(inflate_raw(raw, text.size())), text);
    auto over = inflate_raw(raw, text.size() - 1);
    ASSERT_FALSE(over);
    EXPECT_TRUE(is_too_large(over.error()));
    EXPECT_EQ(over.error().message, "The decompressed data is larger than 4999 bytes");
    auto gz = gunzip(gzip(text), 1000);
    ASSERT_FALSE(gz);
    EXPECT_TRUE(is_too_large(gz.error()));
    auto none = inflate_raw(raw, 0);
    ASSERT_FALSE(none);
    EXPECT_TRUE(is_too_large(none.error()));
}

TEST(Codec, InflateRefusesABombPastTheDefaultLimit)
{
    // A few tens of KB that would decompress to more than 64 MiB; refused without allocating it
    // all.
    const std::string& bomb = deflate_bomb();
    EXPECT_LT(bomb.size(), 100'000u);
    auto out = inflate_raw(bomb);
    ASSERT_FALSE(out);
    EXPECT_EQ(out.error().message, "The decompressed data is larger than 64 MiB");
    const std::string zipped
        = std::string("\x1F\x8B\x08\x00\x00\x00\x00\x00\x02\xFF", 10) + bomb + "CRC!SIZE";
    auto unzipped = gunzip(zipped);
    ASSERT_FALSE(unzipped);
    EXPECT_TRUE(is_too_large(unzipped.error()));
}

TEST(Codec, DecodeUriComponent)
{
    EXPECT_EQ(decode_uri_component("%3Cmx%20a%3D%22%C3%A9%22%3E"),
        std::optional<std::string>("<mx a=\"\xC3\xA9\">"));
    EXPECT_FALSE(decode_uri_component("%E0%A4%A").has_value());
    EXPECT_FALSE(decode_uri_component("%C0%80").has_value()); // overlong
    EXPECT_EQ(safe_decode_uri("100%"), "100%");
}

TEST(Codec, PercentEncode)
{
    EXPECT_EQ(percent_encode("macOS 15.1"), "macOS%2015.1");
    EXPECT_EQ(percent_encode("Linux (GTK)"), "Linux%20%28GTK%29");
    EXPECT_EQ(percent_encode("a&b=c?d#e+f/g"), "a%26b%3Dc%3Fd%23e%2Bf%2Fg");
    EXPECT_EQ(percent_encode("-._~AZaz09"), "-._~AZaz09");
    EXPECT_EQ(percent_encode("\xC3\x9C"), "%C3%9C");
    EXPECT_EQ(percent_encode("\xFF"), "%FF");
    EXPECT_EQ(percent_encode(std::string_view("a\0b", 3)), "a%00b");
    EXPECT_EQ(percent_encode(""), "");
    for (std::string_view s : { "plain", "100% & more", "Ünïcode ✓ (x)", "a\nb\tc" }) {
        EXPECT_EQ(decode_uri_component(percent_encode(s)), std::optional<std::string>(s));
    }
}

TEST(Xml, ReadsElementsAttributesAndTextForgivingly)
{
    auto doc = parse_xml(
        "<?xml version='1.0'?><!-- c --><root a=\"1 &amp; 2\" b='x' a=\"3\">"
        "text &lt;here&gt;<child/><![CDATA[<raw>]]>< stray<other x=\"y\">in</other></root>");
    ASSERT_EQ(doc->children.size(), 1u);
    const XmlNode& root = *doc->children[0];
    EXPECT_EQ(root.name, "root");
    EXPECT_EQ(*root.attr("a"), "3"); // a repeated attribute takes the last value…
    EXPECT_EQ(root.attrs.front().first, "a"); // …in its first place
    EXPECT_EQ(*root.attr("b"), "x");
    EXPECT_EQ(root.text, "text <here><raw> stray");
    ASSERT_EQ(root.children.size(), 2u);
    EXPECT_EQ(root.children[1]->text, "in");
}

TEST(Import, DetectsFormats)
{
    EXPECT_EQ(detect_format("a.mmd", ""), std::optional<Format>(Format::Mermaid));
    EXPECT_EQ(detect_format("a.drawio.png", ""), std::optional<Format>(Format::Drawio));
    EXPECT_EQ(detect_format("a.txt", "<mxfile>"), std::optional<Format>(Format::Drawio));
    EXPECT_EQ(
        detect_format("a.txt", "\n  flowchart LR\nA-->B"), std::optional<Format>(Format::Mermaid));
    EXPECT_EQ(detect_format("a.txt", "@startuml"), std::optional<Format>(Format::PlantUml));
    EXPECT_FALSE(detect_format("a.txt", "hello").has_value());
    // A keyword at the start of any line, after blanks, and only as a whole word.
    EXPECT_EQ(detect_format("a.txt", "// c\r\n\tworkspace {\r\n}"),
        std::optional<Format>(Format::Structurizr));
    EXPECT_EQ(detect_format("a.txt", "x\ngraph"), std::optional<Format>(Format::Mermaid));
    EXPECT_FALSE(detect_format("a.txt", "workspaces\ngraphs\nflowchart_x\n").has_value());
    EXPECT_FALSE(detect_format("a.txt", "a workspace\nthe graph").has_value());
    EXPECT_FALSE(detect_format("a.txt", "").has_value());
    EXPECT_EQ(detect_format("a.txt", "x\rgraph"), std::optional<Format>(Format::Mermaid));
    EXPECT_EQ(
        detect_format("a.txt", " \t\n workspace"), std::optional<Format>(Format::Structurizr));
    EXPECT_EQ(detect_format("a.txt", "\xEF\xBB\xBFworkspace {"),
        std::optional<Format>(Format::Structurizr));
    // Linear on many blank lines, matching or not.
    EXPECT_EQ(detect_format("a.txt", "x" + std::string(20000, '\n') + "graph"),
        std::optional<Format>(Format::Mermaid));
    // The other diagram types, by a header no other text starts with, after front matter and
    // comments.
    EXPECT_EQ(detect_format("a.txt", "%% notes\nsequenceDiagram\n  A->>B: hi"),
        std::optional<Format>(Format::Mermaid));
    EXPECT_EQ(detect_format("a.txt", "---\ntitle: x\n---\nerDiagram\n"),
        std::optional<Format>(Format::Mermaid));
    EXPECT_EQ(detect_format("a.txt", "C4Context\n"), std::optional<Format>(Format::Mermaid));
    EXPECT_EQ(detect_format("a.txt", "pie title Pets\n"), std::nullopt);
    EXPECT_EQ(detect_format("a.txt", "hello\nsequenceDiagram\n"), std::nullopt);
    EXPECT_FALSE(detect_format("a.txt", "x" + std::string(20000, '\n') + "z").has_value());
}

TEST(Codec, HashesAndGzip)
{
    auto hex = [](const std::string& raw) {
        std::string out;
        for (unsigned char c : raw) {
            out.push_back("0123456789abcdef"[c >> 4]);
            out.push_back("0123456789abcdef"[c & 15]);
        }
        return out;
    };
    EXPECT_EQ(hex(sha256("")), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    EXPECT_EQ(
        hex(sha256("abc")), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(base64_encode("hello"), "aGVsbG8=");
    EXPECT_EQ(base64_encode("hi!"), "aGkh");
    EXPECT_EQ(crc32("123456789"), 0xCBF43926u);
    std::string text(5000, 'x');
    EXPECT_EQ(dd::test::ok(gunzip(gzip(text))), text);
}

TEST(DrawioStencil, ConvertsShapesAndSkipsTheRest)
{
    auto set = dd::io::convert_stencil_set(R"(<shapes name="mxgraph.Test">
    <shape name="Big Box" w="20" h="10" strokewidth="2"><foreground>
      <rect x="0" y="0" w="20" h="10"/><fillstroke/>
      <save/><strokecolor color="none"/><ellipse x="5" y="2" w="4" h="4"/><stroke/><restore/>
    </foreground></shape>
    <shape name="Big Box" w="5" h="5"><foreground><path><move x="0" y="0"/><line x="5" y="5"/></path><fill/></foreground></shape>
    <shape name="Empty" w="0" h="5"/>
    <shape name="Nothing" w="5" h="5"><foreground><text str="x"/></foreground></shape>
  </shapes>)",
        "test.xml");
    EXPECT_EQ(set.name, "mxgraph.test");
    ASSERT_EQ(set.shapes.size(), 2u);
    EXPECT_EQ(set.shapes[0].id, "big_box");
    EXPECT_EQ(set.shapes[1].id, "big_box_");
    EXPECT_EQ(set.shapes[0].style, "mxgraph.test.big_box");
    EXPECT_EQ(set.shapes[0].body,
        "<path d=\"M0 0 h20 v10 h-20 Z\" fill=\"#fffffe\" stroke=\"#000001\" stroke-width=\"2\"/>"
        "<path d=\"M5 4 A2 2 0 1 0 9 4 A2 2 0 1 0 5 4 Z\" fill=\"none\" stroke=\"none\"/>");
    // Only fills: a glyph, in the glyph colour.
    EXPECT_EQ(set.shapes[1].body, "<path d=\"M0 0 L5 5\" fill=\"#374152\" stroke=\"none\"/>");
    ASSERT_EQ(set.skipped.size(), 2u);
    EXPECT_EQ(set.skipped[0].reason, "no size");
    EXPECT_EQ(set.skipped[1].reason, "nothing drawn");
}

TEST(ModelBuilder, AParticipantIsNotNamedAfterAMessageEnd)
{
    EXPECT_EQ(to_identifier("lost"), "lost_");
    EXPECT_EQ(to_identifier("found"), "found_");
    EXPECT_EQ(to_identifier("new"), "new_");
    EXPECT_EQ(to_identifier("in"), "in_");
}

// An importer lists a scenario view's lifelines in `include`, in the order it read them; the view
// gets `include` only for an element no step names, and `order` only where the steps would put
// the lifelines in another order.
TEST(ModelBuilder, AScenarioViewsLifelinesBecomeAnOrderAndAnIncludeOnlyWhereNeeded)
{
    auto view_of = [](std::vector<std::string> include, const std::string& algorithm = "sequence") {
        ModelBuilder b;
        ElementInit plain;
        plain.kind = "component";
        for (const char* id : { "a", "b", "y", "z" }) {
            b.add_element(id, plain);
        }
        ViewInit init;
        init.algorithm = algorithm;
        init.include = std::move(include);
        init.sequence
            = std::vector<SequenceItem> { SequenceMessage { "a", "b", std::string("hi") } };
        b.add_view("talk", std::move(init));
        ImportResult r = b.result();
        // What it writes reads back the same, with no warning.
        auto back = dsl::parse(dsl::print(r.model));
        EXPECT_TRUE(back.diagnostics.empty()) << back.diagnostics.front().message;
        return *r.model.views.find("talk");
    };
    using Ids = std::vector<std::string>;
    using Hints = std::vector<LayoutHint>;
    // In the steps' order: neither.
    View same = view_of({ "a", "b" });
    EXPECT_TRUE(same.include.empty());
    EXPECT_TRUE(same.hints.empty());
    // In another: an order.
    View other = view_of({ "b", "a" });
    EXPECT_TRUE(other.include.empty());
    EXPECT_EQ(other.hints, (Hints { OrderHint { { "b", "a" } } }));
    // An element no step names keeps the list, with the participants it left out after it.
    View extra = view_of({ "z", "a" });
    EXPECT_EQ(extra.include, (Ids { "z", "a", "b" }));
    EXPECT_EQ(extra.hints, (Hints { OrderHint { { "z", "a", "b" } } }));
    // Elements no step names are drawn in the model's order without an `order`.
    View model_order = view_of({ "a", "b", "y", "z" });
    EXPECT_EQ(model_order.include, (Ids { "a", "b", "y", "z" }));
    EXPECT_TRUE(model_order.hints.empty());
    View reversed = view_of({ "a", "b", "z", "y" });
    EXPECT_EQ(reversed.hints, (Hints { OrderHint { { "a", "b", "z", "y" } } }));
    // So does a wildcard, which picks more than the participants.
    View wild = view_of({ "*", "b" });
    EXPECT_EQ(wild.include, (Ids { "*", "b", "a" }));
    EXPECT_EQ(wild.hints, (Hints { OrderHint { { "b", "a" } } }));
    // On the boxes `order` is the layered layout's, so none is written.
    View boxes = view_of({ "b", "a" }, "layered");
    EXPECT_TRUE(boxes.include.empty());
    EXPECT_TRUE(boxes.hints.empty());
}

TEST(ModelBuilder, AnElementTakesAnotherNameThanAStyledLines)
{
    ModelBuilder b;
    ElementInit plain;
    plain.kind = "process";
    b.add_element("a", plain);
    b.add_element("b", plain);
    RelationshipInit init;
    init.style = Style { { "dashed", "1" } };
    auto rid = b.add_relationship("a", "b", init);
    ASSERT_TRUE(rid);
    ElementInit later = plain;
    later.style = Style { { "fill", "#fff" } };
    b.add_element(*rid, later);
    ImportResult r = b.result();
    SCOPED_TRACE(dsl::print(r.model));
    auto back = dsl::parse(dsl::print(r.model));
    for (const auto& d : back.diagnostics) {
        EXPECT_EQ(d.severity, dsl::Severity::Warning) << d.message;
    }
    EXPECT_EQ(dsl::print(back.model), dsl::print(r.model));
    // The line keeps its name and its block; the element takes another, with its own.
    ASSERT_TRUE(own_rule(r.model, *rid));
    EXPECT_TRUE(own_rule(r.model, *rid)->find("dashed"));
    EXPECT_TRUE(r.model.relationships.contains(*rid));
    ASSERT_TRUE(own_rule(r.model, *rid + "2"));
    EXPECT_TRUE(own_rule(r.model, *rid + "2")->find("fill"));
    EXPECT_TRUE(r.model.elements.contains(*rid + "2"));
}

} // namespace io_test
