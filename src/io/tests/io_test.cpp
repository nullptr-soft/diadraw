// Import infrastructure: identifiers, HTML text, codecs and the XML reader. The importers
// themselves were checked against the TypeScript importers over the corpus (see src/README.md).

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <set>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <tuple>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/diadraw.h"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/codec.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/drawio_stencil.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/io/plantuml.hpp"
#include "diadraw/io/structurizr.hpp"
#include "diadraw/io/xml.hpp"
#include "host/diagram.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/display_list.hpp"
#include "diadraw/render/svg.hpp"
#include "../src/drawio_er.hpp"
#include "drawio_test_helpers.hpp"
#include "helpers.hpp"

namespace io_test {

using namespace dd;
using namespace dd::io;

namespace {

std::vector<std::string> lines_in(const Element& e, std::string_view name) { return test::compartment_lines_of(e, name); }

/// The look an importer gave an item, as the style block that names it (`style db { … }`).
const Style* own_rule(const Model& model, const std::string& id) {
  for (const auto& rule : model.styles)
    if (rule.kind == id && !rule.tag) return &rule.style;
  return nullptr;
}

}  // namespace

TEST(Identifiers, FollowTheDslRules) {
  EXPECT_EQ(to_identifier("Order service"), "Order_service");
  EXPECT_EQ(to_identifier("Café Ünïcödé"), "Cafe_Unicode");
  EXPECT_EQ(to_identifier("42 things"), "n42_things");
  EXPECT_EQ(to_identifier("layout"), "layout_");
  EXPECT_EQ(to_identifier("tag"), "tag_");  // starts a tag in a selector
  EXPECT_EQ(to_identifier("***"), "node");
  EXPECT_EQ(to_identifier("", "main"), "main");
  EXPECT_EQ(to_identifier("ﬁle"), "file");  // a compatibility ligature
}

TEST(Labels, PlainTextAndHtml) {
  EXPECT_EQ(plain_text("<b>Bold</b><br/>and &amp; &#x41;&#66;  more "), "Bold and & AB more");
  EXPECT_EQ(html_to_text("<div>One</div><div>Two&nbsp;&nbsp;three</div><br><br><br><br>End"), "One\nTwo three\n\nEnd");
}

TEST(Codec, Base64LikeAtob) {
  EXPECT_EQ(base64_decode("aGVs bG8=\n"), std::optional<std::string>("hello"));
  EXPECT_EQ(base64_decode("aGVsbG8"), std::optional<std::string>("hello"));
  EXPECT_FALSE(base64_decode("a").has_value());
  EXPECT_FALSE(base64_decode("a$==").has_value());
}

TEST(Codec, InflateRawAndZlib) {
  // "hello" compressed with zlib (78 9c ...) and as raw deflate (the same without the wrapper).
  const std::string zlib("\x78\x9c\xcb\x48\xcd\xc9\xc9\x07\x00\x06\x2c\x02\x15", 13);
  EXPECT_EQ(dd::test::ok(inflate_zlib(zlib)), "hello");
  EXPECT_EQ(dd::test::ok(inflate_raw(zlib.substr(2, zlib.size() - 6))), "hello");
  auto bad = inflate_raw("not deflate");
  ASSERT_FALSE(bad);
  EXPECT_FALSE(is_too_large(bad.error()));
  EXPECT_FALSE(inflate_zlib(zlib.substr(0, 6)));  // truncated
  EXPECT_EQ(dd::test::ok(gunzip("plain")), "plain");
}

namespace {

/// Raw deflate of `bytes`: the gzip body without its 10-byte header and 8-byte trailer.
std::string deflate_raw(std::string_view bytes) {
  std::string gz = gzip(bytes);
  return gz.substr(10, gz.size() - 18);
}

/// Raw deflate of `kMaxInflatedSize + 1` bytes of '<': a few tens of KB. Built once, as
/// compressing it takes a while under the sanitizers.
const std::string& deflate_bomb() {
  static const std::string bomb = deflate_raw(std::string(kMaxInflatedSize + 1, '<'));
  return bomb;
}

/// The import budget of the tests that need not use the real one: 1 MiB, so they run on KB.
constexpr std::size_t kSmallBudget = std::size_t{1} << 20;

}  // namespace

TEST(Codec, InflateStopsAtItsLimit) {
  const std::string text(5000, 'x');
  const std::string raw = deflate_raw(text);
  EXPECT_LT(raw.size(), 100u);  // the kind of ratio a decompression bomb relies on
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

TEST(Codec, InflateRefusesABombPastTheDefaultLimit) {
  // A few tens of KB that would decompress to more than 64 MiB; refused without allocating it all.
  const std::string& bomb = deflate_bomb();
  EXPECT_LT(bomb.size(), 100'000u);
  auto out = inflate_raw(bomb);
  ASSERT_FALSE(out);
  EXPECT_EQ(out.error().message, "The decompressed data is larger than 64 MiB");
  const std::string zipped = std::string("\x1F\x8B\x08\x00\x00\x00\x00\x00\x02\xFF", 10) + bomb + "CRC!SIZE";
  auto unzipped = gunzip(zipped);
  ASSERT_FALSE(unzipped);
  EXPECT_TRUE(is_too_large(unzipped.error()));
}

TEST(Codec, DecodeUriComponent) {
  EXPECT_EQ(decode_uri_component("%3Cmx%20a%3D%22%C3%A9%22%3E"), std::optional<std::string>("<mx a=\"\xC3\xA9\">"));
  EXPECT_FALSE(decode_uri_component("%E0%A4%A").has_value());
  EXPECT_FALSE(decode_uri_component("%C0%80").has_value());  // overlong
  EXPECT_EQ(safe_decode_uri("100%"), "100%");
}

TEST(Codec, PercentEncode) {
  EXPECT_EQ(percent_encode("macOS 15.1"), "macOS%2015.1");
  EXPECT_EQ(percent_encode("Linux (GTK)"), "Linux%20%28GTK%29");
  EXPECT_EQ(percent_encode("a&b=c?d#e+f/g"), "a%26b%3Dc%3Fd%23e%2Bf%2Fg");
  EXPECT_EQ(percent_encode("-._~AZaz09"), "-._~AZaz09");
  EXPECT_EQ(percent_encode("\xC3\x9C"), "%C3%9C");
  EXPECT_EQ(percent_encode("\xFF"), "%FF");
  EXPECT_EQ(percent_encode(std::string_view("a\0b", 3)), "a%00b");
  EXPECT_EQ(percent_encode(""), "");
  for (std::string_view s : {"plain", "100% & more", "Ünïcode ✓ (x)", "a\nb\tc"})
    EXPECT_EQ(decode_uri_component(percent_encode(s)), std::optional<std::string>(s));
}

TEST(Xml, ReadsElementsAttributesAndTextForgivingly) {
  auto doc = parse_xml(
      "<?xml version='1.0'?><!-- c --><root a=\"1 &amp; 2\" b='x' a=\"3\">"
      "text &lt;here&gt;<child/><![CDATA[<raw>]]>< stray<other x=\"y\">in</other></root>");
  ASSERT_EQ(doc->children.size(), 1u);
  const XmlNode& root = *doc->children[0];
  EXPECT_EQ(root.name, "root");
  EXPECT_EQ(*root.attr("a"), "3");  // a repeated attribute takes the last value…
  EXPECT_EQ(root.attrs.front().first, "a");  // …in its first place
  EXPECT_EQ(*root.attr("b"), "x");
  EXPECT_EQ(root.text, "text <here><raw> stray");
  ASSERT_EQ(root.children.size(), 2u);
  EXPECT_EQ(root.children[1]->text, "in");
}

TEST(Drawio, ImportsAPlainFileWithGeometry) {
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Start" style="ellipse;fillColor=#dae8fc;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="&lt;b&gt;Check&lt;/b&gt;" style="rhombus;html=1;" vertex="1" parent="1">
      <mxGeometry x="200" y="10" width="80" height="80" as="geometry"/></mxCell>
    <mxCell id="e" value="go" style="endArrow=open;dashed=1;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="150" y="40"/></Array></mxGeometry></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  EXPECT_TRUE(r.report.dropped.empty());
  ASSERT_EQ(r.model.elements.size(), 2u);
  const Element& b = *r.model.elements.find("Check");
  EXPECT_EQ(b.kind, "decision");
  EXPECT_EQ(b.shape, std::optional<std::string>("rhombus"));
  ASSERT_EQ(r.model.relationships.size(), 1u);
  const Relationship& e = *r.model.relationships.begin();
  EXPECT_EQ(e.label, std::optional<std::string>("go"));
  ASSERT_TRUE(e.style && e.style->find("dashed"));
  EXPECT_EQ(*e.style->find("dashed"), "1");
  const View& v = *r.model.views.find("Main");
  EXPECT_EQ(v.layout.algorithm, "fixed");
  ASSERT_EQ(v.hints.size(), 3u);
  EXPECT_EQ(std::get<PinAtHint>(v.hints[0]).x, 10);
  EXPECT_EQ(std::get<RouteHint>(v.hints[2]).points, (std::vector<Point2>{{150, 40}}));
}

TEST(Drawio, LeavesOutItsPropertiesButTheIdWhenAsked) {
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Start" style="ellipse;fillColor=#dae8fc;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <object id="b" label="&lt;b&gt;Check&lt;/b&gt;" owner="ops"><mxCell style="rhombus;html=1;" vertex="1" parent="1">
      <mxGeometry x="200" y="10" width="80" height="80" as="geometry"/></mxCell></object>
    <mxCell id="e" value="go" style="endArrow=open;dashed=1;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  const ImportResult kept = import_drawio(xml);
  DrawioOptions options;
  options.keep_properties = false;
  const ImportResult dropped = import_drawio(xml, options);
  const Element& check = *dropped.model.elements.find("Check");
  EXPECT_TRUE(kept.model.elements.find("Check")->properties.find("drawio.label"));
  EXPECT_EQ(check.properties, (Properties{{"drawio.id", "b"}, {"owner", "ops"}}));  // its own data stays
  EXPECT_EQ(dropped.model.elements.find("Start")->properties, (Properties{{"drawio.id", "a"}}));
  EXPECT_EQ(dropped.model.relationships.begin()->properties, (Properties{{"drawio.id", "e"}}));
  // Nothing else changes: the look is draw.io's still, and the views draw the same.
  Model stripped = kept.model;
  drop_drawio_properties(stripped);
  EXPECT_EQ(stripped, dropped.model);
  const std::string text = dsl::print(dropped.model);
  EXPECT_EQ(text.find("drawio.style"), std::string::npos) << text;
  auto back = dsl::parse(text);
  EXPECT_TRUE(back.diagnostics.empty()) << text;
  const LibraryArt art = test::builtin_art(kept.model);
  auto before = host::render_view(kept.model, "Main", art);
  auto after = host::render_view(back.model, "Main", art);
  ASSERT_TRUE(before && after);
  EXPECT_EQ(before->svg, after->svg);
}

TEST(Drawio, ImportsWriteTheirStyleBlocksLast) {
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Start" style="ellipse;fillColor=#dae8fc;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  const ImportResult imported = import_drawio(xml);
  const Model& m = imported.model;
  ASSERT_FALSE(m.styles.empty());
  const std::string last = host::print_imported(m);
  EXPECT_TRUE(last.starts_with("model {")) << last;
  EXPECT_LT(last.find("view Main"), last.find("style tag")) << last;
  EXPECT_TRUE(last.ends_with("}\n")) << last;
  EXPECT_FALSE(last.ends_with("\n\n")) << last;
  // The same document in another order.
  auto first = dsl::parse(dsl::print(m));
  auto again = dsl::parse(last);
  EXPECT_TRUE(again.diagnostics.empty()) << last;
  EXPECT_EQ(first.model, again.model);
  // Nothing to put last: the text is the canonical one.
  Model plain = m;
  plain.styles.clear();
  EXPECT_EQ(host::print_imported(plain), dsl::print(plain));
}

namespace {

const char* const kOnePage =
    R"(<mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>)"
    R"(<mxCell id="a" value="Start" vertex="1" parent="1"><mxGeometry x="10" y="20" width="80" height="40" as="geometry"/>)"
    R"(</mxCell></root></mxGraphModel>)";

/// A `<diagram>` whose page is compressed as draw.io does it (base64 of raw deflate).
std::string compressed_page(const std::string& name, std::string_view xml) {
  return "<diagram name=\"" + name + "\">" + base64_encode(deflate_raw(xml)) + "</diagram>";
}

/// A page of `size` bytes: a model padded with a comment, which deflate shrinks a thousandfold.
std::string padded_page(std::size_t size) {
  std::string xml = kOnePage;
  xml.insert(xml.size() - std::string_view("</root></mxGraphModel>").size(), "<!--");
  std::string pad(size - xml.size() - 3, ' ');
  xml.insert(xml.size() - std::string_view("</root></mxGraphModel>").size(), pad + "-->");
  return xml;
}

}  // namespace

TEST(Drawio, ImportsACompressedPage) {
  ImportResult r = import_drawio("<mxfile>" + compressed_page("Main", kOnePage) + "</mxfile>");
  EXPECT_TRUE(r.report.dropped.empty());
  EXPECT_EQ(r.model.elements.size(), 1u);
}

TEST(Drawio, RefusesACompressedPagePastTheLimit) {
  const std::string file = "<mxfile><diagram name=\"Bomb\">" + base64_encode(deflate_bomb()) + "</diagram>" +
                           compressed_page("Fine", kOnePage) + "</mxfile>";
  EXPECT_LT(file.size(), 200'000u);
  ImportResult r = import_drawio(file);
  ASSERT_EQ(r.report.dropped.size(), 1u);
  EXPECT_EQ(r.report.dropped[0].message,
            "Page \"Bomb\" could not be decompressed: the file would decompress to more than 64 MiB in all");
  EXPECT_EQ(r.model.elements.size(), 1u);  // the other page still imports
}

TEST(Drawio, CapsTheCompressedPagesTogether) {
  // Each page fits on its own, but three of them pass the limit: the third is refused.
  const std::string page = compressed_page("P", padded_page(kSmallBudget / 2 - 1024));
  ImportResult r = import_drawio("<mxfile>" + page + page + page + "</mxfile>", {.max_inflated = kSmallBudget});
  ASSERT_EQ(r.report.dropped.size(), 1u);
  EXPECT_EQ(r.report.dropped[0].message,
            "Page \"P\" could not be decompressed: the file would decompress to more than 1 MiB in all");
}

TEST(Drawio, CountsCompressedPagesBeforeUriDecoding) {
  // draw.io URI-encodes a page before deflating it, which can triple its size; the budget counts
  // what was decompressed, so two pages of 600 KB of escapes exceed 1 MiB though each decodes smaller.
  std::string xml = std::string(kOnePage);
  std::string encoded;
  for (char c : xml) encoded += c == '<' ? "%3C" : c == '>' ? "%3E" : c == '"' ? "%22" : std::string(1, c);
  encoded.insert(encoded.size() - std::string_view("%3C/root%3E%3C/mxGraphModel%3E").size(), "%3C!--");
  std::string pad;
  while (pad.size() < 600'000) pad += "%20";
  encoded.insert(encoded.size() - std::string_view("%3C/root%3E%3C/mxGraphModel%3E").size(), pad + "--%3E");
  const std::string page = "<diagram name=\"P\">" + base64_encode(deflate_raw(encoded)) + "</diagram>";
  ImportResult r = import_drawio("<mxfile>" + page + page + "</mxfile>", {.max_inflated = kSmallBudget});
  ASSERT_EQ(r.report.dropped.size(), 1u);
  EXPECT_NE(r.report.dropped[0].message.find("more than 1 MiB in all"), std::string::npos);
  EXPECT_EQ(r.model.elements.size(), 1u);
}

TEST(Drawio, ReadsALargeContentAttributeOfAnSvg) {
  std::string page = padded_page(300'000);
  std::string escaped;
  for (char c : page) escaped += c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '"' ? "&quot;" : std::string(1, c);
  const std::string svg = "<?xml version=\"1.0\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"10\"\n content=\"" +
                          escaped + "\"><g/></svg>";
  DrawioFile file = read_drawio_file(svg);
  EXPECT_EQ(file.xml, std::optional<std::string>(page));
  EXPECT_EQ(file.inflated, 0u);
  DrawioFile compressed = read_drawio_file("<svg  data-x=\"<svg\" content=\"" +
                                           base64_encode(deflate_raw("<mxfile>" + page + "</mxfile>")) + "\"/>");
  EXPECT_EQ(compressed.xml, std::optional<std::string>("<mxfile>" + page + "</mxfile>"));
  EXPECT_EQ(compressed.inflated, page.size() + std::string_view("<mxfile></mxfile>").size());
  EXPECT_EQ(read_drawio_file("<svgx content=\"&lt;a/&gt;\"/><svg width=\"1\"/>").problem,
            std::optional<std::string>("SVG has no embedded draw.io diagram"));
}

TEST(Drawio, FindsTheSvgContentAttributeInLinearTime) {
  // Many tags, tags never closed and a quote never closed: each would take minutes if every
  // <svg searched the rest of the file again.
  std::string many;
  for (int i = 0; i < 400'000; ++i) many += "<svg>";
  std::string open_tags;
  for (int i = 0; i < 400'000; ++i) open_tags += "<svg ";
  std::string open_quotes;
  for (int i = 0; i < 200'000; ++i) open_quotes += "<svg xcontent=\"";
  for (const std::string* text : {&many, &open_tags, &open_quotes}) {
    auto start = std::chrono::steady_clock::now();
    EXPECT_EQ(read_drawio_file(*text).problem, std::optional<std::string>("SVG has no embedded draw.io diagram"));
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(2));
  }
}

TEST(Drawio, RefusesACompressedSvgOrPngDiagramPastTheLimit) {
  const std::string bomb = deflate_raw(std::string(kSmallBudget + 1, '<'));
  DrawioFile svg = read_drawio_file("<svg content=\"" + base64_encode(bomb) + "\"></svg>", kSmallBudget);
  EXPECT_FALSE(svg.xml);
  EXPECT_EQ(svg.problem, std::optional<std::string>("The SVG's draw.io diagram could not be decompressed: "
                                                    "The decompressed data is larger than 1 MiB"));
  // A PNG with a zTXt chunk `mxfile` (keyword, NUL, method 0, zlib data).
  std::string zlib = "\x78\x9c" + bomb;
  std::string chunk = std::string("mxfile\0\0", 8) + zlib;
  auto be32 = [](std::size_t v) {
    std::string out;
    for (int i = 3; i >= 0; --i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
    return out;
  };
  std::string png = std::string("\x89PNG\r\n\x1a\n", 8) + be32(chunk.size()) + "zTXt" + chunk + "CRC!";
  DrawioFile from_png = read_drawio_file(png, kSmallBudget);
  EXPECT_FALSE(from_png.xml);
  EXPECT_EQ(from_png.problem, std::optional<std::string>("The PNG's draw.io diagram could not be decompressed: "
                                                         "The decompressed data is larger than 1 MiB"));
  // import_drawio gives the file its budget too.
  ImportResult imported = import_drawio(png, {.max_inflated = kSmallBudget});
  ASSERT_EQ(imported.report.dropped.size(), 1u);
  EXPECT_EQ(imported.report.dropped[0].message, *from_png.problem);
  // A chunk that is not deflate data reports that no diagram is embedded.
  std::string junk = std::string("mxfile\0\0", 8) + "not zlib";
  DrawioFile malformed =
      read_drawio_file(std::string("\x89PNG\r\n\x1a\n", 8) + be32(junk.size()) + "zTXt" + junk + "CRC!");
  EXPECT_EQ(malformed.problem, std::optional<std::string>("PNG has no embedded draw.io diagram"));
  // A valid chunk counts what it decompressed against the import's budget.
  std::string fine = std::string("mxfile\0\0", 8) + std::string("\x78\x9c\xcb\x48\xcd\xc9\xc9\x07\x00\x06\x2c\x02\x15", 13);
  DrawioFile from_fine =
      read_drawio_file(std::string("\x89PNG\r\n\x1a\n", 8) + be32(fine.size()) + "zTXt" + fine + "CRC!");
  EXPECT_EQ(from_fine.xml, std::optional<std::string>("hello"));  // zlib of "hello"
  EXPECT_EQ(from_fine.inflated, 5u);
}

TEST(Drawio, CountsWhatTheFileDecompressedAgainstItsPages) {
  // An SVG whose content decompresses to 600 KB, holding a page that decompresses to 500 KB: each
  // fits a 1 MiB budget alone, but not together.
  const std::string page = compressed_page("P", padded_page(500'000));
  std::string mxfile = "<mxfile>" + page + "<!--";
  constexpr std::string_view kEnd = "--></mxfile>";
  mxfile += std::string(600'000 - mxfile.size() - kEnd.size(), ' ') + std::string(kEnd);
  const std::string svg = "<svg content=\"" + base64_encode(deflate_raw(mxfile)) + "\"/>";
  const DrawioOptions small{.max_inflated = kSmallBudget};
  EXPECT_TRUE(import_drawio("<mxfile>" + page + "</mxfile>", small).report.dropped.empty());
  ImportResult r = import_drawio(svg, small);
  ASSERT_FALSE(r.report.dropped.empty());
  EXPECT_EQ(r.report.dropped[0].message,
            "Page \"P\" could not be decompressed: the file would decompress to more than 1 MiB in all");
}

TEST(Drawio, DecodesNamedEntitiesInLabels) {
  EXPECT_EQ(io::decode_entities("&laquo;a&raquo; &rarr; &rArr; &copy; &mdash; &bogus;"),
            "«a» → ⇒ © — &bogus;");
  EXPECT_EQ(io::html_to_text("&laquo;Annotation&raquo;<br/><b>Component</b>"), "«Annotation»\nComponent");
}

TEST(Drawio, ReadsTheFontStyleOfEachLineOfAnHtmlLabel) {
  EXPECT_EQ(io::html_line_font_styles("&laquo;A&raquo;<br/><b>B</b>", 0), (std::vector<int>{0, 1}));
  // A line is bold only when all of its text is; the cell's fontStyle runs under every line.
  EXPECT_EQ(io::html_line_font_styles("<b>A</b> b<br><i>c</i>", 4), (std::vector<int>{4, 6}));
  // Blank lines collapse as html_to_text collapses them.
  EXPECT_EQ(io::html_line_font_styles("<br><u>x</u><br><br><br>y<br>", 0), (std::vector<int>{4, 0, 0}));
  EXPECT_EQ(io::html_line_font_styles("<strong>a <em>b</em></strong>", 0), (std::vector<int>{1}));
  // A stray </b> closes nothing; a '<' without a '>' is text.
  EXPECT_EQ(io::html_line_font_styles("</b>a<br><b>b", 0), (std::vector<int>{0, 1}));
  EXPECT_EQ(io::html_line_font_styles("a<br><b>c</b> <d <e", 0), (std::vector<int>{0, 0}));
  // A <br> with attributes breaks the line (draw.io writes `<br style="font-size: 16px;">`).
  EXPECT_EQ(io::html_line_font_styles("a<br class=\"x\"><b>b</b>", 0), (std::vector<int>{0, 1}));
  // Inline CSS sets and clears bits: an inner `font-weight: normal` undoes the cell's bold.
  EXPECT_EQ(io::html_line_font_styles("Task 3<br style=\"font-size: 16px;\"><span style=\"font-weight: normal; "
                                      "font-size: 16px;\"><i>New</i></span>",
                                      1),
            (std::vector<int>{1, 2}));
  EXPECT_EQ(io::html_line_font_styles("<span style='font-style:italic;text-decoration: underline line-through'>a"
                                      "</span><br><span style=\"font-weight: 700\">b</span>",
                                      0),
            (std::vector<int>{14, 1}));
  // A closing tag closes the innermost element of its name, whatever is open inside it.
  EXPECT_EQ(io::html_line_font_styles("<b><span>a</b>b</span>", 0).size(), 1U);
}

TEST(Drawio, ReadsAMalformedFontStyleAsDrawioDoes) {
  for (const char* font_style : {"abc", "1e300", "-1e300", "NaN"}) {
    std::string xml = std::string(R"(<mxfile><diagram name="Main"><mxGraphModel><root>
      <mxCell id="0"/><mxCell id="1" parent="0"/>
      <mxCell id="a" vertex="1" parent="1" value="x&lt;br&gt;&lt;b&gt;y&lt;/b&gt;" style="html=1;fontStyle=)") +
                      font_style + R"(;"><mxGeometry x="0" y="0" width="80" height="40" as="geometry"/></mxCell>
    </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Element* a = r.model.elements.begin() == r.model.elements.end() ? nullptr : &*r.model.elements.begin();
    ASSERT_NE(a, nullptr) << font_style;
    ASSERT_TRUE(a->style && a->style->find("lineFontStyles")) << font_style;
    EXPECT_EQ(*a->style->find("lineFontStyles"), "0,1") << font_style;
  }
}

TEST(Drawio, ReadsStrikeThroughAsFontStyleEight) {
  EXPECT_EQ(io::html_line_font_styles("<strike>a</strike><br><s>b</s><br><del>c</del> <b>d</b>", 0),
            (std::vector<int>{8, 8, 0}));
  EXPECT_EQ(io::html_line_font_styles("<b><strike>a</strike></b>", 2), (std::vector<int>{11}));
}

TEST(Drawio, ReadsTheFontStyleOfEachRunOfAnHtmlLabel) {
  using io::FontRun;
  // fig6: one line with a struck-through, a bold, an italic and an underlined word.
  EXPECT_EQ(io::html_font_runs("Text <strike>Text</strike> Text Text <b>Text</b> Text Text <i>Text</i> Text Text "
                               "Text <u>Text</u> Text&nbsp;",
                               0),
            (std::vector<FontRun>{{5, 0}, {4, 8}, {11, 0}, {4, 1}, {11, 0}, {4, 2}, {16, 0}, {4, 4}, {5, 0}}));
  // A run of blanks takes the style of its first blank; a line break that of the run before it.
  EXPECT_EQ(io::html_font_runs("<u>a&nbsp; </u> b<br><b>c</b>", 0),
            (std::vector<FontRun>{{2, 4}, {2, 0}, {1, 1}}));
  // Code points, not bytes: "é" is one.
  EXPECT_EQ(io::html_font_runs("<b>é</b>x", 0), (std::vector<FontRun>{{1, 1}, {1, 0}}));
  EXPECT_EQ(io::html_font_runs("a<br class=\"x\"><b>b</b>", 0), (std::vector<FontRun>{{2, 0}, {1, 1}}));
}

TEST(Drawio, DrawsAGitflowPageAsDrawioDoes) {
  // From a gitflow diagram: a branch's name in a filled, outlined `text` box, and a rounded,
  // dashed line at right angles through a waypoint below its source.
  const char* xml = R"(<mxfile><diagram name="Flow"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="t" value="Feature team 1" vertex="1" parent="1" style="text;html=1;strokeColor=#654E70;fillColor=#e1d5e7;align=center;verticalAlign=middle;whiteSpace=wrap;rounded=0;">
      <mxGeometry x="300" y="200" width="90" height="20" as="geometry"/></mxCell>
    <mxCell id="a" value="" vertex="1" parent="1" style="ellipse;whiteSpace=wrap;html=1;aspect=fixed;">
      <mxGeometry x="80" y="170" width="20" height="20" as="geometry"/></mxCell>
    <mxCell id="b" value="" vertex="1" parent="1" style="ellipse;whiteSpace=wrap;html=1;aspect=fixed;">
      <mxGeometry x="120" y="200" width="20" height="20" as="geometry"/></mxCell>
    <mxCell id="e" edge="1" parent="1" source="a" target="b" style="edgeStyle=orthogonalEdgeStyle;rounded=1;html=1;dashed=1;endArrow=none;">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="90" y="190"/></Array></mxGeometry></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  const Element* box = nullptr;
  for (const auto& e : r.model.elements)
    if (e.name == "Feature team 1") box = &e;
  ASSERT_NE(box, nullptr);
  // A `text` cell with a fill or a line is a box, not bare text; one with neither stays text.
  EXPECT_EQ(box->shape, std::optional<std::string>("rect"));
  EXPECT_EQ(shape_for({"text"}, {{"fillColor", "none"}, {"strokeColor", "none"}}).base, "text");
  EXPECT_EQ(shape_for({"text"}, {{"strokeColor", "#654E70"}}).base, "rect");
  ASSERT_EQ(r.model.relationships.size(), 1u);
  const Relationship& line = *r.model.relationships.begin();
  ASSERT_TRUE(line.style && line.style->find("rounded"));
  EXPECT_EQ(*line.style->find("rounded"), "1");

  auto view = dd::test::ok(resolve_view(r.model, "Flow"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  // draw.io's SegmentConnector: the waypoint is in both of the source's channels, so the target
  // decides, and the line runs on down past the waypoint and in at the target's left.
  const EdgeRoute* route = geometry.edges.find(line.id);
  ASSERT_NE(route, nullptr);
  ASSERT_EQ(route->points.size(), 3u);
  EXPECT_EQ(route->points[0], (Point{90, 190}));
  EXPECT_EQ(route->points[1], (Point{90, 210}));
  EXPECT_EQ(route->points[2], (Point{120, 210}));
  const std::string svg = render_svg(view, geometry);
  const std::string node = dd::test::item_svg(svg, "dd-node", box->id);
  EXPECT_NE(node.find("<rect"), std::string::npos) << node;
  EXPECT_NE(node.find("fill=\"#e1d5e7\""), std::string::npos) << node;
  // In draw.io's 12px, on one line, as draw.io fits it in the box.
  EXPECT_NE(node.find("font-size=\"12\""), std::string::npos) << node;
  EXPECT_NE(node.find("font-family=\"Helvetica"), std::string::npos) << node;
  EXPECT_NE(node.find(">Feature team 1<"), std::string::npos) << node;
  // A line 1px wide, its dashes 3px on and 3px off, with rounded corners.
  const std::string edge = dd::test::item_svg(svg, "dd-edge", escape_xml(line.id));
  EXPECT_NE(edge.find("stroke-width=\"1\""), std::string::npos) << edge;
  EXPECT_NE(edge.find("stroke-dasharray=\"3 3\""), std::string::npos) << edge;
  EXPECT_NE(edge.find(" Q"), std::string::npos) << edge;
}

TEST(Drawio, WritesEachLookOnceAsATagBlock) {
  // Two shapes and a line of one look each, and a shape of another: one block per look, named
  // by its colour and shape, and no style string on a declaration.
  const char* xml = R"(<mxfile><diagram name="Flow"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" vertex="1" parent="1" style="ellipse;whiteSpace=wrap;html=1;fillColor=#dae8fc;strokeColor=#6c8ebf;">
      <mxGeometry x="0" y="0" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="B" vertex="1" parent="1" style="ellipse;whiteSpace=wrap;html=1;fillColor=#dae8fc;strokeColor=#6c8ebf;">
      <mxGeometry x="100" y="0" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="c" value="C" vertex="1" parent="1" style="ellipse;whiteSpace=wrap;html=1;fillColor=#d5e8d4;strokeColor=#82b366;">
      <mxGeometry x="200" y="0" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="e" edge="1" parent="1" source="a" target="b" style="dashed=1;endArrow=none;strokeColor=#82b366;">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  const std::string text = dsl::print(r.model);
  EXPECT_NE(text.find("style tag \"blue ellipse\" {"), std::string::npos) << text;
  EXPECT_NE(text.find("style tag \"green ellipse\" {"), std::string::npos) << text;
  EXPECT_NE(text.find("style relationship tag \"green dashed line\" {"), std::string::npos) << text;
  EXPECT_EQ(text.find("blue ellipse 2"), std::string::npos) << text;  // A and B share theirs
  EXPECT_EQ(text.find(" style \""), std::string::npos) << text;
  EXPECT_NE(text.find("tag \"blue ellipse\" prop \"drawio.id\" \"a\""), std::string::npos) << text;

  // Read back, a view draws each item with the style it was imported with.
  auto parsed = dsl::parse(text);
  ASSERT_TRUE(std::none_of(parsed.diagnostics.begin(), parsed.diagnostics.end(),
                           [](const dsl::Diagnostic& d) { return d.severity == dsl::Severity::Error; }));
  auto imported = dd::test::ok(resolve_view(r.model, "Flow"));
  auto read = dd::test::ok(resolve_view(parsed.model, "Flow"));
  ASSERT_EQ(read.elements.size(), imported.elements.size());
  for (std::size_t i = 0; i < read.elements.size(); ++i) EXPECT_EQ(read.elements[i].style, imported.elements[i].style);
  ASSERT_EQ(read.relationships.size(), 1u);
  EXPECT_EQ(read.relationships[0].style, imported.relationships[0].style);
  // The printed text reads back to itself.
  EXPECT_EQ(dsl::print(parsed.model), text);
}

TEST(Drawio, NamesEachLookByItsColourAndShape) {
  // Colours by their hue, in #rgb or #rrggbb, either case; greys by lightness; a look on two
  // shapes is two looks; and two looks of one name are numbered.
  const char* xml = R"(<mxfile><diagram name="P"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" vertex="1" parent="1" style="ellipse;html=1;fillColor=#DAE8FC;"><mxGeometry width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="B" vertex="1" parent="1" style="rhombus;html=1;fillColor=#DAE8FC;"><mxGeometry x="50" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="c" value="C" vertex="1" parent="1" style="ellipse;html=1;fillColor=#f80;"><mxGeometry x="100" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="d" value="D" vertex="1" parent="1" style="ellipse;html=1;fillColor=#f5f5f5;"><mxGeometry x="150" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="e" value="E" vertex="1" parent="1" style="ellipse;html=1;fillColor=#ffffff;"><mxGeometry x="200" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="f" value="F" vertex="1" parent="1" style="ellipse;html=1;fillColor=#gg0000;strokeColor=#000;"><mxGeometry x="250" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="g" value="G" vertex="1" parent="1" style="ellipse;html=1;fillColor=#dae8fc;fontSize=10;"><mxGeometry x="300" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="h" value="H" vertex="1" parent="1" style="ellipse;html=1;fillColor=none;"><mxGeometry x="350" width="40" height="40" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  const Model m = import_drawio(xml).model;
  auto tag_of = [&](const char* label) {
    for (const auto& e : m.elements)
      if (e.name == label) return e.tags.empty() ? std::string() : e.tags.front();
    return std::string("(none)");
  };
  EXPECT_EQ(tag_of("A"), "blue ellipse");
  EXPECT_EQ(tag_of("B"), "blue rhombus");
  EXPECT_EQ(tag_of("C"), "orange ellipse");
  EXPECT_EQ(tag_of("D"), "grey ellipse");
  EXPECT_EQ(tag_of("E"), "white ellipse");
  EXPECT_EQ(tag_of("F"), "black ellipse");  // a fill that is no colour: named by its stroke
  EXPECT_EQ(tag_of("G"), "blue ellipse 2");
  EXPECT_EQ(tag_of("H"), "plain ellipse");
}

TEST(Drawio, ImportsTextStylesWithinALine) {
  // fig6.drawio: a label with styled words, and three blank labels in styled <div>s.
  const char* xml = R"(<mxfile><diagram name="Page-1"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="b1" parent="1" vertex="1" style="text;html=1;whiteSpace=wrap;strokeColor=none;fillColor=none;align=center;verticalAlign=middle;rounded=0;fontColor=#000000;" value="&lt;div style=&quot;background-color: rgb(18, 19, 20); font-family: Menlo, Monaco, &amp;quot;Courier New&amp;quot;, monospace; line-height: 18px; white-space: pre;&quot;&gt;&lt;div&gt;&lt;br&gt;&lt;/div&gt;&lt;/div&gt;"><mxGeometry height="30" width="60" x="240" y="160" as="geometry"/></mxCell>
    <mxCell id="b2" parent="1" vertex="1" style="text;html=1;whiteSpace=wrap;strokeColor=none;fillColor=none;align=center;verticalAlign=middle;rounded=0;" value="&lt;div style=&quot;color: rgb(187, 190, 191); white-space: pre;&quot;&gt;&lt;br&gt;&lt;/div&gt;"><mxGeometry height="60" width="550" x="-17" y="220" as="geometry"/></mxCell>
    <mxCell id="t" parent="1" vertex="1" style="text;html=1;whiteSpace=wrap;strokeColor=none;fillColor=none;align=center;verticalAlign=middle;rounded=0;" value="Text &lt;strike&gt;Text&lt;/strike&gt; Text Text &lt;b&gt;Text&lt;/b&gt; Text Text &lt;i&gt;Text&lt;/i&gt; Text Text Text &lt;u&gt;Text&lt;/u&gt; Text&amp;nbsp;"><mxGeometry height="75" width="120" x="140" y="223" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  const Element* t = nullptr;
  for (const auto& e : r.model.elements)
    if (e.name.rfind("Text", 0) == 0) t = &e;
  ASSERT_NE(t, nullptr);
  EXPECT_EQ(t->name, "Text Text Text Text Text Text Text Text Text Text Text Text Text");
  ASSERT_TRUE(t->style && t->style->find("fontRuns"));
  EXPECT_EQ(*t->style->find("fontRuns"), "5:0,4:8,11:0,4:1,11:0,4:2,16:0,4:4,5:0");
  EXPECT_FALSE(t->style->find("lineFontStyles"));

  auto view = dd::test::ok(resolve_view(r.model, "Page_1"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  const std::string node = dd::test::item_svg(svg, "dd-node", t->id);
  EXPECT_NE(node.find("<tspan text-decoration=\"line-through\">Text</tspan>"), std::string::npos) << node;
  EXPECT_NE(node.find("<tspan font-weight=\"600\">Text</tspan>"), std::string::npos) << node;
  EXPECT_NE(node.find("<tspan font-style=\"italic\">Text</tspan>"), std::string::npos) << node;
  EXPECT_NE(node.find("<tspan text-decoration=\"underline\">Text</tspan>"), std::string::npos) << node;
  // The blank labels stay blank: no box behind them, no text.
  for (const auto& e : r.model.elements) {
    if (&e == t) continue;
    EXPECT_EQ(e.name, "");
    const std::string blank = dd::test::item_svg(svg, "dd-node", e.id);
    EXPECT_EQ(blank.find("<text"), std::string::npos) << blank;
    EXPECT_EQ(blank.find("fill=\"#121314\""), std::string::npos) << blank;
  }

  // The native canvases and the PDF get each run in its own style.
  auto list = draw::display_list_from_svg(svg);
  ASSERT_TRUE(list);
  std::vector<draw::TextSpan> spans;
  for (const auto& item : list->items)
    if (item.kind == draw::Item::Label && item.owner == t->id)
      for (const auto& sp : item.text.spans) spans.push_back(sp);
  auto styled = [&](auto has) {
    return std::count_if(spans.begin(), spans.end(), [&](const draw::TextSpan& sp) { return has(sp); });
  };
  EXPECT_EQ(styled([](const draw::TextSpan& sp) { return sp.strike; }), 1);
  EXPECT_EQ(styled([](const draw::TextSpan& sp) { return sp.bold; }), 1);
  EXPECT_EQ(styled([](const draw::TextSpan& sp) { return sp.italic; }), 1);
  EXPECT_EQ(styled([](const draw::TextSpan& sp) { return sp.underline; }), 1);
}

TEST(Drawio, DrawsFontRunsOnlyWhenTheyFitTheName) {
  auto r = dsl::parse(R"(model {
  a = process "ab cd\nef" style "fontRuns=1:1,2:0,2:12,1:0,2:2" prop "drawio.id" "d1"
  b = process "edited" style "fontRuns=1:1,2:0" prop "drawio.id" "d2"
  c = process "bad" style "fontRuns=x:1,2:0" prop "drawio.id" "d3"
  d = process "big" style "fontRuns=1e300:1" prop "drawio.id" "d4"
}
view v {
  include *
  layout fixed
  pin a at 0, 0 size 200, 60
  pin b at 0, 100 size 200, 60
  pin c at 0, 200 size 200, 60
  pin d at 0, 300 size 200, 60
}
)");
  ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
  auto view = dd::test::ok(resolve_view(r.model, "v"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  auto node = [&](const std::string& id) { return dd::test::item_svg(svg, "dd-node", id); };
  EXPECT_NE(node("a").find("<tspan font-weight=\"600\">a</tspan><tspan>b </tspan><tspan "
                           "text-decoration=\"underline line-through\">cd</tspan></text>"),
            std::string::npos)
      << node("a");
  // The second line is all one style: no runs.
  EXPECT_NE(node("a").find("font-style=\"italic\" fill=\"#000000\">ef</text>"), std::string::npos) << node("a");
  for (const char* id : {"b", "c", "d"}) EXPECT_EQ(node(id).find("<tspan"), std::string::npos) << node(id);

  auto list = draw::display_list_from_svg(svg);
  ASSERT_TRUE(list);
  const draw::Text* first = nullptr;
  for (const auto& item : list->items)
    if (item.kind == draw::Item::Label && item.owner == "a" && !first) first = &item.text;
  ASSERT_NE(first, nullptr);
  EXPECT_EQ(first->content, "ab cd");
  ASSERT_EQ(first->spans.size(), 3U);
  EXPECT_TRUE(first->spans[0].bold);
  EXPECT_EQ(first->spans[1].content, "b ");
  EXPECT_TRUE(first->spans[2].underline && first->spans[2].strike);
}

TEST(Labels, TurnLineBreakTagsIntoNewlinesThenDropTheOtherTags) {
  // <br>s and closing block tags become line breaks first, then any other tag goes.
  EXPECT_EQ(html_to_text("a<BR \t/>b<br/>c<br  >d</DIV>e</h7>f</h6>g"), "a\nb\nc\nd\nef\ng");
  EXPECT_EQ(html_to_text("<a <br>x"), "<a\nx");          // the <br> goes first, so "<a" stays open
  EXPECT_EQ(html_to_text("x<br/ >y<brx>z<br"), "xyz<br");  // not <br>s; the last is never closed
  EXPECT_EQ(html_to_text("1 < 2 <b\nold>and</b> 3"), "1 and 3");  // a tag runs to the next '>'
  EXPECT_EQ(html_to_text("a > b <i>c"), "a > b c");
  EXPECT_EQ(html_to_text("</ div>a</divx>b</p >c"), "abc");
}

TEST(Drawio, ImportsALabelWithALargeEmbeddedImage) {
  // A data URI of a few hundred KB inside one tag, which a recursive matcher overflows the stack on.
  const std::string image = "&lt;img src=&quot;data:image/png;base64," + std::string(300'000, 'A') + "&quot;&gt;";
  const std::string xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" vertex="1" parent="1" value=")" + image + R"(&lt;br&gt;&lt;b&gt;Logo&lt;/b&gt;" style="html=1;">
      <mxGeometry x="0" y="0" width="160" height="60" as="geometry"/></mxCell>
    <mxCell id="b" vertex="1" parent="1" value=")" + image + R"(&lt;div&gt;Plain&lt;/div&gt;" style="rounded=1;">
      <mxGeometry x="0" y="80" width="160" height="60" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  auto start = std::chrono::steady_clock::now();
  ImportResult r = import_drawio(xml);
  EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(5));
  ASSERT_EQ(r.model.elements.size(), 2u);
  const Element* a = nullptr;
  const Element* b = nullptr;
  for (const auto& e : r.model.elements) {
    const std::string* id = e.properties.find("drawio.id");
    ASSERT_NE(id, nullptr);
    (*id == "a" ? a : b) = &e;
  }
  ASSERT_TRUE(a && b);
  EXPECT_EQ(a->name, "Logo");
  EXPECT_EQ(b->name, "Plain");
  ASSERT_NE(a->properties.find("drawio.label"), nullptr);  // html=1 with tags keeps the HTML
  EXPECT_EQ(b->properties.find("drawio.label"), nullptr);
}

TEST(Drawio, TellsHtmlLabelsAndTheHtmlToKeepByTheirTags) {
  // Without html=1, a label is HTML when it holds one of a few tags as a whole word, in any case.
  // With html=1, its HTML is kept when it holds a '<' and a letter with a '>' after them.
  const std::vector<std::tuple<std::string, std::string, std::string, bool>> cases{
      // value, style, name, keeps drawio.label
      {"&lt;bold&gt;x", "", "<bold>x", false},
      {"&lt;brx&gt;x", "", "<brx>x", false},
      {"&lt;fonts&gt;x", "", "<fonts>x", false},
      {"&lt;b_&gt;x", "", "<b_>x", false},
      {"x&lt;SPAN class=a&gt;y", "", "xy", false},
      {"x&lt;B&gt;y", "", "xy", false},
      {"x&lt;b-c&gt;y", "", "xy", false},
      {"x&lt;b", "", "x<b", false},
      {"a &lt;1&gt; b", "html=1;", "a b", false},
      {"x &lt;a", "html=1;", "x <a", false},
      {"x &lt;", "html=1;", "x <", false},
      {"x &lt;A href=y&gt;z", "html=1;", "x z", true},
      {"&lt;a &lt;1&gt;", "html=1;", "", true},
  };
  for (const auto& [value, style, name, keeps] : cases) {
    SCOPED_TRACE(value);
    const std::string xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
      <mxCell id="0"/><mxCell id="1" parent="0"/>
      <mxCell id="a" vertex="1" parent="1" value=")" + value + R"(" style=")" + style + R"(">
        <mxGeometry x="0" y="0" width="160" height="20" as="geometry"/></mxCell>
    </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    ASSERT_EQ(r.model.elements.size(), 1u);
    const Element& e = *r.model.elements.begin();
    EXPECT_EQ(e.name, name);
    EXPECT_EQ(e.properties.find("drawio.label") != nullptr, keeps);
  }
}

TEST(Drawio, KeepsAngleBracketsInLabelsThatAreNotHtml) {
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" vertex="1" parent="1" value="+ pair: Pair&lt;S, T&gt;" style="text;align=left;">
      <mxGeometry x="0" y="0" width="160" height="20" as="geometry"/></mxCell>
    <mxCell id="b" vertex="1" parent="1" value="+ f: Function&lt;U, T&gt;" style="text;align=left;">
      <mxGeometry x="0" y="40" width="160" height="20" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  std::vector<std::string> names;
  for (const auto& e : r.model.elements) names.push_back(e.name);
  std::sort(names.begin(), names.end());
  EXPECT_EQ(names, (std::vector<std::string>{"+ f: Function<U, T>", "+ pair: Pair<S, T>"}));
}

TEST(Drawio, DrawsAStruckThroughLabel) {
  auto r = dsl::parse(R"(model {
  a = process "gone" style "fontStyle=12" prop "drawio.id" "d1"
}
view v {
  include *
  layout fixed
  pin a at 0, 0 size 120, 60
}
)");
  ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
  auto view = dd::test::ok(resolve_view(r.model, "v"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  const std::string node = dd::test::item_svg(svg, "dd-node", "a");
  EXPECT_NE(node.find("text-decoration=\"underline line-through\""), std::string::npos) << node;
  auto list = draw::display_list_from_svg(svg);
  ASSERT_TRUE(list);
  bool struck = false;
  for (const auto& item : list->items)
    if (item.kind == draw::Item::Label && item.owner == "a")
      struck = item.text.strike && item.text.underline && item.text.spans.empty();
  EXPECT_TRUE(struck);
}

TEST(Drawio, TrimsTheRunsOfATextAsItsText) {
  // Blanks at either end go, from the runs too; a run cut by the trim keeps its style.
  auto list = draw::display_list_from_svg(
      R"(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="40"><text x="0" y="20" fill="#000">)"
      R"(<tspan> </tspan><tspan font-weight="600"> a</tspan><tspan>b</tspan>)"
      R"(<tspan text-decoration="line-through">c </tspan><tspan>  </tspan></text></svg>)");
  ASSERT_TRUE(list);
  const draw::Text* text = nullptr;
  for (const auto& item : list->items)
    if (item.kind == draw::Item::Label) text = &item.text;
  ASSERT_NE(text, nullptr);
  EXPECT_EQ(text->content, "abc");
  ASSERT_EQ(text->spans.size(), 3U);
  EXPECT_EQ(text->spans[0].content, "a");
  EXPECT_TRUE(text->spans[0].bold);
  EXPECT_EQ(text->spans[1].content, "b");
  EXPECT_EQ(text->spans[2].content, "c");
  EXPECT_TRUE(text->spans[2].strike);
  // Runs all in one style are the text's own style.
  auto plain = draw::display_list_from_svg(
      R"(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="40"><text x="0" y="20" fill="#000">)"
      R"(<tspan font-style="italic">a </tspan><tspan font-style="italic">b</tspan></text></svg>)");
  ASSERT_TRUE(plain);
  const draw::Text* one = nullptr;
  for (const auto& item : plain->items)
    if (item.kind == draw::Item::Label) one = &item.text;
  ASSERT_NE(one, nullptr);
  EXPECT_TRUE(one->italic);
  EXPECT_TRUE(one->spans.empty());
  EXPECT_EQ(one->content, "a b");
}

TEST(Drawio, KeepsTheHeaderLabelOfTablesAndLifelinesThatHoldOthers) {
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="t" value="Customer" vertex="1" parent="1" style="shape=table;startSize=30;container=1;html=1;">
      <mxGeometry x="0" y="40" width="180" height="120" as="geometry"/></mxCell>
    <mxCell id="r" value="" vertex="1" parent="t" style="shape=tableRow;html=1;">
      <mxGeometry y="30" width="180" height="30" as="geometry"/></mxCell>
    <mxCell id="l" value="obj:Lifeline" vertex="1" parent="1" style="shape=umlLifeline;perimeter=lifelinePerimeter;html=1;container=1;">
      <mxGeometry x="300" y="40" width="100" height="300" as="geometry"/></mxCell>
    <mxCell id="b" value="" vertex="1" parent="l" style="html=1;points=[];">
      <mxGeometry x="45" y="80" width="10" height="80" as="geometry"/></mxCell>
    <mxCell id="g" value="Group" vertex="1" parent="1" style="rounded=0;html=1;">
      <mxGeometry x="500" y="40" width="200" height="200" as="geometry"/></mxCell>
    <mxCell id="c" value="child" vertex="1" parent="g" style="html=1;">
      <mxGeometry x="20" y="20" width="60" height="40" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  auto valign = [&](const std::string& id) {
    const Element* e = r.model.elements.find(id);
    const std::string* v = e && e->style ? e->style->find("verticalAlign") : nullptr;
    return v ? *v : std::string("<none>");
  };
  EXPECT_EQ(valign("Customer"), "<none>");
  EXPECT_EQ(valign("obj_Lifeline"), "<none>");
  EXPECT_EQ(valign("Group"), "middle");
}

namespace {

// draw.io's fig3: UML shapes with their draw.io looks.
const char* kUmlShapes = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
  <mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="block" parent="1" value="Block" vertex="1"
    style="verticalAlign=top;align=left;spacingTop=8;spacingLeft=2;spacingRight=12;shape=cube;size=10;direction=south;fontStyle=4;html=1;whiteSpace=wrap;">
    <mxGeometry height="120" width="180" x="50" y="70" as="geometry"/></mxCell>
  <mxCell id="comp" parent="1" value="&amp;laquo;Annotation&amp;raquo;&lt;br/&gt;&lt;b&gt;Component&lt;/b&gt;" vertex="1"
    style="html=1;dropTarget=0;whiteSpace=wrap;">
    <mxGeometry height="90" width="180" x="280" y="70" as="geometry"/></mxCell>
  <mxCell id="icon" parent="comp" style="shape=module;jettyWidth=8;jettyHeight=4;" value="" vertex="1">
    <mxGeometry height="20" relative="1" width="20" x="1" as="geometry"><mxPoint x="-27" y="7" as="offset"/></mxGeometry>
  </mxCell>
  <mxCell id="mod" parent="1" value="Module" vertex="1"
    style="shape=module;align=left;spacingLeft=20;align=center;verticalAlign=top;whiteSpace=wrap;html=1;">
    <mxGeometry height="50" width="100" x="280" y="190" as="geometry"/></mxCell>
  <mxCell id="pkg" parent="1" value="package" vertex="1"
    style="shape=folder;fontStyle=1;spacingTop=10;tabWidth=40;tabHeight=14;tabPosition=left;html=1;whiteSpace=wrap;">
    <mxGeometry height="80" width="130" x="540" y="70" as="geometry"/></mxCell>
  <mxCell id="note" parent="1" value="Comment1 body" vertex="1"
    style="shape=note2;boundedLbl=1;whiteSpace=wrap;html=1;size=25;verticalAlign=top;align=center;fillColor=#d5e8d4;strokeColor=#82b366;">
    <mxGeometry height="90" width="180" x="70" y="290" as="geometry"/></mxCell>
</root></mxGraphModel></diagram></mxfile>)";

/// The `y` of the text whose content is `content` in `svg`, or NaN.
double text_y(const std::string& svg, const std::string& content) {
  auto end = svg.find(">" + content + "</text>");
  if (end == std::string::npos) return std::nan("");
  auto start = svg.rfind("<text ", end);
  auto y = svg.find(" y=\"", start);
  return std::stod(svg.substr(y + 4));
}

}  // namespace

TEST(Drawio, ImportsUmlShapesWithTheirDrawioLooks) {
  ImportResult r = import_drawio(kUmlShapes);
  EXPECT_TRUE(r.report.dropped.empty());
  ASSERT_TRUE(r.report.unknown_styles);
  for (const auto& [key, count] : *r.report.unknown_styles) ADD_FAILURE() << "unknown style key " << key;
  auto style = [&](const std::string& id, const std::string& key) -> std::string {
    const Element* e = r.model.elements.find(id);
    if (!e || !e->style) return "<none>";
    const std::string* v = e->style->find(key);
    return v ? *v : "<none>";
  };
  // The HTML label: entities decoded, the line break kept, the bold second line noted, and the
  // label centred although the box holds the icon.
  const Element& comp = *r.model.elements.find("Annotation");
  EXPECT_EQ(comp.name, "«Annotation»\nComponent");
  EXPECT_EQ(style("Annotation", "lineFontStyles"), "0,1");
  EXPECT_EQ(style("Annotation", "verticalAlign"), "middle");
  // The icon is a module, at its spot on the box's top right corner.
  const Element& icon = *r.model.elements.find("Annotation.module");
  EXPECT_EQ(icon.shape, std::optional<std::string>("module"));
  EXPECT_EQ(style("Annotation.module", "jettyWidth"), "8");
  // It is an adornment: anchored on the box's top right corner, with a size but no pin of its own.
  EXPECT_EQ(style("Annotation.module", "anchor"), "1,0");
  EXPECT_EQ(style("Annotation.module", "anchorOffset"), "-27,7");
  const View& main_view = *r.model.views.find("Main");
  for (const auto& h : main_view.hints)
    if (const auto* pin = std::get_if<PinAtHint>(&h)) {
      EXPECT_NE(pin->element, "Annotation.module");
    }
  EXPECT_NE(std::find(main_view.hints.begin(), main_view.hints.end(), LayoutHint{SizeHint{"Annotation.module", 20, 20}}),
            main_view.hints.end());
  EXPECT_EQ(style("Block", "direction"), "south");
  EXPECT_EQ(style("Block", "size"), "10");
  EXPECT_EQ(style("Block", "spacingTop"), "8");
  EXPECT_EQ(style("package", "tabPosition"), "left");
  EXPECT_EQ(style("Comment1_body", "size"), "25");
  EXPECT_EQ(style("Comment1_body", "boundedLbl"), "1");

  auto view = dd::test::ok(resolve_view(r.model, "Main"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const Box* at = geometry.nodes.find("Annotation.module");
  ASSERT_NE(at, nullptr);
  EXPECT_EQ(at->x, 433);
  EXPECT_EQ(at->y, 77);

  const std::string svg = render_svg(view, geometry);
  auto node = [&](const std::string& id) { return dd::test::item_svg(svg, "dd-node", id); };
  // The cube turned south: its depth at the top right, 10 deep; the label below the depth.
  const std::string block = node("Block");
  EXPECT_NE(block.find("<path d=\"M230,70 L60,70 L50,80 L50,190 L220,190 L230,180 Z\""), std::string::npos) << block;
  EXPECT_GT(text_y(block, "Block"), 80);
  // The component: the first line plain, the second bold, both in the middle of the box.
  const std::string component = node("Annotation");
  ASSERT_TRUE(dd::test::contains(component, ">«Annotation»</text>")) << component;
  const auto first = component.rfind("<text ", component.find(">«Annotation»</text>"));
  EXPECT_EQ(component.substr(first, component.find("</text>", first) - first).find("font-weight"), std::string::npos);
  EXPECT_TRUE(dd::test::contains(component, "font-weight=\"600\" fill=\"#000000\">Component</text>")) << component;
  EXPECT_GT(text_y(component, "Component"), 115);
  EXPECT_LT(text_y(component, "«Annotation»"), 115);
  // Modules: two jetties out of the left edge, the body half a jetty in.
  EXPECT_TRUE(dd::test::contains(node("Module"), "<path d=\"M290,190 L380,190 L380,240 L290,240 L290,230 L280,230 "
                                                 "L280,220 L290,220 L290,210 L280,210 L280,200 L290,200 Z\""))
      << node("Module");
  EXPECT_TRUE(dd::test::contains(node("Annotation.module"), "<path d=\"M437,77 L453,77 L453,97 L437,97"))
      << node("Annotation.module");
  // Exported, it is draw.io's relative geometry again, and comes back as the same adornment.
  const std::string drawio = export_drawio(r.model, {DrawioPage{"Main", geometry.nodes, geometry.edges}});
  EXPECT_TRUE(dd::test::contains(drawio, "<mxGeometry x=\"1\" y=\"0\" width=\"20\" height=\"20\" relative=\"1\" "
                                         "as=\"geometry\"><mxPoint x=\"-27\" y=\"7\" as=\"offset\"/></mxGeometry>"))
      << drawio;
  ImportResult again = import_drawio(drawio);
  const Element* icon_again = again.model.elements.find("Annotation.module");
  ASSERT_NE(icon_again, nullptr);
  ASSERT_TRUE(icon_again->style && icon_again->style->find("anchorOffset"));
  EXPECT_EQ(*icon_again->style->find("anchorOffset"), "-27,7");
  // The package: a square tab on the left.
  EXPECT_TRUE(dd::test::contains(node("package"), "<path d=\"M540,84 H540 V70 H580 V84 H670 V150 H540 Z\""))
      << node("package");
  // The note: its corner folded 25 down, the fold drawn, the label under it.
  const std::string note = node("Comment1_body");
  EXPECT_TRUE(dd::test::contains(note, "<path d=\"M70,290 H225 L250,315 V380 H70 Z\"")) << note;
  EXPECT_TRUE(dd::test::contains(note, "<path d=\"M225,290 V315 H250\"")) << note;
  EXPECT_GT(text_y(note, "Comment1 body"), 315);
}

TEST(Drawio, FillsInDrawiosDefaultsForCubesNotesAndFolders) {
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="c" value="cube" vertex="1" parent="1" style="shape=cube;"><mxGeometry x="0" y="0" width="100" height="80" as="geometry"/></mxCell>
    <mxCell id="n" value="note" vertex="1" parent="1" style="shape=note;"><mxGeometry x="200" y="0" width="100" height="80" as="geometry"/></mxCell>
    <mxCell id="f" value="folder" vertex="1" parent="1" style="shape=folder;"><mxGeometry x="400" y="0" width="100" height="80" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  auto style = [&](const std::string& id, const std::string& key) -> std::string {
    const Element* e = r.model.elements.find(id);
    const std::string* v = e && e->style ? e->style->find(key) : nullptr;
    return v ? *v : "<none>";
  };
  EXPECT_EQ(style("cube", "direction"), "east");
  EXPECT_EQ(style("cube", "size"), "20");
  EXPECT_EQ(style("note1", "size"), "30");  // a kind's name is not an id
  EXPECT_EQ(style("folder", "tabWidth"), "60");
  EXPECT_EQ(style("folder", "tabHeight"), "20");
  EXPECT_EQ(style("folder", "tabPosition"), "right");
  auto view = dd::test::ok(resolve_view(r.model, "Main"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  // draw.io's cube has its depth at the top left; its folder has the tab on the right.
  EXPECT_TRUE(dd::test::contains(dd::test::item_svg(svg, "dd-node", "cube"),
                                 "<path d=\"M0,0 L80,0 L100,20 L100,80 L20,80 L0,60 Z\""))
      << svg;
  EXPECT_TRUE(dd::test::contains(dd::test::item_svg(svg, "dd-node", "folder"),
                                 "<path d=\"M400,20 H440 V0 H500 V20 H500 V80 H400 Z\""))
      << svg;
}

TEST(Drawio, DrawsShapeKeysThatMakeNoSenseTheDefaultWay) {
  // Negative sizes and an unknown direction leave DiaDraw's own shapes; a name edited to another
  // number of lines takes the element's font style.
  auto r = dsl::parse(R"(model {
  c = process "C" shape cube style "size=-5;direction=up" prop "drawio.id" "d1"
  f = process "F" shape folder style "tabWidth=-1;tabHeight=NaN" prop "drawio.id" "d2"
  m = process "M" shape module style "jettyWidth=-3;jettyHeight=abc" prop "drawio.id" "d3"
  n = process "one\ntwo\nthree" style "lineFontStyles=0,1" prop "drawio.id" "d4"
}
view v {
  include *
  layout fixed
  pin c at 0, 0 size 100, 60
  pin f at 200, 0 size 100, 60
  pin m at 400, 0 size 100, 60
  pin n at 0, 200 size 100, 80
}
)");
  // The words where sizes go are reported, and drawn the default way all the same.
  ASSERT_EQ(r.diagnostics.size(), 2u);
  EXPECT_EQ(r.diagnostics[0].message, "\"tabHeight\" takes a number, not \"NaN\"");
  EXPECT_EQ(r.diagnostics[1].message, "\"jettyHeight\" takes a number, not \"abc\"");
  auto view = dd::test::ok(resolve_view(r.model, "v"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  auto node = [&](const std::string& id) { return dd::test::item_svg(svg, "dd-node", id); };
  EXPECT_TRUE(dd::test::contains(node("c"), "<polygon points=\"0,9 9,0 100,0 100,51 91,60 0,60\"")) << node("c");
  EXPECT_TRUE(dd::test::contains(node("f"), " l-6,-8 ")) << node("f");
  // The default jetties, 20 × 10.
  EXPECT_TRUE(dd::test::contains(node("m"), "<path d=\"M410,0 L500,0 L500,60 L410,60 L410,40 L400,40")) << node("m");
  EXPECT_FALSE(dd::test::contains(node("n"), "font-weight")) << node("n");
}

TEST(Drawio, ExportsModulesAndShapeKeysWrittenInTheDsl) {
  auto r = dsl::parse(R"(model {
  m = process "M" shape module style "jettyWidth=8;jettyHeight=4" prop "drawio.id" "d1"
  c = process "C" shape cube style "direction=north;size=12;boundedLbl=1" prop "drawio.id" "d2"
}
view v {
  include *
  layout fixed
  pin m at 0, 0 size 100, 50
  pin c at 200, 0 size 100, 50
}
)");
  ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
  auto view = dd::test::ok(resolve_view(r.model, "v"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  // North: the cube's depth at the bottom left.
  EXPECT_TRUE(dd::test::contains(dd::test::item_svg(svg, "dd-node", "c"),
                                 "<path d=\"M200,50 L288,50 L300,38 L300,0 L212,0 L200,12 Z\""))
      << svg;
  const std::string drawio = export_drawio(r.model, {DrawioPage{"v", geometry.nodes, geometry.edges}});
  EXPECT_TRUE(dd::test::contains(drawio, "shape=module;whiteSpace=wrap;html=1;jettyWidth=8;jettyHeight=4;")) << drawio;
  EXPECT_TRUE(dd::test::contains(drawio, "direction=north")) << drawio;
  ImportResult again = import_drawio(drawio);
  const Element* m = again.model.elements.find("M");
  ASSERT_NE(m, nullptr);
  EXPECT_EQ(m->shape, std::optional<std::string>("module"));
}

TEST(Drawio, AQueueComesBackAsAQueue) {
  auto r = dsl::parse(R"(model {
  bus = queue "Events"
  db = database "Orders"
}
view v {
  include *
  layout fixed
  pin bus at 0, 0 size 100, 50
  pin db at 200, 0 size 100, 50
}
)");
  ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
  auto view = dd::test::ok(resolve_view(r.model, "v"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string drawio = export_drawio(r.model, {DrawioPage{"v", geometry.nodes, geometry.edges}});
  ImportResult again = import_drawio(drawio);
  const Element* bus = again.model.elements.find("Events");
  ASSERT_NE(bus, nullptr) << drawio;
  EXPECT_EQ(bus->kind, "queue");
  EXPECT_EQ(bus->shape, std::optional<std::string>("queue"));
  const Element* db = again.model.elements.find("Orders");
  ASSERT_NE(db, nullptr);
  EXPECT_EQ(db->kind, "database");

  // draw.io's own cylinder, stood on its end the other way, is a queue too.
  ImportResult north = import_drawio(R"(<mxfile><diagram name="Main"><mxGraphModel><root>
<mxCell id="0"/><mxCell id="1" parent="0"/>
<mxCell id="q" value="Jobs" style="shape=cylinder;direction=north;" vertex="1" parent="1">
<mxGeometry x="0" y="0" width="100" height="50" as="geometry"/></mxCell>
</root></mxGraphModel></diagram></mxfile>)");
  const Element* jobs = north.model.elements.find("Jobs");
  ASSERT_NE(jobs, nullptr);
  EXPECT_EQ(jobs->kind, "queue");
}

TEST(Drawio, ImportsTheDashPatternOfShapesAndDashedEdges) {
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" style="rounded=0;dashed=1;dashPattern=1 3;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="B" style="rounded=0;" vertex="1" parent="1">
      <mxGeometry x="200" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" style="endArrow=open;dashed=1;dashPattern=1 3;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="s" style="endArrow=open;dashPattern=1 3;" edge="1" parent="1" source="b" target="a">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  const Element& a = *r.model.elements.find("A");
  ASSERT_TRUE(a.style);
  ASSERT_NE(a.style->find("dashed"), nullptr);
  EXPECT_EQ(*a.style->find("dashed"), "1");
  ASSERT_NE(a.style->find("dashPattern"), nullptr);
  EXPECT_EQ(*a.style->find("dashPattern"), "1 3");
  ASSERT_EQ(r.model.relationships.size(), 2u);
  const Relationship* dashed = dd::test::drawio_pages::edge(r.model, "e");
  ASSERT_TRUE(dashed && dashed->style && dashed->style->find("dashed"));
  EXPECT_EQ(*dashed->style->find("dashed"), "1");
  ASSERT_NE(dashed->style->find("dashPattern"), nullptr);
  EXPECT_EQ(*dashed->style->find("dashPattern"), "1 3");
  // draw.io draws no pattern on a solid line, so none comes over.
  const Relationship* solid = dd::test::drawio_pages::edge(r.model, "s");
  ASSERT_TRUE(solid);
  EXPECT_TRUE(!solid->style || !solid->style->find("dashPattern"));
  // The pattern is drawn, and goes back to draw.io with the line.
  auto view = dd::test::ok(resolve_view(r.model, "Main"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = dd::test::item_svg(render_svg(view, geometry), "dd-edge", escape_xml(dashed->id));
  EXPECT_NE(svg.find("stroke-dasharray=\"1 3\""), std::string::npos) << svg;
  const std::string back = export_drawio(r.model, {DrawioPage{"Main", geometry.nodes, geometry.edges}});
  EXPECT_NE(back.find("dashPattern=1 3"), std::string::npos) << back;
}

// draw.io's double line (shape=link) draws no arrowheads, whatever its style names.
TEST(Drawio, ImportsADoubleLineWithoutArrowheads) {
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" style="rounded=0;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="B" style="rounded=0;" vertex="1" parent="1">
      <mxGeometry x="200" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" style="shape=link;html=1;startArrow=classic;endArrow=block;endFill=1;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="d" style="shape=link;html=1;" edge="1" parent="1" source="b" target="a">
      <mxGeometry relative="1" as="geometry"><mxPoint x="210" y="40" as="sourcePoint"/></mxGeometry></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  for (const char* id : {"e", "d"}) {
    const Relationship* line = dd::test::drawio_pages::edge(r.model, id);
    ASSERT_TRUE(line && line->style) << id;
    ASSERT_NE(line->style->find("double"), nullptr) << id;
    EXPECT_EQ(*line->style->find("double"), "1") << id;
    ASSERT_NE(line->style->find("endArrow"), nullptr) << id;
    EXPECT_EQ(*line->style->find("endArrow"), "none") << id;
    for (const char* k : {"startArrow", "startFill", "endFill"}) EXPECT_EQ(line->style->find(k), nullptr) << id << k;
    EXPECT_FALSE(line->bidirectional) << id;
  }
  // It goes back to draw.io as it came.
  const std::string back = dd::test::drawio_pages::exported_drawio(r.model);
  EXPECT_NE(back.find("shape=link;html=1;startArrow=classic"), std::string::npos) << back;
}

// A BPMN conversation link is a double line its kind draws.
TEST(Drawio, LeavesAConversationLinksDoubleLineToItsKind) {
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Buy" style="shape=mxgraph.bpmn.conversation2;perimeter=hexagonPerimeter2;bpmnConversationType=conv;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="40" height="35" as="geometry"/></mxCell>
    <mxCell id="p" value="Buyer" style="swimlane;html=1;horizontal=0;startSize=20;" vertex="1" parent="1">
      <mxGeometry x="200" y="20" width="300" height="100" as="geometry"/></mxCell>
    <mxCell id="l" style="shape=link;html=1;endArrow=none;" edge="1" parent="1" source="a" target="p">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  const Relationship* link = dd::test::drawio_pages::edge(r.model, "l");
  ASSERT_TRUE(link);
  EXPECT_EQ(link->kind, std::optional<std::string>("bpmn:conversationlink"));
  EXPECT_TRUE(!link->style || !link->style->find("double"));
}

// A double line's arrowheads are not drawn, so they say no UML end, flowchart kind or direction.
TEST(Drawio, ReadsNoEndsOrKindFromADoubleLinesArrowheads) {
  using dd::test::drawio_pages::edge;
  using dd::test::drawio_pages::page;
  using dd::test::drawio_pages::vertex;
  auto line = [](const std::string& id, const std::string& from, const std::string& to, const std::string& style) {
    return "<mxCell id=\"" + id + "\" style=\"" + style + "\" edge=\"1\" parent=\"1\" source=\"" + from +
           "\" target=\"" + to + "\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>";
  };
  ImportResult uml = import_drawio(page(vertex("a", "A", "rounded=0;", 10, 20, 80, 40) +
                                        vertex("b", "B", "rounded=0;", 200, 20, 80, 40) +
                                        line("d", "a", "b", "shape=link;html=1;startArrow=diamondThin;startFill=1;") +
                                        line("x", "a", "b", "shape=link;html=1;endArrow=cross;")));
  for (const char* id : {"d", "x"}) {
    const Relationship* r = edge(uml.model, id);
    ASSERT_TRUE(r && r->style) << id;
    EXPECT_FALSE(r->kind) << id;
    EXPECT_EQ(r->source_end.aggregation, Aggregation::None) << id;
    EXPECT_FALSE(r->target_end.navigable) << id;
    ASSERT_NE(r->style->find("endArrow"), nullptr) << id;
    EXPECT_EQ(*r->style->find("endArrow"), "none") << id;
    EXPECT_EQ(r->style->find("startArrow"), nullptr) << id;
  }
  // With multiplicities at its ends it is an association, still without arrowheads.
  ImportResult ends = import_drawio(page(
      vertex("a", "A", "rounded=0;", 10, 20, 80, 40) + vertex("b", "B", "rounded=0;", 200, 20, 80, 40) +
      line("m", "a", "b", "shape=link;html=1;") +
      R"(<mxCell id="m1" value="1" vertex="1" connectable="0" parent="m" style="edgeLabel;html=1;"><mxGeometry x="-1" relative="1" as="geometry"/></mxCell>)"
      R"(<mxCell id="m2" value="*" vertex="1" connectable="0" parent="m" style="edgeLabel;html=1;"><mxGeometry x="1" relative="1" as="geometry"/></mxCell>)"));
  const Relationship* assoc = edge(ends.model, "m");
  ASSERT_TRUE(assoc && assoc->style);
  EXPECT_EQ(assoc->kind, std::optional<std::string>("uml:associates"));
  EXPECT_EQ(assoc->source_end.multiplicity, std::optional<std::string>("1"));
  EXPECT_EQ(assoc->target_end.multiplicity, std::optional<std::string>("*"));
  ASSERT_NE(assoc->style->find("endArrow"), nullptr);
  EXPECT_EQ(*assoc->style->find("endArrow"), "none");
  // A flowchart line: no kind from its arrowheads, and an annotation, turned to run from its
  // comment, takes no arrowheads with it.
  const std::string stencil = "shape=mxgraph.flowchart.";
  ImportResult flow = import_drawio(page(vertex("p", "Step", stencil + "process;", 10, 20, 80, 40) +
                                         vertex("t", "Tape", stencil + "sequential_data;", 200, 20, 80, 40) +
                                         vertex("n", "Note", stencil + "annotation_1;", 200, 120, 80, 40) +
                                         line("c", "p", "t", "shape=link;html=1;endArrow=doubleBlock;") +
                                         line("a", "p", "n", "shape=link;html=1;dashed=1;endArrow=none;")));
  const Relationship* carry = edge(flow.model, "c");
  ASSERT_TRUE(carry);
  EXPECT_FALSE(carry->kind);
  ASSERT_TRUE(carry->style && carry->style->find("endArrow"));
  EXPECT_EQ(*carry->style->find("endArrow"), "none");
  const Relationship* note = edge(flow.model, "a");
  ASSERT_TRUE(note && note->style);
  EXPECT_EQ(note->kind, std::optional<std::string>("fc:annotates"));
  EXPECT_EQ(note->style->find("startArrow"), nullptr);
  EXPECT_FALSE(note->bidirectional);
}

TEST(Drawio, ImportsAUmlFrameWithItsNameInATab) {
  // draw.io's fig1: the fill colours the name tab; the frame itself stays unfilled.
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="f" parent="1" value="frame" vertex="1"
      style="shape=umlFrame;whiteSpace=wrap;html=1;pointerEvents=0;fillColor=#ffcc99;strokeColor=#36393d;">
      <mxGeometry height="200" width="320" x="80" y="120" as="geometry"/></mxCell>
    <mxCell id="g" parent="1" value="sd a much longer name" vertex="1" style="shape=umlFrame;">
      <mxGeometry height="100" width="300" x="80" y="400" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  const Element& f = *r.model.elements.find("frame");
  EXPECT_EQ(f.shape, std::optional<std::string>("frame"));
  ASSERT_TRUE(f.style && f.style->find("fill"));
  EXPECT_EQ(*f.style->find("fill"), "#ffcc99");

  auto view = dd::test::ok(resolve_view(r.model, "Main"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  auto node = [&](const std::string& id) { return dd::test::item_svg(svg, "dd-node", id); };
  const std::string frame = node("frame");
  // An unfilled outline that takes clicks in its empty parts, then the 60 × 30 tab with its corner
  // cut.
  EXPECT_NE(frame.find("<rect x=\"80\" y=\"120\" width=\"320\" height=\"200\" fill=\"none\" stroke=\"#36393d\""),
            std::string::npos)
      << frame;
  EXPECT_NE(frame.find("pointer-events=\"all\""), std::string::npos);
  EXPECT_NE(frame.find("<path d=\"M80,120 H140 V135 L130,150 H80 Z\" fill=\"#ffcc99\""), std::string::npos) << frame;
  // The name sits in the tab, not in the middle of the frame.
  EXPECT_NE(frame.find(">frame</text>"), std::string::npos);
  EXPECT_EQ(frame.find("y=\"220\""), std::string::npos) << frame;
  // A longer name widens the tab instead of spilling out of it.
  const std::string longer = node("sd_a_much_longer_name");
  EXPECT_EQ(longer.find(" H140 "), std::string::npos) << longer;
  EXPECT_NE(longer.find("<path d=\"M80,400 H"), std::string::npos) << longer;
}

TEST(Drawio, DrawsAUmlFrameOverTheBoxItIsStackedOn) {
  // A filled rectangle with a umlFrame stacked on it, inside its bounds: the rectangle goes under
  // the frame instead of hiding it from the front layer. One stacked on the frame still hides
  // it, as in draw.io, and a box beside the frame stays in front.
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="r" parent="1" value="under" vertex="1" style="rounded=0;whiteSpace=wrap;html=1;dashed=1;">
      <mxGeometry height="180" width="300" x="240" y="350" as="geometry"/></mxCell>
    <mxCell id="b" parent="1" value="beside" vertex="1" style="rounded=0;html=1;">
      <mxGeometry height="40" width="80" x="600" y="350" as="geometry"/></mxCell>
    <mxCell id="f" parent="1" value="frame" vertex="1" style="shape=umlFrame;whiteSpace=wrap;html=1;pointerEvents=0;">
      <mxGeometry height="90" width="260" x="260" y="390" as="geometry"/></mxCell>
    <mxCell id="o" parent="1" value="cover" vertex="1" style="rounded=0;html=1;">
      <mxGeometry height="200" width="400" x="700" y="300" as="geometry"/></mxCell>
    <mxCell id="g" parent="1" value="hidden" vertex="1" style="shape=umlFrame;html=1;">
      <mxGeometry height="50" width="100" x="720" y="320" as="geometry"/></mxCell>
    <mxCell id="t" parent="1" value="top" vertex="1" style="rounded=0;html=1;">
      <mxGeometry height="200" width="400" x="700" y="300" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  auto view = dd::test::ok(resolve_view(r.model, "Main"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  const auto at = [&](const std::string& id) {
    const auto i = svg.find("data-id=\"" + id + "\"");
    EXPECT_NE(i, std::string::npos) << id << "\n" << svg;
    return i;
  };
  const auto under = at("under"), beside = at("beside"), frame = at("frame"),
             cover = at("cover"), hidden = at("hidden"), top = at("top");
  EXPECT_LT(under, frame);
  EXPECT_LT(frame, beside);
  EXPECT_LT(cover, hidden);
  EXPECT_LT(hidden, top);
}

TEST(Drawio, ImportsAUmlFramesTabSizeAndBodyFill) {
  // A umlFrame's `width` and `height` size its tab whatever the name; swimlaneFillColor fills its
  // body (`default` white, `none` nothing) and fillColor the tab.
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="f1" parent="1" value="one" vertex="1"
      style="shape=umlFrame;whiteSpace=wrap;html=1;pointerEvents=0;fillColor=#FF0000;swimlaneFillColor=default;">
      <mxGeometry height="150" width="240" x="80" y="120" as="geometry"/></mxCell>
    <mxCell id="f2" parent="1" value="two" vertex="1"
      style="shape=umlFrame;whiteSpace=wrap;html=1;fillColor=#FF0000;swimlaneFillColor=none;width=110;height=70;">
      <mxGeometry height="150" width="240" x="360" y="120" as="geometry"/></mxCell>
    <mxCell id="f3" parent="1" value="three" vertex="1"
      style="shape=umlFrame;whiteSpace=wrap;html=1;fillColor=#00FF00;swimlaneFillColor=#FF8000;width=160;height=20;">
      <mxGeometry height="150" width="240" x="80" y="310" as="geometry"/></mxCell>
    <mxCell id="f4" parent="1" value="four" vertex="1"
      style="shape=umlFrame;whiteSpace=wrap;html=1;swimlaneFillColor=none;width=130;height=30;strokeWidth=3;">
      <mxGeometry height="150" width="240" x="360" y="310" as="geometry"/></mxCell>
    <mxCell id="f5" parent="1" value="five" vertex="1" style="shape=umlFrame;width=2;height=4;">
      <mxGeometry height="100" width="100" x="80" y="500" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  const Element& two = *r.model.elements.find("two");
  ASSERT_TRUE(two.style);
  EXPECT_EQ(*two.style->find("tabWidth"), "110");
  EXPECT_EQ(*two.style->find("tabHeight"), "70");
  EXPECT_EQ(*two.style->find("bodyFill"), "none");
  if (r.report.unknown_styles)
    for (const auto& [key, n] : *r.report.unknown_styles) ADD_FAILURE() << "unknown style key " << key;

  auto view = dd::test::ok(resolve_view(r.model, "Main"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  auto node = [&](const std::string& id) { return dd::test::item_svg(svg, "dd-node", id); };
  const std::string one = node("one");
  EXPECT_NE(one.find("<rect x=\"80\" y=\"120\" width=\"240\" height=\"150\" fill=\"#ffffff\""), std::string::npos) << one;
  EXPECT_NE(one.find("<path d=\"M80,120 H140 V135 L130,150 H80 Z\" fill=\"#FF0000\""), std::string::npos) << one;
  const std::string second = node("two");
  EXPECT_NE(second.find("<rect x=\"360\" y=\"120\" width=\"240\" height=\"150\" fill=\"none\""), std::string::npos)
      << second;
  EXPECT_NE(second.find("<path d=\"M360,120 H470 V175 L460,190 H360 Z\" fill=\"#FF0000\""), std::string::npos)
      << second;
  const std::string three = node("three");
  EXPECT_NE(three.find("<rect x=\"80\" y=\"310\" width=\"240\" height=\"150\" fill=\"#FF8000\""), std::string::npos)
      << three;
  // A tab shallower than draw.io's default keeps its corner cut 15 deep.
  EXPECT_NE(three.find("<path d=\"M80,310 H240 V315 L230,330 H80 Z\" fill=\"#00FF00\""), std::string::npos) << three;
  const std::string four = node("four");
  EXPECT_NE(four.find("<path d=\"M360,310 H490 V325 L480,340 H360 Z\" fill=\"#ffffff\" stroke=\"#000000\" "
                      "stroke-width=\"3\""),
            std::string::npos)
      << four;
  // A tab is at least draw.io's 10 × 15.
  EXPECT_NE(node("five").find("<path d=\"M80,500 H90 V500 L80,515 H80 Z\""), std::string::npos) << node("five");

  // Back in draw.io the frames keep their own style; one written in the DSL maps the keys back.
  auto doc = dsl::parse(R"(model {
  sd = process "sd"
}
view v {
  include sd
}
style sd { shape frame tabWidth 120 tabHeight 24 bodyFill "#eeeeee" }
)");
  ASSERT_TRUE(doc.diagnostics.empty()) << doc.diagnostics.front().message;
  auto v2 = dd::test::ok(resolve_view(doc.model, "v"));
  auto g2 = dd::test::ok(layout(v2, create_measure()));
  const std::string drawio = export_drawio(doc.model, {DrawioPage{"v", g2.nodes, g2.edges}});
  EXPECT_NE(drawio.find("width=120;"), std::string::npos) << drawio;
  EXPECT_NE(drawio.find("height=24;"), std::string::npos) << drawio;
  EXPECT_NE(drawio.find("swimlaneFillColor=#eeeeee;"), std::string::npos) << drawio;
  ImportResult again = import_drawio(drawio);
  const Element* sd = again.model.elements.find("sd");
  ASSERT_TRUE(sd && sd->style);
  EXPECT_EQ(*sd->style->find("tabWidth"), "120");
  EXPECT_EQ(*sd->style->find("tabHeight"), "24");
  EXPECT_EQ(*sd->style->find("bodyFill"), "#eeeeee");
}

TEST(Drawio, ImportsAUmlFramesOddValuesSafely) {
  // draw.io's `default` body is white; a size that is not a number, or is negative, leaves the tab
  // fitting the name; a colour is escaped; `height` on another shape is still reported.
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="f1" parent="1" value="one" vertex="1" style="shape=umlFrame;swimlaneFillColor=default;width=abc;height=-5;">
      <mxGeometry height="150" width="240" x="0" y="0" as="geometry"/></mxCell>
    <mxCell id="f2" parent="1" value="two" vertex="1" style="shape=umlFrame;swimlaneFillColor=a&quot;&lt;b;width=1e2;height=+20;">
      <mxGeometry height="150" width="240" x="300" y="0" as="geometry"/></mxCell>
    <mxCell id="r" parent="1" value="box" vertex="1" style="rounded=0;height=3;">
      <mxGeometry height="40" width="80" x="0" y="200" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  EXPECT_EQ(*r.model.elements.find("one")->style->find("bodyFill"), "#ffffff");
  ASSERT_TRUE(r.report.unknown_styles);
  EXPECT_EQ(r.report.unknown_styles->size(), 1u);
  EXPECT_EQ(r.report.unknown_styles->front().first, "height");
  EXPECT_EQ(r.report.unknown_styles->front().second, 1);

  auto view = dd::test::ok(resolve_view(r.model, "Main"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  EXPECT_FALSE(r.model.elements.find("one")->style->find("tabWidth"));
  EXPECT_FALSE(r.model.elements.find("one")->style->find("tabHeight"));
  EXPECT_FALSE(r.model.elements.find("two")->style->find("tabWidth"));
  EXPECT_FALSE(r.model.elements.find("two")->style->find("tabHeight"));
  const std::string one = dd::test::item_svg(svg, "dd-node", "one");
  EXPECT_NE(one.find("<rect x=\"0\" y=\"0\" width=\"240\" height=\"150\" fill=\"#ffffff\""), std::string::npos) << one;
  EXPECT_NE(one.find("<path d=\"M0,0 H60 V15 L50,30 H0 Z\""), std::string::npos) << one;
  const std::string two = dd::test::item_svg(svg, "dd-node", "two");
  EXPECT_NE(two.find("fill=\"a&quot;&lt;b\""), std::string::npos) << two;
}

TEST(Drawio, DrawsAFilledFrameUnderWhatItHolds) {
  // A lifeline written before a frame with a filled body is not hidden by it, and neither is a
  // smaller frame inside it; `bodyFill default` is unset, so unfilled. A container frame's tab
  // takes its sizes.
  // A filled frame stays over a filled container and a filled box around it.
  auto r = dsl::parse(R"(model {
  a = process "A"
  inner = process "inner"
  sd = process "sd"
  plain = process "plain"
  box = process "Box" {
    x = process "X"
  }
  sys = system "S" {
    f = process "f"
  }
}
view v {
  include a inner sd plain box box.x sys sys.f
  layout fixed
  pin a at 40, 40 size 100, 200
  pin inner at 20, 20 size 200, 250
  pin sd at 0, 0 size 400, 300
  pin plain at 500, 0 size 200, 120
  box "Zone" around sd { fill "#ffcccc" }
  note "a note" right of inner
}
style a { shape lifeline }
style inner { shape frame bodyFill "#dddddd" }
style sd { shape frame bodyFill "#eeeeee" }
style plain { shape frame bodyFill default }
style box { shape frame tabWidth 150 tabHeight 20 }
style sys { fill "#f0f0f0" }
style sys.f { shape frame bodyFill "#ffdddd" }
)");
  ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
  auto view = dd::test::ok(resolve_view(r.model, "v"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  const auto sd = svg.find("data-id=\"sd\"");
  const auto inner = svg.find("data-id=\"inner\"");
  const auto a = svg.find("data-id=\"a\"");
  const auto around = svg.find("dd-decoration dd-box");
  const auto sys = svg.find("data-id=\"sys\"");
  const auto f = svg.find("data-id=\"sys.f\"");
  for (auto at : {sd, inner, a, around, sys, f}) ASSERT_NE(at, std::string::npos) << svg;
  EXPECT_LT(around, sd);
  EXPECT_LT(sd, inner);
  EXPECT_LT(inner, a);
  EXPECT_LT(sys, f);
  // A note's connector is drawn over the filled frames it crosses.
  const auto connector = svg.find("dd-note-connector");
  ASSERT_NE(connector, std::string::npos) << svg;
  EXPECT_LT(sd, connector);
  EXPECT_LT(inner, connector);

  // A box written before the one around the frame, around something the frame holds, does not
  // move the frame under the outer box.
  auto boxes = dsl::parse(R"(model {
  a = process "A"
  sd = process "sd"
}
view v {
  include a sd
  layout fixed
  pin sd at 0, 0 size 400, 300
  pin a at 40, 40 size 100, 100
  box "Inner" around a
  box "Outer" around sd { fill "#ffcccc" }
}
style sd { shape frame bodyFill "#eeeeee" }
)");
  ASSERT_TRUE(boxes.diagnostics.empty()) << boxes.diagnostics.front().message;
  auto bv = dd::test::ok(resolve_view(boxes.model, "v"));
  const std::string bsvg = render_svg(bv, dd::test::ok(layout(bv, create_measure())));
  const auto outer = bsvg.find(">Outer<");
  const auto inner_box = bsvg.find(">Inner<");
  const auto frame = bsvg.find("data-id=\"sd\"");
  for (auto at : {outer, inner_box, frame}) ASSERT_NE(at, std::string::npos) << bsvg;
  EXPECT_LT(outer, frame);
  EXPECT_LT(frame, inner_box);

  // Nor does a group drawn after a box the frame holds: the group moves under the frame, and the
  // box stays over it.
  auto later = dsl::parse(R"(model {
  group "G" {
    sd = process "sd"
    a = process "A"
  }
}
view v {
  include **
  layout fixed
  pin sd at 0, 0 size 400, 300
  pin a at 40, 40 size 100, 100
  box "Inner" around a
}
style sd { shape frame bodyFill "#eeeeee" }
)");
  ASSERT_TRUE(later.diagnostics.empty()) << later.diagnostics.front().message;
  auto lv = dd::test::ok(resolve_view(later.model, "v"));
  const std::string lsvg = render_svg(lv, dd::test::ok(layout(lv, create_measure())));
  const auto group = lsvg.find("class=\"dd-group\"");
  const auto sd2 = lsvg.find("data-id=\"sd\"");
  const auto inner2 = lsvg.find(">Inner<");
  for (auto at : {group, sd2, inner2}) ASSERT_NE(at, std::string::npos) << lsvg;
  EXPECT_LT(group, sd2);
  EXPECT_LT(sd2, inner2);

  // A filled container written after the frame and pinned around it stays under it, and a box
  // elsewhere in that container keeps its place whether or not the frame has a body fill.
  auto order_of = [&](const std::string& body) {
    auto doc = dsl::parse(R"(model {
  sd = process "sd"
  c = system "C" {
    x = process "X"
    y = process "Y"
  }
}
view v {
  include **
  layout fixed
  pin c at 0, 0 size 800, 500
  pin c.x at 60, 100 size 100, 60
  pin c.y at 500, 100 size 100, 60
  pin sd at 20, 40 size 300, 300
  box "Held" around c.x
  box "Other" around c.y
}
style c { shape swimlane fill "#ccddff" }
style sd { shape frame )" + body + R"( }
)");
    EXPECT_TRUE(doc.diagnostics.empty());
    auto rv = dd::test::ok(resolve_view(doc.model, "v"));
    const std::string out = render_svg(rv, dd::test::ok(layout(rv, create_measure())));
    return std::array<std::size_t, 4>{out.find("data-id=\"c\""), out.find("data-id=\"sd\""), out.find(">Other<"),
                                      out.find(">Held<")};
  };
  const auto filled = order_of("bodyFill \"#eeeeee\"");
  const auto unfilled = order_of("");
  for (auto at : filled) ASSERT_NE(at, std::string::npos);
  for (auto at : unfilled) ASSERT_NE(at, std::string::npos);
  EXPECT_LT(filled[0], filled[1]);
  EXPECT_LT(filled[1], filled[3]);
  EXPECT_EQ(filled[2] < filled[0], unfilled[2] < unfilled[0]);

  EXPECT_NE(dd::test::item_svg(svg, "dd-node", "plain").find("height=\"120\" fill=\"none\""), std::string::npos)
      << dd::test::item_svg(svg, "dd-node", "plain");
  const Box* b = geometry.nodes.find("box");
  ASSERT_NE(b, nullptr);
  // The tab's path runs from the frame's corner to 150 right of it.
  const std::string tab = dd::test::item_svg(svg, "dd-node", "box");
  const auto m = tab.find("<path d=\"M");
  ASSERT_NE(m, std::string::npos) << tab;
  const double x0 = std::stod(tab.substr(m + 10));
  const auto h = tab.find(" H", m);
  ASSERT_NE(h, std::string::npos) << tab;
  const double x1 = std::stod(tab.substr(h + 2));
  EXPECT_DOUBLE_EQ(x0, b->x);
  EXPECT_DOUBLE_EQ(x1 - x0, 150);

  // DiaDraw's unfilled `default` body goes to draw.io as no fill, not draw.io's white.
  const std::string drawio = export_drawio(r.model, {DrawioPage{"v", geometry.nodes, geometry.edges}});
  EXPECT_NE(drawio.find("swimlaneFillColor=none"), std::string::npos) << drawio;
  EXPECT_EQ(drawio.find("swimlaneFillColor=default"), std::string::npos) << drawio;
}

TEST(Drawio, DrawsFramesWrittenInTheDslAndExportsThemAsUmlFrames) {
  auto r = dsl::parse(R"(model {
  sd = process "sd" shape frame prop "drawio.id" "d1"
  loose = process "Loose" shape frame prop "drawio.id" "d2"
  a = process "A"
  b = process "B"
  sys = system "Billing platform\nwith a long name" shape frame prop "drawio.id" "d3" {
    api = container "API"
  }
  a -> b "calls"
}
view v {
  include sd loose a b sys sys.api
  layout fixed
  pin sd at 0, 0 size 400, 200
  pin a at 40, 60
  pin b at 240, 60
}
)");
  ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
  auto view = dd::test::ok(resolve_view(r.model, "v"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  // A leaf frame is drawn behind the nodes and the edges inside it, so they keep their clicks.
  const auto frame_at = svg.find("data-id=\"sd\"");
  ASSERT_NE(frame_at, std::string::npos);
  EXPECT_LT(frame_at, svg.find("data-id=\"a\""));
  EXPECT_LT(frame_at, svg.find("class=\"dd-edge\""));
  EXPECT_NE(dd::test::item_svg(svg, "dd-node", "sd").find("<path d=\"M0,0 H60 V15 L50,30 H0 Z\""), std::string::npos)
      << svg;
  // A frame is measured large enough to hold things.
  const Box* loose = geometry.nodes.find("loose");
  ASSERT_NE(loose, nullptr);
  EXPECT_EQ(loose->width, 200);
  EXPECT_EQ(loose->height, 120);
  const Box* sys = geometry.nodes.find("sys");
  ASSERT_NE(sys, nullptr);
  // A container frame keeps its name on one line in a tab no deeper than the room above its
  // children.
  const std::string container = dd::test::item_svg(svg, "dd-node", "sys");
  EXPECT_NE(container.find(">Billing platform with a long name</text>"), std::string::npos) << container;
  const Box* api = geometry.nodes.find("sys.api");
  ASSERT_NE(api, nullptr);
  EXPECT_GE(api->y, sys->y + 30);
  // The tab fits the name although the child leaves the frame narrower.
  EXPECT_EQ(sys->x, 224);
  EXPECT_EQ(sys->y, 208);
  EXPECT_EQ(sys->width, 152);
  EXPECT_NE(container.find("<path d=\"M224,208 H449 V223 L439,238 H224 Z\""), std::string::npos) << container;
  // Past the frame the tab takes no clicks, as on the native canvases, and the picture's bounds
  // take it in, so exports do not cut it off.
  EXPECT_NE(container.find("H224 Z\" fill=\"#1d4ed8\" stroke=\"#1e40af\" stroke-width=\"1.5\" pointer-events=\"none\"/>"),
            std::string::npos)
      << container;
  EXPECT_NE(svg.find("viewBox=\"-20 -20 489 "), std::string::npos) << svg.substr(0, 200);
  EXPECT_NE(container.find("<g pointer-events=\"none\"><text"), std::string::npos) << container;

  // draw.io gets them back as UML frames.
  const std::string drawio = export_drawio(r.model, {DrawioPage{"v", geometry.nodes, geometry.edges}});
  EXPECT_NE(drawio.find("shape=umlFrame"), std::string::npos) << drawio;
  ImportResult again = import_drawio(drawio);
  const Element* sd = again.model.elements.find("sd");
  ASSERT_NE(sd, nullptr);
  EXPECT_EQ(sd->shape, std::optional<std::string>("frame"));
}

namespace {

// draw.io's fig5: a UML sequence diagram. Lifelines (one an actor) hold activation bars; the
// messages use sequenceEdgeStyle, with fixed ends (entryDy=5), a stale waypoint, a self-call whose
// points are in its lifeline's coordinates, and labels placed along the line. Its caption, which
// no scenario has, keeps the page as drawn.
const char* kSequence = R"(<mxfile><diagram name="Page-1"><mxGraphModel>
<root>
        <mxCell id="0" />
        <mxCell id="1" parent="0" />
        <mxCell id="caption" value="Fig. 5" style="text;" vertex="1" parent="1"><mxGeometry x="0" y="0" width="60" height="20" as="geometry" /></mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-1" parent="1" style="shape=umlLifeline;perimeter=lifelinePerimeter;whiteSpace=wrap;html=1;container=1;dropTarget=0;collapsible=0;recursiveResize=0;outlineConnect=0;portConstraint=eastwest;newEdgeStyle={&quot;edgeStyle&quot;:&quot;sequenceEdgeStyle&quot;,&quot;libavoidRouting&quot;:0,&quot;curved&quot;:0,&quot;rounded&quot;:0};" value=":Object" vertex="1">
          <mxGeometry height="300" width="100" x="170" y="80" as="geometry" />
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-7" parent="P3U-mCGFSPQ3Qx7CZUNc-1" style="html=1;points=[[0,0,0,0,5],[0,1,0,0,-5],[1,0,0,0,5],[1,1,0,0,-5]];perimeter=orthogonalPerimeter;outlineConnect=0;targetShapes=umlLifeline;portConstraint=eastwest;newEdgeStyle={&quot;edgeStyle&quot;:&quot;sequenceEdgeStyle&quot;,&quot;libavoidRouting&quot;:0,&quot;curved&quot;:0,&quot;rounded&quot;:0};" value="" vertex="1">
          <mxGeometry height="220" width="10" x="45" y="70" as="geometry" />
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-10" parent="P3U-mCGFSPQ3Qx7CZUNc-1" style="html=1;points=[[0,0,0,0,5],[0,1,0,0,-5],[1,0,0,0,5],[1,1,0,0,-5]];perimeter=orthogonalPerimeter;outlineConnect=0;targetShapes=umlLifeline;portConstraint=eastwest;newEdgeStyle={&quot;edgeStyle&quot;:&quot;sequenceEdgeStyle&quot;,&quot;libavoidRouting&quot;:0,&quot;curved&quot;:0,&quot;rounded&quot;:0};" value="" vertex="1">
          <mxGeometry height="40" width="10" x="55" y="170" as="geometry" />
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-11" edge="1" parent="P3U-mCGFSPQ3Qx7CZUNc-1" source="P3U-mCGFSPQ3Qx7CZUNc-7" style="html=1;align=left;spacingLeft=2;endArrow=block;edgeStyle=sequenceEdgeStyle;libavoidRouting=0;curved=0;rounded=0;defaultLabelBackgroundColor=page;labelPadding=0 4;" target="P3U-mCGFSPQ3Qx7CZUNc-10" value="self call">
          <mxGeometry relative="1" y="5" as="geometry">
            <mxPoint as="offset" />
            <Array as="points">
              <mxPoint x="85.00000000000011" y="149.9999999999999" />
              <mxPoint x="85.00000000000011" y="179.9999999999999" />
            </Array>
            <mxPoint x="70" y="150" as="sourcePoint" />
          </mxGeometry>
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-2" parent="1" style="shape=umlLifeline;perimeter=lifelinePerimeter;whiteSpace=wrap;html=1;container=1;dropTarget=0;collapsible=0;recursiveResize=0;outlineConnect=0;portConstraint=eastwest;newEdgeStyle={&quot;edgeStyle&quot;:&quot;sequenceEdgeStyle&quot;,&quot;libavoidRouting&quot;:0,&quot;curved&quot;:0,&quot;rounded&quot;:0};participant=umlActor;" value="" vertex="1">
          <mxGeometry height="300" width="20" x="90" y="80" as="geometry" />
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-3" parent="1" style="shape=umlLifeline;perimeter=lifelinePerimeter;whiteSpace=wrap;html=1;container=1;dropTarget=0;collapsible=0;recursiveResize=0;outlineConnect=0;portConstraint=eastwest;newEdgeStyle={&quot;edgeStyle&quot;:&quot;sequenceEdgeStyle&quot;,&quot;libavoidRouting&quot;:0,&quot;curved&quot;:0,&quot;rounded&quot;:0};" value=":Object" vertex="1">
          <mxGeometry height="310" width="100" x="330" y="80" as="geometry" />
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-12" parent="P3U-mCGFSPQ3Qx7CZUNc-3" style="html=1;points=[[0,0,0,0,5],[0,1,0,0,-5],[1,0,0,0,5],[1,1,0,0,-5]];perimeter=orthogonalPerimeter;outlineConnect=0;targetShapes=umlLifeline;portConstraint=eastwest;newEdgeStyle={&quot;edgeStyle&quot;:&quot;sequenceEdgeStyle&quot;,&quot;libavoidRouting&quot;:0,&quot;curved&quot;:0,&quot;rounded&quot;:0};" value="" vertex="1">
          <mxGeometry height="50" width="10" x="45" y="230" as="geometry" />
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-8" edge="1" parent="1" source="P3U-mCGFSPQ3Qx7CZUNc-2" style="html=1;verticalAlign=bottom;endArrow=block;edgeStyle=sequenceEdgeStyle;libavoidRouting=0;curved=0;rounded=0;entryX=0;entryY=0;entryDx=0;entryDy=5;defaultLabelBackgroundColor=page;labelPadding=0 4;" target="P3U-mCGFSPQ3Qx7CZUNc-7" value="dispatch">
          <mxGeometry relative="1" x="0.1861" as="geometry">
            <Array as="points">
              <mxPoint x="167.5" y="155" />
            </Array>
            <mxPoint x="120" y="155" as="sourcePoint" />
          </mxGeometry>
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-9" edge="1" parent="1" source="P3U-mCGFSPQ3Qx7CZUNc-7" style="html=1;verticalAlign=bottom;endArrow=open;dashed=1;endSize=8;edgeStyle=sequenceEdgeStyle;libavoidRouting=0;curved=0;rounded=0;exitX=0;exitY=1;exitDx=0;exitDy=-5;defaultLabelBackgroundColor=page;labelPadding=0 4;" target="P3U-mCGFSPQ3Qx7CZUNc-2" value="return">
          <mxGeometry relative="1" x="-0.1688" as="geometry">
            <Array as="points">
              <mxPoint x="167.5" y="225" />
            </Array>
            <mxPoint x="120" y="225" as="targetPoint" />
          </mxGeometry>
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-13" edge="1" parent="1" source="P3U-mCGFSPQ3Qx7CZUNc-7" style="html=1;verticalAlign=bottom;startArrow=oval;endArrow=block;startSize=8;edgeStyle=sequenceEdgeStyle;libavoidRouting=0;curved=0;rounded=0;entryX=0;entryY=0;entryDx=0;entryDy=5;defaultLabelBackgroundColor=page;labelPadding=0 4;" target="P3U-mCGFSPQ3Qx7CZUNc-12" value="dispatch">
          <mxGeometry relative="1" x="0.44" as="geometry">
            <Array as="points">
              <mxPoint x="332.5000000000001" y="314.9999999999999" />
            </Array>
            <mxPoint x="290" y="315" as="sourcePoint" />
          </mxGeometry>
        </mxCell>
      </root>
</mxGraphModel></diagram></mxfile>)";

const RouteHint* route_of(const View& view, const std::string& relationship) {
  for (const auto& h : view.hints)
    if (const auto* r = std::get_if<RouteHint>(&h); r && r->relationship == relationship) return r;
  return nullptr;
}

}  // namespace

TEST(Drawio, ImportsLifelinesWithAHeadAndADashedLine) {
  ImportResult r = import_drawio(kSequence);
  const Element* object = r.model.elements.find("Object");
  const Element* actor = r.model.elements.find("umlLifeline");
  ASSERT_TRUE(object && actor);
  EXPECT_EQ(object->shape, std::optional<std::string>("lifeline"));
  EXPECT_EQ(actor->shape, std::optional<std::string>("lifeline"));
  ASSERT_TRUE(actor->style && actor->style->find("participant"));
  EXPECT_EQ(*actor->style->find("participant"), "umlActor");

  auto view = dd::test::ok(resolve_view(r.model, "Page_1"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  const std::string lifeline = dd::test::item_svg(svg, "dd-node", "Object");
  // The 40 deep head with the name in it, and a dashed line from under it to the bottom.
  EXPECT_NE(lifeline.find("<path d=\"M220,120 V380\" fill=\"none\""), std::string::npos) << lifeline;
  EXPECT_NE(lifeline.find("stroke-dasharray=\"3 3\""), std::string::npos) << lifeline;
  EXPECT_NE(lifeline.find("<rect x=\"170\" y=\"80\" width=\"100\" height=\"40\""), std::string::npos) << lifeline;
  EXPECT_NE(lifeline.find(">:Object</text>"), std::string::npos) << lifeline;
  EXPECT_LT(std::abs(text_y(lifeline, ":Object") - 100), 8) << lifeline;
  // The actor's head is a stick figure, not a box.
  const std::string figure = dd::test::item_svg(svg, "dd-node", "umlLifeline");
  EXPECT_NE(figure.find("<circle"), std::string::npos) << figure;
  EXPECT_NE(figure.find("<path d=\"M100,120 V380\""), std::string::npos) << figure;
  EXPECT_EQ(figure.find("height=\"40\""), std::string::npos) << figure;
  // Lifelines go behind their activation bars, and the native canvases read the dashes.
  EXPECT_LT(svg.find("data-id=\"Object\""), svg.find("data-id=\"Object.shape_\""));
  auto list = draw::display_list_from_svg(svg);
  ASSERT_TRUE(list);
  bool dashed_line = false;
  for (const auto& item : list->items)
    if (item.kind == draw::Item::Path && item.owner == "Object" && !item.paint.dash.empty()) dashed_line = true;
  EXPECT_TRUE(dashed_line);
}

TEST(Drawio, RoutesSequenceMessagesAsDrawioDoes) {
  ImportResult r = import_drawio(kSequence);
  const View& v = *r.model.views.find("Page_1");
  // Fractions of the bars and lifelines, so the messages stay on them when they move.
  const RouteHint* call = route_of(v, "umlLifeline->Object.shape_");
  ASSERT_NE(call, nullptr);
  EXPECT_TRUE(call->points.empty());
  EXPECT_EQ(call->exit, (Point2{0.5, 0.25}));
  EXPECT_EQ(call->entry, (Point2{0, 0.0227}));

  auto view = dd::test::ok(resolve_view(r.model, "Page_1"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  auto points = [&](const std::string& id) {
    const EdgeRoute* route = geometry.edges.find(id);
    std::vector<std::pair<double, double>> out;
    if (route)
      for (const auto& p : route->points) out.emplace_back(std::round(p.x * 10) / 10, std::round(p.y * 10) / 10);
    return out;
  };
  using Points = std::vector<std::pair<double, double>>;
  // (The ends are kept as fractions to four places, so they land within a hundredth of a pixel.)
  // From the actor's line to the bar's fixed point 5 below its top, straight across.
  EXPECT_EQ(points("umlLifeline->Object.shape_"), (Points{{100, 155}, {215, 155}}));
  // The return leaves 5 above the bar's bottom; its stale waypoint (y 225) does not count.
  EXPECT_EQ(points("Object.shape_->umlLifeline"), (Points{{215, 365}, {100, 365}}));
  // To the other lifeline's bar, from the side of this one facing it.
  EXPECT_EQ(points("Object.shape_->Object2.shape_"), (Points{{225, 315}, {375, 315}}));
  // The self-call: a loop out to the right, its waypoints moved by its lifeline's position.
  EXPECT_EQ(points("Object.shape_->Object.shape_2"), (Points{{225, 230}, {255, 230}, {255, 260}, {235, 260}}));

  // Labels where draw.io puts them: above the line (verticalAlign=bottom), at their spot along it.
  const EdgeRoute* dispatch = geometry.edges.find("umlLifeline->Object.shape_");
  ASSERT_TRUE(dispatch && dispatch->label);
  EXPECT_NEAR(dispatch->label->x + dispatch->label->width / 2, 168.2, 0.1);
  EXPECT_NEAR(dispatch->label->y + dispatch->label->height, 153, 0.01);
  const EdgeRoute* back = geometry.edges.find("Object.shape_->umlLifeline");
  ASSERT_TRUE(back && back->label);
  EXPECT_NEAR(back->label->x + back->label->width / 2, 167.2, 0.1);
  // "self call" starts right of the loop's middle leg (align=left, 5 px off the line).
  const EdgeRoute* self = geometry.edges.find("Object.shape_->Object.shape_2");
  ASSERT_TRUE(self && self->label);
  EXPECT_EQ(self->label->x, 262);
  EXPECT_NEAR(self->label->y + self->label->height / 2, 240, 0.01);

  // The oval start of the second dispatch is drawn.
  const std::string svg = render_svg(view, geometry);
  const std::string second = dd::test::item_svg(svg, "dd-edge", "Object.shape_-&gt;Object2.shape_");
  EXPECT_NE(second.find("marker-start=\"url(#dd-m-oval-f-"), std::string::npos) << second;
}

TEST(Drawio, RoutesSequenceMessagesWithoutFixedEnds) {
  // Both ends float: the waypoint gives the y, kept where both ends reach. Without one it is
  // halfway between the centres. More than one waypoint is a hand-drawn route, kept as it is.
  // (The caption keeps the page as drawn, not a scenario.)
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="caption" value="Caption" style="text;" vertex="1" parent="1"><mxGeometry x="400" y="0" width="60" height="20" as="geometry"/></mxCell>
    <mxCell id="a" value="A" vertex="1" parent="1" style="shape=umlLifeline;perimeter=lifelinePerimeter;container=1;">
      <mxGeometry x="0" y="0" width="100" height="300" as="geometry"/></mxCell>
    <mxCell id="b" value="B" vertex="1" parent="1" style="shape=umlLifeline;perimeter=lifelinePerimeter;container=1;size=60;">
      <mxGeometry x="200" y="0" width="100" height="200" as="geometry"/></mxCell>
    <mxCell id="m1" value="one" edge="1" parent="1" source="a" target="b" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="150" y="100"/></Array></mxGeometry></mxCell>
    <mxCell id="m2" value="two" edge="1" parent="1" source="a" target="b" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="150" y="250"/></Array></mxGeometry></mxCell>
    <mxCell id="m3" value="three" edge="1" parent="1" source="b" target="a" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="m4" value="four" edge="1" parent="1" source="a" target="b" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="120" y="80"/><mxPoint x="180" y="90"/></Array></mxGeometry></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  const View& v = *r.model.views.find("Main");
  const RouteHint* one = route_of(v, "A->B");
  ASSERT_NE(one, nullptr);
  EXPECT_EQ(one->exit, (Point2{0.5, 0.3333}));
  EXPECT_EQ(one->entry, (Point2{0.5, 0.5}));
  // Below B's bottom: clamped to it.
  const RouteHint* two = route_of(v, "A->B#2");
  ASSERT_NE(two, nullptr);
  EXPECT_EQ(two->exit, (Point2{0.5, 0.6667}));
  EXPECT_EQ(two->entry, (Point2{0.5, 1}));
  // Halfway between the centres (150 and 100).
  const RouteHint* three = route_of(v, "B->A");
  ASSERT_NE(three, nullptr);
  EXPECT_EQ(three->exit, (Point2{0.5, 0.625}));
  EXPECT_EQ(three->entry, (Point2{0.5, 0.4167}));
  const RouteHint* four = route_of(v, "A->B#3");
  ASSERT_NE(four, nullptr);
  EXPECT_EQ(four->points, (std::vector<Point2>{{120, 80}, {180, 90}}));
  EXPECT_FALSE(four->exit);
  // In the text, the three lines from A to B are named after their labels, and the routes name
  // them: `route A -> B` would not say which. The one line from B to A stays by its ends.
  const std::string text = dsl::print(r.model);
  for (const char* line : {"one = A -> B \"one\"", "two = A -> B \"two\"", "four = A -> B \"four\"",
                           "route one ", "route two ", "route four ", "route B -> A "})
    EXPECT_NE(text.find(line), std::string::npos) << line << "\n" << text;
  EXPECT_EQ(text.find(" #"), std::string::npos) << text;
  const dsl::ParseResult back = dsl::parse(text);
  EXPECT_TRUE(back.diagnostics.empty()) << back.diagnostics[0].message;
  EXPECT_EQ(back.model.views.find("Main")->hints.size(), v.hints.size());
}

TEST(Drawio, RoutesPinnedSelfAndOutOfReachMessages) {
  // Bars on lifeline A (x 0) and B (x 200); the routes come back as fractions of the bars.
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="A" value="A" vertex="1" parent="1" style="shape=umlLifeline;container=1;">
      <mxGeometry x="0" y="0" width="100" height="300" as="geometry"/></mxCell>
    <mxCell id="B" value="B" vertex="1" parent="1" style="shape=umlLifeline;container=1;">
      <mxGeometry x="200" y="0" width="100" height="300" as="geometry"/></mxCell>
    <mxCell id="a1" value="a1" vertex="1" parent="A" style="perimeter=orthogonalPerimeter;">
      <mxGeometry x="45" y="50" width="10" height="100" as="geometry"/></mxCell>
    <mxCell id="a2" value="a2" vertex="1" parent="A" style="perimeter=orthogonalPerimeter;">
      <mxGeometry x="55" y="90" width="10" height="30" as="geometry"/></mxCell>
    <mxCell id="c1" value="c1" vertex="1" parent="A" style="perimeter=orthogonalPerimeter;">
      <mxGeometry x="45" y="20" width="10" height="20" as="geometry"/></mxCell>
    <mxCell id="b1" value="b1" vertex="1" parent="B" style="perimeter=orthogonalPerimeter;">
      <mxGeometry x="45" y="150" width="10" height="50" as="geometry"/></mxCell>
    <mxCell id="both" value="both" edge="1" parent="1" source="a1" target="b1"
      style="edgeStyle=sequenceEdgeStyle;exitX=1;exitY=0;exitDy=10;entryX=0;entryY=0;entryDy=10;">
      <mxGeometry x="0.5" y="1e300" relative="1" as="geometry"/></mxCell>
    <mxCell id="reach" value="reach" edge="1" parent="1" source="a1" target="b1"
      style="edgeStyle=sequenceEdgeStyle;entryX=0;entryY=1;">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="apart" value="apart" edge="1" parent="1" source="c1" target="b1" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="self" value="self" edge="1" parent="1" source="a1" target="a2" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="pinned" value="pinned" edge="1" parent="A" source="a1" target="a2"
      style="edgeStyle=sequenceEdgeStyle;entryX=1;entryY=0;entryDy=5;">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="90" y="70"/></Array></mxGeometry></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  const View& v = *r.model.views.find("Main");
  auto route = [&](const std::string& drawio_id) -> const RouteHint* {
    for (const auto& rel : r.model.relationships)
      if (const std::string* id = rel.properties.find("drawio.id"); id && *id == drawio_id) return route_of(v, rel.id);
    return nullptr;
  };
  auto check = [&](const std::string& id, std::vector<Point2> via, Point2 exit, Point2 entry) {
    const RouteHint* h = route(id);
    ASSERT_NE(h, nullptr) << id;
    EXPECT_EQ(h->points, via) << id;
    EXPECT_EQ(h->exit, exit) << id;
    EXPECT_EQ(h->entry, entry) << id;
  };
  // Both ends pinned: the pins are the message.
  check("both", {}, {1, 0.1}, {0, 0.2});
  // A pin out of the other end's reach: a straight line from that end's nearest point.
  check("reach", {}, {1, 1}, {0, 1});
  // Ends that share no y: a straight line between them.
  check("apart", {}, {1, 1}, {0, 0});
  // A self-call without waypoints leaves at the bar's middle and comes back 30 lower, 30 out.
  check("self", {{85, 100}, {85, 130}}, {1, 0.5}, {1, 1});
  // A pinned target gives the loop's return; the waypoint (in A's coordinates) its way out.
  check("pinned", {{90, 70}, {90, 95}}, {1, 0.2}, {1, 0.1667});

  // A huge label y is bounded on import, so the spot along the line survives.
  const Relationship* both = nullptr;
  for (const auto& rel : r.model.relationships)
    if (const std::string* id = rel.properties.find("drawio.id"); id && *id == "both") both = &rel;
  ASSERT_TRUE(both && both->style);
  auto anchor = label_anchor_of(both->style);
  ASSERT_TRUE(anchor);
  EXPECT_EQ(anchor->along, 0.5);
  EXPECT_EQ(anchor->away, 1e6);
}

TEST(Drawio, ReadsABadLifelineSizeAsDrawiosDefault) {
  // A negative or unreadable head size is 40 for the messages as for the drawing. (The caption
  // keeps the page as drawn, not a scenario.)
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="caption" value="Caption" style="text;" vertex="1" parent="1"><mxGeometry x="400" y="0" width="60" height="20" as="geometry"/></mxCell>
    <mxCell id="l" value="L" vertex="1" parent="1" style="shape=umlLifeline;size=-5;">
      <mxGeometry x="0" y="0" width="100" height="300" as="geometry"/></mxCell>
    <mxCell id="m" value="M" vertex="1" parent="1" style="shape=umlLifeline;size=abc;">
      <mxGeometry x="200" y="0" width="100" height="300" as="geometry"/></mxCell>
    <mxCell id="e" value="early" edge="1" parent="1" source="l" target="m" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="150" y="10"/></Array></mxGeometry></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  ImportResult r = import_drawio(xml);
  const RouteHint* h = route_of(*r.model.views.find("Main"), "L->M");
  ASSERT_NE(h, nullptr);
  EXPECT_EQ(h->exit, (Point2{0.5, 0.1333}));
  EXPECT_EQ(h->entry, (Point2{0.5, 0.1333}));
  auto view = dd::test::ok(resolve_view(r.model, "Main"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  EXPECT_NE(dd::test::item_svg(svg, "dd-node", "L").find("width=\"100\" height=\"40\""), std::string::npos) << svg;
  EXPECT_NE(dd::test::item_svg(svg, "dd-node", "M").find("width=\"100\" height=\"40\""), std::string::npos) << svg;
}

TEST(Drawio, DrawsADashedLifelineWithOneDashPattern) {
  // dashed=1 dashes the head and the line through the paint; the line takes no second pattern,
  // which would make the SVG invalid.
  auto r = dsl::parse(R"(model {
  a = process "A" shape lifeline style "dashed=1" prop "drawio.id" "d1"
  b = process "B" shape lifeline style "lifelineDashed=0" prop "drawio.id" "d2"
}
view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 300
  pin b at 200, 0 size 100, 300
}
)");
  ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
  auto view = dd::test::ok(resolve_view(r.model, "v"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string svg = render_svg(view, geometry);
  const std::string a = dd::test::item_svg(svg, "dd-node", "a");
  const auto line = a.find("<path d=\"M50,40 V300\"");
  ASSERT_NE(line, std::string::npos) << a;
  const std::string path = a.substr(line, a.find("/>", line) - line);
  const auto first = path.find("stroke-dasharray=");
  ASSERT_NE(first, std::string::npos) << path;
  EXPECT_EQ(path.find("stroke-dasharray=", first + 1), std::string::npos) << path;
  // lifelineDashed=0 draws the line solid.
  const std::string b = dd::test::item_svg(svg, "dd-node", "b");
  EXPECT_NE(b.find("<path d=\"M250,40 V300\""), std::string::npos) << b;
  EXPECT_EQ(b.find("stroke-dasharray"), std::string::npos) << b;
}

TEST(Drawio, ExportsLifelinesAndMessagesBackToDrawio) {
  // DSL lifelines go out as umlLifeline; a straight message keeps its y in one waypoint and its
  // label's spot in its geometry, so draw.io draws it where it was.
  auto r = dsl::parse(R"(model {
  a = process "A" shape lifeline style "participant=umlActor" prop "drawio.id" "d1"
  b = process "B" shape lifeline prop "drawio.id" "d2"
  caption = process "Caption" prop "drawio.id" "d4"
  a -> b "call" style "edgeStyle=sequenceEdgeStyle;verticalAlign=bottom;labelAt=0.25,3;labelOffset=1,2" prop "drawio.id" "d3"
}
view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 300
  pin b at 200, 0 size 100, 300
  pin caption at 400, 0 size 80, 40
  route a -> b from 0.5, 0.5 to 0.5, 0.5
}
)");
  ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
  auto view = dd::test::ok(resolve_view(r.model, "v"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  const std::string drawio = export_drawio(r.model, {DrawioPage{"v", geometry.nodes, geometry.edges}});
  EXPECT_NE(drawio.find("shape=umlLifeline;perimeter=lifelinePerimeter;"), std::string::npos) << drawio;
  EXPECT_NE(drawio.find("participant=umlActor;"), std::string::npos) << drawio;
  EXPECT_NE(drawio.find("verticalAlign=bottom;"), std::string::npos) << drawio;
  EXPECT_NE(drawio.find("<mxGeometry x=\"0.25\" y=\"3\" relative=\"1\" as=\"geometry\"><Array as=\"points\">"
                        "<mxPoint x=\"150\" y=\"150\"/></Array><mxPoint x=\"1\" y=\"2\" as=\"offset\"/></mxGeometry>"),
            std::string::npos)
      << drawio;
  // The caption keeps the page as drawn when it is read back (not a scenario).
  ImportResult again = import_drawio(drawio);
  const Relationship* call = again.model.relationships.find("A->B");
  ASSERT_TRUE(call && call->style);
  ASSERT_TRUE(call->style->find("labelAt") && call->style->find("labelOffset"));
  EXPECT_EQ(*call->style->find("labelAt"), "0.25,3");
  EXPECT_EQ(*call->style->find("labelOffset"), "1,2");
  const RouteHint* back = route_of(*again.model.views.find("v"), "A->B");
  ASSERT_NE(back, nullptr);
  EXPECT_EQ(back->exit, (Point2{0.5, 0.5}));
  EXPECT_EQ(back->entry, (Point2{0.5, 0.5}));
}

TEST(Drawio, ExportsAScenarioAsDrawiosSequenceDiagram) {
  // Each participant a lifeline as tall as the view's, its bars and destruction inside it, the
  // messages between bars and lifelines through one waypoint, and the frame and note.
  auto r = dsl::parse(R"(model {
  user = person "User"
  web = component "Web"
  db = component "DB"
  login = scenario "Log in" {
    user -> web "log in"
    activate web
    alt "known" {
      web -> db "find"
      db --> web "row"
    } else "unknown" {
      web ->> db "audit"
    }
    note "checks the hash" right of web
    web --> user "ok"
    deactivate web
    found -> db "tick"
    destroy db
  }
}
view v of login {
  include user web db
}
)");
  ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
  auto view = dd::test::ok(resolve_view(r.model, "v"));
  auto geometry = dd::test::ok(layout(view, create_measure()));
  ASSERT_TRUE(geometry.sequence);
  const std::string drawio =
      export_drawio(r.model, {DrawioPage{"v", geometry.nodes, geometry.edges, {}, false, geometry.sequence}});
  auto count = [&](std::string_view part) {
    std::size_t n = 0;
    for (auto at = drawio.find(part); at != std::string::npos; at = drawio.find(part, at + 1)) ++n;
    return n;
  };
  EXPECT_EQ(count("shape=umlLifeline;"), 3u) << drawio;
  EXPECT_EQ(count("participant=umlActor;"), 1u) << drawio;
  EXPECT_EQ(count("perimeter=orthogonalPerimeter;"), 1u) << drawio;
  EXPECT_EQ(count("shape=umlDestroy;"), 1u) << drawio;
  EXPECT_EQ(count("edgeStyle=sequenceEdgeStyle;"), 6u) << drawio;
  EXPECT_EQ(count("shape=umlFrame;"), 1u) << drawio;
  EXPECT_EQ(count("shape=note;"), 1u) << drawio;
  EXPECT_NE(drawio.find("value=\"[unknown]\""), std::string::npos) << drawio;
  // The bar sits in web's lifeline, and the call into it ends on it.
  EXPECT_NE(drawio.find("id=\"web-bar\" value=\"\""), std::string::npos) << drawio;
  EXPECT_NE(drawio.find("vertex=\"1\" parent=\"web\"><mxGeometry"), std::string::npos) << drawio;
  EXPECT_NE(drawio.find("value=\"log in\" style=\"html=1;verticalAlign=bottom;edgeStyle=sequenceEdgeStyle;endArrow=block;\" "
                        "edge=\"1\" parent=\"1\" source=\"user\" target=\"web-bar\""),
            std::string::npos)
      << drawio;
  // A reply is dashed with an open head; a found message starts from a dot at a loose point.
  EXPECT_NE(drawio.find("value=\"row\" style=\"html=1;verticalAlign=bottom;edgeStyle=sequenceEdgeStyle;dashed=1;"
                        "endArrow=open;endSize=8;\""),
            std::string::npos)
      << drawio;
  EXPECT_NE(drawio.find("startArrow=oval;startFill=1;\" edge=\"1\" parent=\"1\" target=\"db\"><mxGeometry relative=\"1\" "
                        "as=\"geometry\"><mxPoint"),
            std::string::npos)
      << drawio;

  // Read back, the page keeps its six messages, as lines or as a scenario's steps.
  ImportResult again = import_drawio(drawio);
  std::size_t messages = 0;
  for (const auto& rel : again.model.relationships)
    if (const std::string* style = rel.properties.find("drawio.style"); style && style->find("sequenceEdgeStyle") != std::string::npos)
      ++messages;
  for (const auto& sc : again.model.scenarios)
    for (const auto& step : sc.steps) messages += std::holds_alternative<SequenceMessage>(step) ? 1 : 0;
  EXPECT_EQ(messages, 6u);

  // A participant named as a cell the export makes up keeps its id; a name with markup is
  // escaped; a create, a self-call, a lost message and a ref are written as draw.io draws them.
  auto more = dsl::parse(R"(model {
  frame = component "A <b> & c" prop "link" "https://example.com" prop "id" "x" prop "a b" "1"
    prop "a_b" "2"
  b = component "B"
  c = component "C"
  s = scenario {
    frame -> new b "make"
    b -> b "self"
    b -> lost "gone"
    ref "Log in" over frame b
    opt "maybe" {
      frame -> b "poke"
    }
    group "named" {
      frame -> c "hi"
    }
  }
}
style b { fill "#ff0000" }
style c { shape actor }
view v of s {
  include frame b c
}
)");
  ASSERT_TRUE(more.diagnostics.empty()) << more.diagnostics.front().message;
  auto more_view = dd::test::ok(resolve_view(more.model, "v"));
  auto more_geometry = dd::test::ok(layout(more_view, create_measure()));
  const std::string xml =
      export_drawio(more.model, {DrawioPage{"v", more_geometry.nodes, more_geometry.edges, {}, false, more_geometry.sequence}});
  // Its link goes on its object, and its `id` property does not write the attribute twice.
  EXPECT_NE(xml.find("<object label=\"A &amp;lt;b&amp;gt; &amp;amp; c\" id=\"frame\" link=\"https://example.com\""),
            std::string::npos)
      << xml;
  EXPECT_EQ(xml.find("id=\"x\""), std::string::npos) << xml;
  // A participant's look and shape from its style block.
  const auto b_cell = xml.find("<mxCell id=\"b\"");
  ASSERT_NE(b_cell, std::string::npos) << xml;
  EXPECT_NE(xml.substr(b_cell, xml.find('>', b_cell) - b_cell).find("fillColor=#ff0000;"), std::string::npos) << xml;
  const auto c_cell = xml.find("<mxCell id=\"c\"");
  ASSERT_NE(c_cell, std::string::npos) << xml;
  EXPECT_NE(xml.substr(c_cell, xml.find('>', c_cell) - c_cell).find("participant=umlActor;"), std::string::npos) << xml;
  // A group frame: its tab says group, its label is a guard.
  EXPECT_NE(xml.find("value=\"group\" style=\"shape=umlFrame;"), std::string::npos) << xml;
  EXPECT_NE(xml.find("value=\"[named]\""), std::string::npos) << xml;
  EXPECT_NE(xml.find("value=\"opt\" style=\"shape=umlFrame;"), std::string::npos) << xml;
  EXPECT_NE(xml.find("value=\"[maybe]\""), std::string::npos) << xml;
  EXPECT_NE(xml.find("value=\"ref\" style=\"shape=umlFrame;"), std::string::npos) << xml;
  EXPECT_NE(xml.find("value=\"Log in\""), std::string::npos) << xml;
  // The create is dashed with an open head; the lost message ends in a dot at a loose point.
  EXPECT_NE(xml.find("value=\"make\" style=\"html=1;verticalAlign=bottom;edgeStyle=sequenceEdgeStyle;dashed=1;"), std::string::npos)
      << xml;
  EXPECT_NE(xml.find("endArrow=oval;endFill=1;\" edge=\"1\" parent=\"1\" source=\"b"), std::string::npos) << xml;
  EXPECT_NE(xml.find("as=\"targetPoint\"/><Array as=\"points\">"), std::string::npos) << xml;
  // The self-call goes out and back through two waypoints.
  const auto self = xml.find("value=\"self\"");
  ASSERT_NE(self, std::string::npos);
  const std::string self_cell = xml.substr(self, xml.find("</mxCell>", self) - self);
  std::size_t waypoints = 0;
  for (auto at = self_cell.find("<mxPoint"); at != std::string::npos; at = self_cell.find("<mxPoint", at + 1)) ++waypoints;
  EXPECT_EQ(waypoints, 2u) << self_cell;
  // Two keys that map to one attribute name write it once.
  const auto a_b = xml.find(" a_b=\"");
  ASSERT_NE(a_b, std::string::npos) << xml;
  EXPECT_EQ(xml.find(" a_b=\"", a_b + 1), std::string::npos) << xml;

  // Read back, the participant keeps its link and every message stays attached to its lifelines.
  ImportResult back = import_drawio(xml);
  ASSERT_TRUE(back.report.dropped.empty()) << back.report.dropped.front().message;
  bool linked = false;
  for (const auto& e : back.model.elements)
    if (const std::string* link = e.properties.find("link"); link && *link == "https://example.com") linked = true;
  EXPECT_TRUE(linked);
  // The messages come back as the scenario's (or as lines, if the page is kept as drawn).
  std::vector<std::string> labels;
  auto attached = [&](const ElementId& id) {
    EXPECT_TRUE(id.empty() || back.model.elements.find(id) != nullptr) << id;
  };
  for (const auto& rel : back.model.relationships)
    if (const std::string* style = rel.properties.find("drawio.style"); style && style->find("sequenceEdgeStyle") != std::string::npos) {
      labels.push_back(rel.label.value_or(""));
      attached(rel.source.element);
      attached(rel.target.element);
    }
  for (const auto& sc : back.model.scenarios)
    for (const auto& step : sc.steps)
      if (const auto* m = std::get_if<SequenceMessage>(&step)) {
        labels.push_back(m->label.value_or(""));
        attached(m->from);
        attached(m->to);
      }
  EXPECT_EQ(labels, (std::vector<std::string>{"make", "self", "gone", "poke", "hi"}));
}

TEST(Import, DetectsFormats) {
  EXPECT_EQ(detect_format("a.mmd", ""), std::optional<Format>(Format::Mermaid));
  EXPECT_EQ(detect_format("a.drawio.png", ""), std::optional<Format>(Format::Drawio));
  EXPECT_EQ(detect_format("a.txt", "<mxfile>"), std::optional<Format>(Format::Drawio));
  EXPECT_EQ(detect_format("a.txt", "\n  flowchart LR\nA-->B"), std::optional<Format>(Format::Mermaid));
  EXPECT_EQ(detect_format("a.txt", "@startuml"), std::optional<Format>(Format::PlantUml));
  EXPECT_FALSE(detect_format("a.txt", "hello").has_value());
  // A keyword at the start of any line, after blanks, and only as a whole word.
  EXPECT_EQ(detect_format("a.txt", "// c\r\n\tworkspace {\r\n}"), std::optional<Format>(Format::Structurizr));
  EXPECT_EQ(detect_format("a.txt", "x\ngraph"), std::optional<Format>(Format::Mermaid));
  EXPECT_FALSE(detect_format("a.txt", "workspaces\ngraphs\nflowchart_x\n").has_value());
  EXPECT_FALSE(detect_format("a.txt", "a workspace\nthe graph").has_value());
  EXPECT_FALSE(detect_format("a.txt", "").has_value());
  EXPECT_EQ(detect_format("a.txt", "x\rgraph"), std::optional<Format>(Format::Mermaid));
  EXPECT_EQ(detect_format("a.txt", " \t\n workspace"), std::optional<Format>(Format::Structurizr));
  EXPECT_EQ(detect_format("a.txt", "\xEF\xBB\xBFworkspace {"), std::optional<Format>(Format::Structurizr));
  // Linear on many blank lines, matching or not.
  EXPECT_EQ(detect_format("a.txt", "x" + std::string(20000, '\n') + "graph"), std::optional<Format>(Format::Mermaid));
  // The other diagram types, by a header no other text starts with, after front matter and comments.
  EXPECT_EQ(detect_format("a.txt", "%% notes\nsequenceDiagram\n  A->>B: hi"), std::optional<Format>(Format::Mermaid));
  EXPECT_EQ(detect_format("a.txt", "---\ntitle: x\n---\nerDiagram\n"), std::optional<Format>(Format::Mermaid));
  EXPECT_EQ(detect_format("a.txt", "C4Context\n"), std::optional<Format>(Format::Mermaid));
  EXPECT_EQ(detect_format("a.txt", "pie title Pets\n"), std::nullopt);
  EXPECT_EQ(detect_format("a.txt", "hello\nsequenceDiagram\n"), std::nullopt);
  EXPECT_FALSE(detect_format("a.txt", "x" + std::string(20000, '\n') + "z").has_value());
}

TEST(Bpmn, ImportsAProcessWithDiagramInterchange) {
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
  EXPECT_EQ(s.facts, (Facts{{"trigger", {"timer"}, FactValueKind::Word}}));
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
  EXPECT_EQ(std::get<RouteHint>(v.hints[2]).exit, std::optional<Point2>(Point2{1, 0.5}));
}

TEST(Bpmn, RejectsOtherXml) {
  ImportResult r = import_bpmn("<root/>");
  ASSERT_EQ(r.report.dropped.size(), 1u);
  EXPECT_EQ(r.report.dropped[0].construct, std::optional<std::string>("definitions"));
}

TEST(Bpmn, ExportsWhatItImportsFromFixedGeometry) {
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
  EXPECT_NE(out.find("<dc:Bounds x=\"100\" y=\"0\" width=\"50\" height=\"50\"/>"), std::string::npos);
  ImportResult second = import_bpmn(out);
  EXPECT_TRUE(second.report.dropped.empty());
  EXPECT_EQ(second.model.elements.size(), 3u);
  EXPECT_EQ(second.model.relationships.size(), 2u);
}

// A boundary event sits `on` its activity, and goes back out as its attachedToRef.
TEST(Bpmn, ABoundaryEventIsOnItsActivity) {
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
  EXPECT_NE(out.find("<bpmn:boundaryEvent id=\"late\" attachedToRef=\"ship\""), std::string::npos) << out;
  auto at = out.find("attachedToRef");
  EXPECT_EQ(out.find("attachedToRef", at + 1), std::string::npos) << out;  // once
  ImportResult second = import_bpmn(out);
  const Element* again = second.model.elements.find("late");
  ASSERT_TRUE(again);
  EXPECT_EQ(again->on, std::optional<ElementId>("ship"));
}

namespace {
/// A property's value, or nothing.
std::optional<std::string> prop_value(const Properties& props, std::string_view key) {
  const std::string* v = props.find(key);
  return v ? std::optional<std::string>(*v) : std::nullopt;
}
}  // namespace

// What BPMN states as markers and attributes comes in as facts and goes back out the same.
TEST(Bpmn, ReadsAndWritesFacts) {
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
  auto word = [](std::string name, std::string value) { return Fact{std::move(name), {std::move(value)}}; };
  // Elements by their BPMN id (the ones in the shop's pool are nested in it).
  auto by_bpmn_id = [](const Model& m, std::string_view id) -> const Element* {
    for (const auto& e : m.elements)
      if (const std::string* b = e.properties.find("bpmn.id"); b && *b == id) return &e;
    return nullptr;
  };
  for (const char* id : {"start", "review", "call", "late", "ok", "wait", "sub", "done", "dor", "buyer", "note"})
    ASSERT_TRUE(by_bpmn_id(first.model, id)) << id;
  auto element = [&](std::string_view id) -> const Element& { return *by_bpmn_id(first.model, id); };
  EXPECT_EQ(element("start").kind, "bpmn:start");
  EXPECT_EQ(element("start").facts, (Facts{word("trigger", "multiple"), word("interrupting", "false")}));
  EXPECT_EQ(prop_value(element("start").properties, "bpmn.triggers"), std::optional<std::string>("message,signal"));
  EXPECT_EQ(prop_value(element("start").properties, "bpmn.definitionIds"), std::optional<std::string>("md,"));
  EXPECT_FALSE(element("start").properties.find("bpmn.isInterrupting"));
  EXPECT_EQ(element("review").kind, "bpmn:usertask");
  EXPECT_EQ(element("review").facts, (Facts{word("loop", "sequential"), word("compensation", "true")}));
  EXPECT_FALSE(element("review").properties.find("bpmn.isForCompensation"));
  EXPECT_EQ(element("call").facts, (Facts{word("calls", "usertask")}));
  EXPECT_EQ(element("late").kind, "bpmn:boundary");
  EXPECT_EQ(element("late").facts, (Facts{word("trigger", "timer"), word("interrupting", "false")}));
  EXPECT_EQ(element("ok").kind, "bpmn:exclusive");
  EXPECT_EQ(element("wait").facts, (Facts{word("instantiate", "true"), word("parallel", "true")}));
  EXPECT_EQ(element("sub").kind, "bpmn:eventsubprocess");
  EXPECT_FALSE(element("sub").properties.find("bpmn.triggeredByEvent"));
  EXPECT_TRUE(element("done").facts.empty());
  EXPECT_EQ(element("dor").kind, "bpmn:dataobject");
  EXPECT_EQ(element("dor").facts,
            (Facts{word("collection", "true"), Fact{"state", {"approved"}, FactValueKind::Text}}));
  EXPECT_EQ(element("buyer").kind, "bpmn:pool");
  EXPECT_EQ(element("buyer").facts, (Facts{word("multiple", "true")}));
  EXPECT_EQ(element("note").kind, "bpmn:annotation");
  std::map<std::string, const Relationship*, std::less<>> rels;
  for (const auto& r : first.model.relationships)
    if (const std::string* id = r.properties.find("bpmn.id")) rels[*id] = &r;
  for (const char* id : {"yes", "no", "as", "mf"}) ASSERT_TRUE(rels.count(id)) << id;
  EXPECT_EQ(rels["yes"]->kind, std::nullopt);
  EXPECT_EQ(rels["yes"]->facts, (Facts{Fact{"condition", {"approved"}, FactValueKind::Text}}));
  EXPECT_FALSE(rels["yes"]->properties.find("bpmn.condition"));
  EXPECT_EQ(rels["no"]->facts, (Facts{word("default", "true")}));
  EXPECT_FALSE(rels["no"]->properties.find("bpmn.isDefault"));
  EXPECT_EQ(rels["as"]->kind, std::optional<std::string>("bpmn:association"));
  EXPECT_EQ(rels["as"]->facts, (Facts{word("towards", "target")}));
  EXPECT_EQ(rels["mf"]->kind, std::optional<std::string>("bpmn:messageflow"));
  EXPECT_EQ(rels["mf"]->facts, (Facts{Fact{"message", {"msg"}, FactValueKind::Element}}));
  EXPECT_FALSE(rels["mf"]->properties.find("bpmn.messageRef"));
  EXPECT_FALSE(element("ok").properties.find("bpmn.default"));
  // The printed document reads back with no diagnostic: no property the kinds and facts replaced,
  // and every fact and value one the bpmn library declares.
  {
    const std::string printed = dsl::print(first.model);
    auto back = dsl::parse(printed);
    for (const auto& d : back.diagnostics) ADD_FAILURE() << d.message << "\n" << printed;
    EXPECT_EQ(dsl::print(back.model), printed);
  }

  const std::string out = export_bpmn(first.model, fixed_pages(first.model));
  for (const char* expected :
       {"<bpmn:startEvent id=\"start\" isInterrupting=\"false\">",
        "<bpmn:messageEventDefinition id=\"md\"/><bpmn:signalEventDefinition id=\"start_signalEventDefinition\"/>",
        "<bpmn:userTask id=\"review\" isForCompensation=\"true\">",
        "<bpmn:multiInstanceLoopCharacteristics isSequential=\"true\"/>",
        "<bpmn:callActivity id=\"call\" calledElement=\"gut\">", "<bpmn:globalUserTask id=\"gut\"/>",
        // DI's isMarkerVisible="false" came in as the gateway's style `gatewayMarker false`.
        "bpmnElement=\"ok\" isMarkerVisible=\"false\"",
        "<bpmn:boundaryEvent id=\"late\" attachedToRef=\"review\" cancelActivity=\"false\">",
        "<bpmn:timerEventDefinition id=\"late_timerEventDefinition\"/>",
        "<bpmn:exclusiveGateway id=\"ok\" default=\"no\">",
        "<bpmn:eventBasedGateway id=\"wait\" instantiate=\"true\" eventGatewayType=\"Parallel\">",
        "<bpmn:subProcess id=\"sub\" triggeredByEvent=\"true\">",
        "<bpmn:dataObject id=\"do\" isCollection=\"true\"/>",
        "<bpmn:dataState name=\"approved\"/>",
        "<bpmn:association id=\"as\" sourceRef=\"note\" targetRef=\"review\" associationDirection=\"One\">",
        "<bpmn:conditionExpression xsi:type=\"bpmn:tFormalExpression\">approved</bpmn:conditionExpression>",
        "<bpmn:messageFlow id=\"mf\" sourceRef=\"buyer\" targetRef=\"start\" messageRef=\"msg\">",
        "<bpmn:participantMultiplicity minimum=\"2\" maximum=\"2\"/>"})
    EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;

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
TEST(Bpmn, WritesFactsOfADiagramDrawnInDiaDraw) {
  Model m;
  auto add = [&](std::string id, std::string kind, Facts facts = {}) {
    Element e;
    e.id = id;
    e.kind = std::move(kind);
    e.facts = std::move(facts);
    m.elements.set(std::move(id), std::move(e));
  };
  add("s", "bpmn:start", {Fact{"trigger", {"parallelmultiple"}}});
  add("c", "bpmn:callactivity", {Fact{"calls", {"scripttask"}}});
  add("buyer", "bpmn:pool");
  add("seller", "bpmn:pool");
  add("ct", "bpmn:choreographytask",
      {Fact{"party", {"buyer", "seller"}, FactValueKind::Element},
       Fact{"initiator", {"buyer"}, FactValueKind::Element}, Fact{"loop", {"standard"}}});
  const std::string out = export_bpmn(m, {});
  for (const char* expected :
       {"<bpmn:startEvent id=\"s\" parallelMultiple=\"true\">",
        "<bpmn:messageEventDefinition id=\"s_messageEventDefinition\"/><bpmn:signalEventDefinition",
        "<bpmn:globalScriptTask id=\"c_called\"/>", "calledElement=\"c_called\"",
        "loopType=\"Standard\" initiatingParticipantRef=\"buyer\"",
        "<bpmn:participantRef>buyer</bpmn:participantRef><bpmn:participantRef>seller</bpmn:participantRef>"})
    EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
}

// What the kinds and facts cannot hold is reported or kept, never lost without a word, and an
// attribute is written once whatever a document's properties say.
TEST(Bpmn, KeepsOrReportsWhatFactsDoNotHold) {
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
    for (const auto& d : r.report.dropped)
      if (d.construct == construct) return true;
    return false;
  };
  EXPECT_TRUE(dropped("initiatingParticipantRef")) << testing::PrintToString(r.report.dropped.size());
  const Element* it = nullptr;
  const Element* buyer = nullptr;
  for (const auto& e : r.model.elements) {
    if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("it")) it = &e;
    if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("buyer")) buyer = &e;
  }
  ASSERT_TRUE(it && buyer);
  // The kind stands for two types; which one it was is kept for the exporter.
  EXPECT_EQ(it->kind, "bpmn:throw");
  EXPECT_EQ(prop_value(it->properties, "bpmn.element"), std::optional<std::string>("implicitThrowEvent"));
  EXPECT_EQ(prop_value(buyer->properties, "bpmn.multiplicity"), std::optional<std::string>("0..10"));
  const std::string out = export_bpmn(r.model, {});
  for (const char* expected : {"<bpmn:implicitThrowEvent id=\"it\"", "associationDirection=\"Both\"",
                               "<bpmn:participantMultiplicity minimum=\"0\" maximum=\"10\"/>"})
    EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
}

// An attribute whose old key is retired, on a type no fact holds it for, is kept as written:
// the imported document has no errors, and the export writes the attribute back once.
TEST(Bpmn, AnImportHasNoRetiredKeys) {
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
        EXPECT_FALSE(library::is_bpmn_retired_property(std::string_view(k).substr(5))) << e.id << " " << k;
      }
    }
  }
  const std::string printed = dsl::print(r.model);
  SCOPED_TRACE(printed);
  auto back = dsl::parse(printed);
  for (const auto& d : back.diagnostics) ADD_FAILURE() << d.message;
  const Element* rt = back.model.elements.find("shop.rt");
  ASSERT_TRUE(rt);
  EXPECT_TRUE(find_fact(rt->facts, "instantiate"));
  const std::string out = export_bpmn(back.model, {});
  for (const char* expected :
       {"<bpmn:receiveTask id=\"rt\" instantiate=\"true\"", "<bpmn:adHocSubProcess id=\"ah\" triggeredByEvent=\"true\"",
        "<bpmn:transaction id=\"tx\" triggeredByEvent=\"false\"", "isForCompensation=\"true\"",
        "<bpmn:participantMultiplicity/>",
        // What the export reads for something else is kept as written: a task's isExecutable, an
        // event's own messageRef beside its definition's.
        "<bpmn:task id=\"x\" isExecutable=\"true\"", "<bpmn:intermediateCatchEvent id=\"ce\" messageRef=\"M1\"",
        "<bpmn:messageEventDefinition id=\"ce_messageEventDefinition\" messageRef=\"M2\""})
    EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
  auto count = [&](std::string_view what) {
    std::size_t n = 0;
    for (auto at = out.find(what); at != std::string::npos; at = out.find(what, at + 1)) ++n;
    return n;
  };
  EXPECT_EQ(count("instantiate="), 1u) << out;
  EXPECT_EQ(count("triggeredByEvent="), 2u) << out;
}

// An attribute a type does not take for a fact is kept as written, reads back with no
// diagnostic, and goes back out; on a kind from no library it goes back out too.
TEST(Bpmn, KeepsAttributesNoFactOfTheTypeSays) {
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
  for (const auto& d : back.diagnostics) ADD_FAILURE() << d.message;
  const std::string out = export_bpmn(back.model, {});
  for (const char* expected : {"<bpmn:startEvent id=\"s\" cancelActivity=\"false\"", "loopType=\"Standard\"",
                               "isInterrupting=\"false\"", "isCollection=\"true\"",
                               // A ref the export reads on other types only is the attribute here.
                               "<bpmn:sendTask id=\"st\" messageRef=\"Msg1\"",
                               "<bpmn:task id=\"t\" calledElement=\"Other\""})
    EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;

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
  const std::string out2 = export_bpmn(m, {});
  EXPECT_NE(out2.find("<bpmn:task id=\"t\" isForCompensation=\"true\">"), std::string::npos) << out2;
  // A data association keeps its attributes too.
  EXPECT_NE(out2.find("vendor=\"v\"><bpmn:sourceRef>d</bpmn:sourceRef>"), std::string::npos) << out2;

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
  const std::string out3 = export_bpmn(twice, {});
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
  const std::string out4 = export_bpmn(unchecked, {});
  EXPECT_NE(out4.find("<bpmn:task id=\"t\" implementation=\"B\">"), std::string::npos) << out4;
}

// The sample BPMN documents export each element as its BPMN type with what its facts say, and
// come back from the export as the same kinds and facts.
TEST(Bpmn, TheSampleDocumentsExportAndImportTheirKindsAndFacts) {
  struct Sample {
    const char* file;
    std::vector<std::string_view> expected;
  };
  const Sample samples[] = {
      {"bpmn-01-order-process.draw",
       {"<bpmn:laneSet", "<bpmn:startEvent", "<bpmn:messageEventDefinition", "<bpmn:userTask",
        "<bpmn:exclusiveGateway", " default=\"", "<bpmn:conditionExpression", "order is valid", "<bpmn:sendTask",
        "<bpmn:parallelGateway", "<bpmn:manualTask", "<bpmn:serviceTask", "<bpmn:task ", "<bpmn:boundaryEvent",
        "attachedToRef=", "<bpmn:timerEventDefinition", "<bpmn:endEvent", "<bpmn:dataOutput",
        "<bpmn:dataOutputAssociation"}},
      {"bpmn-02-claim-collaboration.draw",
       {"<bpmn:collaboration", "<bpmn:participant", "<bpmn:messageFlow", "<bpmn:eventBasedGateway",
        "<bpmn:intermediateCatchEvent", "<bpmn:timerEventDefinition", "<bpmn:escalationEventDefinition",
        "<bpmn:businessRuleTask", "<bpmn:dataStoreReference", "<bpmn:dataInputAssociation",
        "<bpmn:textAnnotation", "<bpmn:association", " default=\"", "the policy covers it"}},
  };
  // Each element's and line's kind with its facts, element facts by how many they name.
  auto summary = [](const Model& m) {
    std::vector<std::string> out;
    auto facts_text = [](const Facts& written) {
      std::string s;
      for (const auto& f : written) {
        s += " " + f.name + "=";
        if (f.value_kind == FactValueKind::Element) s += std::to_string(f.values.size());
        else
          for (const auto& v : f.values) s += v + ";";
      }
      return s;
    };
    for (const auto& e : m.elements) out.push_back(e.kind + facts_text(e.facts));
    for (const auto& r : m.relationships)
      out.push_back((r.kind ? *r.kind : std::string("->")) + facts_text(r.facts));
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
    for (const auto& d : r.diagnostics) ADD_FAILURE() << d.message;
    const std::string out = export_bpmn(r.model, fixed_pages(r.model));
    for (std::string_view expected : sample.expected)
      EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
    ImportResult back = import_bpmn(out);
    EXPECT_TRUE(back.report.dropped.empty()) << testing::PrintToString(back.report.dropped.size());
    EXPECT_EQ(summary(back.model), summary(r.model)) << out;
  }
}

TEST(Bpmn, WritesEachAttributeOnceAndEachGlobalTaskOnce) {
  Model m;
  auto add = [&](std::string id, std::string kind, Facts facts = {}, Properties props = {}) {
    Element e;
    e.id = id;
    e.kind = std::move(kind);
    e.facts = std::move(facts);
    e.properties = std::move(props);
    m.elements.set(std::move(id), std::move(e));
  };
  add("t", "bpmn:task", {Fact{"compensation", {"true"}}}, {{"bpmn.isForCompensation", "true"}});
  add("b", "bpmn:boundary", {Fact{"trigger", {"timer"}}, Fact{"interrupting", {"false"}}},
      {{"bpmn.cancelActivity", "false"}});
  // Two call activities call the same global task; a third names an id another element has.
  add("c1", "bpmn:callactivity", {Fact{"calls", {"usertask"}}}, {{"bpmn.calledElement", "gut"}});
  add("c2", "bpmn:callactivity", {Fact{"calls", {"usertask"}}}, {{"bpmn.calledElement", "gut"}});
  add("c3", "bpmn:callactivity", {Fact{"calls", {"manualtask"}}}, {{"bpmn.calledElement", "t"}});
  const std::string out = export_bpmn(m, {});
  auto count = [&](std::string_view what) {
    std::size_t n = 0;
    for (auto at = out.find(what); at != std::string::npos; at = out.find(what, at + 1)) ++n;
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
TEST(Bpmn, WritesAKeptAttributeOnceAndOnlyActivitiesFacts) {
  Model m;
  auto add = [&](std::string id, std::string kind, Facts facts, Properties props, std::string name = "") {
    Element e;
    e.id = id;
    e.name = std::move(name);
    e.kind = std::move(kind);
    e.facts = std::move(facts);
    e.properties = std::move(props);
    m.elements.set(std::move(id), std::move(e));
  };
  add("u", "bpmn:usertask", {}, {{"bpmn.attr.isForCompensation", "true"}});
  add("v", "bpmn:usertask", {Fact{"compensation", {"true"}}}, {{"bpmn.attr.isForCompensation", "false"}});
  add("g", "bpmn:exclusive", {Fact{"compensation", {"true"}}, Fact{"loop", {"standard"}}},
      {{"bpmn.attr.isForCompensation", "true"}, {"bpmn.attr.name", "N"}, {"bpmn.attr.id", "q"}}, "G");
  add("a", "bpmn:adhocsubprocess", {}, {{"bpmn.attr.triggeredByEvent", "true"}});
  Relationship r;
  r.id = "f";
  r.source.element = "g";
  r.target.element = "u";
  r.properties.set("bpmn.attr.sourceRef", "zz");
  m.relationships.set("f", std::move(r));
  const std::string out = export_bpmn(m, {});
  for (const char* expected :
       {"<bpmn:userTask id=\"u\">", "<bpmn:userTask id=\"v\" isForCompensation=\"true\">",
        "<bpmn:exclusiveGateway id=\"g\" name=\"G\" isForCompensation=\"true\">",
        "<bpmn:adHocSubProcess id=\"a\" triggeredByEvent=\"true\">", "sourceRef=\"g\" targetRef=\"u\">"})
    EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
  EXPECT_EQ(out.find("LoopCharacteristics"), std::string::npos) << out;
  EXPECT_EQ(out.find("zz"), std::string::npos) << out;
}

// A style block that hides an exclusive gateway's X is read by the export.
TEST(Bpmn, AGatewaysMarkerComesFromItsStyle) {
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
  page.nodes.set("g", Box{0, 0, 50, 50});
  const std::string out = export_bpmn(m, {page});
  EXPECT_NE(out.find("bpmnElement=\"g\" isMarkerVisible=\"false\""), std::string::npos) << out;
}

// An association drawn to a flow is a line on that line: the flow is named, the association
// ends on it, the file reads back with no diagnostic, and the export writes the flow's id as the
// association's end, with an edge to the middle of the flow.
TEST(Bpmn, AnAssociationToAFlowEndsOnTheFlow) {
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
    if (prop_value(rel.properties, "bpmn.id") == std::optional<std::string>("f")) flow = &rel;
    if (rel.source.relationship || rel.target.relationship) on_flow.push_back(&rel);
  }
  ASSERT_TRUE(flow);
  ASSERT_EQ(on_flow.size(), 2u);
  for (const Relationship* a : on_flow) {
    EXPECT_EQ(a->kind, std::optional<std::string>("bpmn:association"));
    EXPECT_EQ(a->source.relationship ? *a->source.relationship : *a->target.relationship, flow->id);
  }
  const std::string printed = dsl::print(r.model);
  SCOPED_TRACE(printed);
  auto back = dsl::parse(printed);
  for (const auto& d : back.diagnostics) ADD_FAILURE() << d.message;
  const std::string out = export_bpmn(back.model, fixed_pages(back.model));
  for (const char* expected : {"<bpmn:association id=\"a1\" sourceRef=\"n1\" targetRef=\"f\" associationDirection=\"One\"",
                               "<bpmn:association id=\"a2\" sourceRef=\"f\" targetRef=\"n2\"",
                               // The edge ends at the middle of the flow's.
                               "<di:waypoint x=\"118\" y=\"18\"/></bpmndi:BPMNEdge>"})
    EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
}

// A process property a data association reads or writes is the process's data: a data object
// read as a property, in its pool, which the diagram's view leaves out. The export writes it back
// as the process's property, and the associations to it.
TEST(Bpmn, ADataAssociationToAProcessPropertyIsALineToIt) {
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
  for (const auto& d : r.report.dropped) ADD_FAILURE() << d.message;
  const Element* orders = nullptr;
  const Element* pool = nullptr;
  for (const auto& e : r.model.elements) {
    if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("orders")) orders = &e;
    if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("pool")) pool = &e;
    EXPECT_NE(prop_value(e.properties, "bpmn.id"), std::optional<std::string>("unused"));
  }
  ASSERT_TRUE(orders && pool);
  EXPECT_EQ(orders->kind, "bpmn:dataobject");
  EXPECT_EQ(orders->name, "Orders");
  EXPECT_EQ(orders->parent, std::optional<ElementId>(pool->id));
  EXPECT_EQ(prop_value(orders->properties, "bpmn.element"), std::optional<std::string>("property"));
  std::size_t lines = 0;
  for (const auto& rel : r.model.relationships)
    if (rel.kind == std::optional<std::string>("bpmn:dataassociation") &&
        (rel.source.element == orders->id || rel.target.element == orders->id))
      ++lines;
  EXPECT_EQ(lines, 2u);
  // The diagram does not draw it.
  ASSERT_EQ(r.model.views.size(), 1u);
  for (const auto& h : r.model.views.begin()->hints)
    if (const auto* pin = std::get_if<PinAtHint>(&h)) {
      EXPECT_NE(pin->element, orders->id);
    }
  const std::string printed = dsl::print(r.model);
  SCOPED_TRACE(printed);
  auto back = dsl::parse(printed);
  for (const auto& d : back.diagnostics) ADD_FAILURE() << d.message;
  const std::string out = export_bpmn(back.model, fixed_pages(back.model));
  for (const char* expected :
       {"<bpmn:process id=\"p\" isExecutable=\"false\"><bpmn:property id=\"orders\" name=\"Orders\"",
        "<bpmn:dataInputAssociation id=\"in\"><bpmn:sourceRef>orders</bpmn:sourceRef>",
        "<bpmn:dataOutputAssociation id=\"out\"><bpmn:targetRef>orders</bpmn:targetRef>"})
    EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
  EXPECT_EQ(out.find("bpmnElement=\"orders\""), std::string::npos) << out;
}

// A choreography activity's participant bands are its drawing, not pools: their shapes order its
// `party` facts (the top band first, the bottom band second, the middle ones after), the initiating
// band names the initiator the activity leaves unsaid, and the export writes the bands back.
TEST(Bpmn, AChoreographysBandsOrderItsParties) {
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
  for (const auto& d : r.report.dropped) ADD_FAILURE() << d.message;
  auto id_of = [&](std::string_view bpmn_id) {
    for (const auto& e : r.model.elements)
      if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>(bpmn_id)) return e.id;
    return ElementId{};
  };
  const Element* ct = r.model.elements.find(id_of("ct"));
  ASSERT_TRUE(ct);
  const Fact* party = find_fact(ct->facts, "party");
  ASSERT_TRUE(party);
  EXPECT_EQ(party->values, (std::vector<std::string>{id_of("seller"), id_of("buyer"), id_of("bank")}));
  const Fact* initiator = find_fact(ct->facts, "initiator");
  ASSERT_TRUE(initiator);
  EXPECT_EQ(initiator->values, std::vector<std::string>{id_of("seller")});
  // The view draws the activity, not a pool for each band.
  ASSERT_EQ(r.model.views.size(), 1u);
  std::size_t pins = 0;
  for (const auto& h : r.model.views.begin()->hints)
    if (std::get_if<PinAtHint>(&h)) ++pins;
  EXPECT_EQ(pins, 1u);
  const std::string out = export_bpmn(r.model, fixed_pages(r.model));
  for (const char* expected :
       {"initiatingParticipantRef=\"seller\"",
        "bpmnElement=\"seller\" choreographyActivityShape=\"ct_di\" participantBandKind=\"top_initiating\"",
        "bpmnElement=\"buyer\" choreographyActivityShape=\"ct_di\" participantBandKind=\"bottom_non_initiating\"",
        "bpmnElement=\"bank\" choreographyActivityShape=\"ct_di\" participantBandKind=\"middle_non_initiating\""})
    EXPECT_NE(out.find(expected), std::string::npos) << expected << "\n" << out;
  // Read back, the bands order the facts the same way.
  ImportResult again = import_bpmn(out);
  const Element* back = nullptr;
  for (const auto& e : again.model.elements)
    if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("ct")) back = &e;
  ASSERT_TRUE(back);
  const Fact* f = find_fact(back->facts, "party");
  ASSERT_TRUE(f);
  EXPECT_EQ(f->values, party->values);
}

// Only an association ends on a flow: a sequence flow that names a flow at an end is reported as
// before, even when an association names that flow too.
TEST(Bpmn, OnlyAnAssociationEndsOnAFlow) {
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
  EXPECT_EQ(r.report.dropped[0].message, "sequenceFlow f2 connects f1 → b, which are not both drawn elements");
  EXPECT_EQ(r.model.relationships.size(), 2u);
}

// A process property keeps its state, and a view that draws it (one laid out, not from the
// diagram) still writes no shape or edge for it.
TEST(Bpmn, AProcessPropertyKeepsItsStateAndIsNeverDrawnInTheExport) {
  const char* xml = R"(<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL">
  <bpmn:process id="p">
    <bpmn:property id="orders" name="Orders"><bpmn:dataState name="open"/></bpmn:property>
    <bpmn:task id="t">
      <bpmn:dataInputAssociation id="in"><bpmn:sourceRef>orders</bpmn:sourceRef></bpmn:dataInputAssociation>
    </bpmn:task>
  </bpmn:process>
</bpmn:definitions>)";
  ImportResult r = import_bpmn(xml);
  for (const auto& d : r.report.dropped) ADD_FAILURE() << d.message;
  BpmnPage page;
  page.view = "process";
  ElementId orders, task;
  for (const auto& e : r.model.elements) {
    if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("orders")) orders = e.id;
    if (prop_value(e.properties, "bpmn.id") == std::optional<std::string>("t")) task = e.id;
  }
  ASSERT_FALSE(orders.empty());
  ASSERT_FALSE(task.empty());
  page.nodes.set(orders, Box{0, 0, 36, 50});
  page.nodes.set(task, Box{100, 0, 100, 80});
  ASSERT_EQ(r.model.relationships.size(), 1u);
  page.edges.set(r.model.relationships.begin()->id, EdgeRoute{{{36, 25}, {100, 40}}, std::nullopt});
  const std::string out = export_bpmn(r.model, {page});
  EXPECT_NE(out.find("<bpmn:property id=\"orders\" name=\"Orders\"><bpmn:dataState name=\"open\"/></bpmn:property>"),
            std::string::npos)
      << out;
  EXPECT_EQ(out.find("bpmnElement=\"orders\""), std::string::npos) << out;
  EXPECT_EQ(out.find("bpmnElement=\"in\""), std::string::npos) << out;
  EXPECT_NE(out.find("bpmnElement=\"t\""), std::string::npos) << out;
}

TEST(Structurizr, ImportsDslWithViewsStylesAndIncludes) {
  StructurizrOptions options;
  options.resolve = [](const std::string& path, const std::optional<std::string>&)
      -> std::optional<std::vector<IncludedFile>> {
    if (path != "people.dsl") return std::nullopt;
    return std::vector<IncludedFile>{{"people.dsl", "user = person \"User\" \"Someone\" \"External\""}};
  };
  const char* dsl = R"(workspace "Shop" {
  !const TECH "Java"
  model {
    !include people.dsl
    shop = softwareSystem "Shop" {
      api = container "API" "Serves" "${TECH}"
      db = container "DB" "" "" "Database"
    }
    user -> api "Uses" /* inline */ "HTTPS"
    api -> db "Reads"
  }
  views {
    container shop "Containers" {
      include *
      autoLayout lr 300 150
    }
    dynamic shop "Flow" {
      user -> api "Request"
      { api -> db "Query" }
    }
    styles {
      element "Database" {
        shape cylinder
        background #ff0000
      }
    }
  }
})";
  ImportResult r = import_structurizr(dsl, options);
  EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
  ASSERT_EQ(r.model.elements.size(), 4u);
  const Element& api = *r.model.elements.find("shop.api");
  EXPECT_EQ(api.classifiers, (std::vector<std::string>{"Java"}));
  const Element& db = *r.model.elements.find("shop.db");
  EXPECT_EQ(db.kind, "database");  // a cylinder is a database
  EXPECT_FALSE(db.shape);
  EXPECT_FALSE(db.style);
  const Style* db_look = own_rule(r.model, "shop.db");  // the look is a style block
  ASSERT_TRUE(db_look);
  EXPECT_EQ(*db_look->find("fill"), "#ff0000");
  EXPECT_EQ(r.model.relationships.size(), 2u);
  const View& containers = *r.model.views.find("Containers");
  EXPECT_EQ(containers.layout.direction, Direction::Right);
  EXPECT_EQ(containers.layout.spacing, std::optional<double>(50));
  const View& flow = *r.model.views.find("Flow");
  EXPECT_EQ(flow.layout.algorithm, "layered");  // drawn as C4 draws it, on the boxes
  ASSERT_TRUE(flow.scenario);
  const auto& flow_steps = r.model.scenarios.find(*flow.scenario)->steps;
  ASSERT_EQ(flow_steps.size(), 2u);
  EXPECT_TRUE(std::holds_alternative<SequenceFrame>(flow_steps[1]));
}

TEST(Structurizr, APipeIsAQueueAndADeploymentNodeIsANode) {
  const char* dsl = R"(workspace {
  model {
    shop = softwareSystem "Shop" {
      bus = container "Events" "" "Kafka" "Queue"
      db = container "Orders" "" "" "Database"
    }
    prod = deploymentEnvironment "Prod" {
      dn = deploymentNode "DB server" "" "" "Database" {
        containerInstance db
      }
    }
  }
  views {
    styles {
      element "Queue" {
        shape pipe
      }
      element "Database" {
        shape cylinder
      }
    }
  }
})";
  ImportResult r = import_structurizr(dsl, {});
  const Element* bus = r.model.elements.find("shop.bus");
  ASSERT_TRUE(bus);
  EXPECT_EQ(bus->kind, "queue");
  EXPECT_FALSE(bus->shape);
  const Element* dn = r.model.elements.find("prod.dn");
  ASSERT_TRUE(dn);
  EXPECT_EQ(dn->kind, "c4:node");  // it hosts the database: not one itself
  EXPECT_FALSE(dn->shape);
  ASSERT_TRUE(own_rule(r.model, "prod.dn"));
  EXPECT_EQ(*own_rule(r.model, "prod.dn")->find("shape"), "cylinder");
  // The instance is drawn as the database it is an instance of, with no look of its own.
  const Element* instance = r.model.elements.find("prod.dn.db");
  ASSERT_TRUE(instance);
  EXPECT_EQ(instance->kind, "c4:instance");
  EXPECT_FALSE(own_rule(r.model, "prod.dn.db"));
}

TEST(Structurizr, AStyledLineIsNamedSoThatItsBlockCanNameIt) {
  const char* dsl = R"(workspace {
  model {
    a = softwareSystem "A"
    b = softwareSystem "B"
    a -> b "Calls" "" "Async"
    a -> b "Reads"
  }
  views {
    styles {
      relationship "Async" {
        dashed true
      }
    }
  }
})";
  ImportResult r = import_structurizr(dsl, {});
  const Relationship* async = r.model.relationships.find("a_b");
  ASSERT_TRUE(async) << dsl::print(r.model);
  EXPECT_FALSE(async->style);
  ASSERT_TRUE(own_rule(r.model, "a_b"));
  EXPECT_EQ(*own_rule(r.model, "a_b")->find("dashed"), "1");
  // The plain line keeps its derived id and has no block.
  EXPECT_EQ(r.model.styles.size(), 1u);
  // The text it writes reads back without errors to the same model.
  auto back = dsl::parse(dsl::print(r.model));
  for (const auto& d : back.diagnostics) EXPECT_NE(d.severity, dsl::Severity::Error) << d.message;
  EXPECT_EQ(dsl::print(back.model), dsl::print(r.model));
}

TEST(Structurizr, ImportsWorkspaceJsonWithPositions) {
  const char* json = R"({"name":"W","model":{"people":[{"id":"1","name":"User","tags":"Element,Person",
    "relationships":[{"id":"3","sourceId":"1","destinationId":"2","description":"Uses"}]}],
    "softwareSystems":[{"id":"2","name":"System","tags":"Element,Software System"}]},
    "views":{"systemLandscapeViews":[{"key":"Landscape","elements":[{"id":"1","x":10,"y":20},{"id":"2","x":500,"y":20}],
    "relationships":[{"id":"3","vertices":[{"x":300,"y":100}]}]}]}})";
  ImportResult r = import_structurizr(json);
  ASSERT_EQ(r.model.elements.size(), 2u);
  const View& v = *r.model.views.find("Landscape");
  EXPECT_EQ(v.layout.algorithm, "fixed");
  ASSERT_EQ(v.hints.size(), 3u);
  EXPECT_EQ(std::get<PinAtHint>(v.hints[0]).width, std::optional<double>(400));
  EXPECT_EQ(std::get<RouteHint>(v.hints[2]).points, (std::vector<Point2>{{300, 100}}));
}

// Each stereotype is a classifier of its own, after the keyword's, and a later declaration of
// an element adds its stereotypes at the end.
// `note "text" as N` holds its text on the line: the lines after it are not its body.
TEST(PlantUml, AFloatingQuotedNoteIsOneLine) {
  ImportResult r = import_plantuml("@startuml\nnote \"x\" as N1\nclass A\n@enduml\n");
  EXPECT_TRUE(r.model.elements.find("N1"));
  EXPECT_TRUE(r.model.elements.find("A"));
}

TEST(PlantUml, EachStereotypeIsAClassifier) {
  ImportResult r = import_plantuml(R"(@startuml
abstract class Order <<entity>> <<JPA>>
Customer --> Order
class Customer <<aggregate>>
@enduml)");
  EXPECT_EQ(r.model.elements.find("Order")->classifiers, (std::vector<std::string>{"abstract", "entity", "JPA"}));
  EXPECT_EQ(r.model.elements.find("Customer")->classifiers, (std::vector<std::string>{"aggregate"}));
}

// UML's keywords with a kind of their own import as that kind, which draws the keyword: a
// declaration after a first use moves the element to it, and a `<<enumeration>>` on a class does
// too.
TEST(PlantUml, APlainLineBetweenClassifierBoxesIsAnAssociation) {
  ImportResult r = import_plantuml(R"(@startuml
class Order
enum Status
class Amount <<dataType>>
signal Paid
stereotype Audited
Order -- Status
Order --> Amount
Order -- Paid
Order -- Audited
@enduml)");
  auto kind_to = [&](const char* target) {
    for (const auto& rel : r.model.relationships)
      if (rel.target.element == target) return rel.kind.value_or("");
    ADD_FAILURE() << "no line to " << target;
    return std::string();
  };
  EXPECT_EQ(kind_to("Status"), "uml:associates");
  EXPECT_EQ(kind_to("Amount"), "uml:associates");
  EXPECT_EQ(kind_to("Paid"), "uml:associates");
  EXPECT_EQ(kind_to("Audited"), "uml:associates");
}

TEST(PlantUml, MembersGoInTheCompartmentsTheKindHas) {
  ImportResult r = import_plantuml(R"(@startuml
object order1 {
  id = 7
}
enum Colour {
  RED
  green()
}
class Dev <<device>> {
  +cpu: int
}
@enduml)");
  auto cell = [&](const char* id) { return r.model.elements.find(id); };
  ASSERT_TRUE(cell("order1") && cell("Colour") && cell("Dev"));
  EXPECT_EQ(lines_in(*cell("order1"), "slot"), (std::vector<std::string>{"id = 7"}));
  EXPECT_EQ(lines_in(*cell("Colour"), "literal"), (std::vector<std::string>{"RED"}));
  EXPECT_EQ(lines_in(*cell("Colour"), "method"), (std::vector<std::string>{"green()"}));
  // A «device» has no compartments: its members are dropped, with a note, not written as lines
  // the document could not read.
  EXPECT_TRUE(cell("Dev")->compartments.empty());
  ASSERT_EQ(r.report.dropped.size(), 1u);
  EXPECT_NE(r.report.dropped[0].message.find("a uml:device has no compartment for them"), std::string::npos);
  EXPECT_TRUE(dsl::parse(dsl::print(r.model)).diagnostics.empty()) << dsl::print(r.model);
}

TEST(PlantUml, KeywordsWithAKindOfTheirOwnImportAsThatKind) {
  ImportResult r = import_plantuml(R"(@startuml
class Order
Order --> Colour
enum Colour {
  RED
}
stereotype Audited
class Status <<dataType>> <<JPA>>
Order ..> Status : <<include>>
Order ..> Colour : uses
@enduml)");
  auto kind = [&](const char* id) {
    const Element* e = r.model.elements.find(id);
    EXPECT_TRUE(e) << id;
    return e ? e->kind : std::string();
  };
  EXPECT_EQ(kind("Colour"), "uml:enumeration");
  EXPECT_EQ(kind("Audited"), "uml:stereotype");
  EXPECT_EQ(kind("Status"), "uml:datatype");
  const Element* status = r.model.elements.find("Status");
  ASSERT_NE(status, nullptr);
  EXPECT_EQ(status->classifiers, (std::vector<std::string>{"JPA"}));
  std::vector<std::string> lines;
  for (const auto& rel : r.model.relationships) lines.push_back(rel.kind.value_or("") + " " + rel.label.value_or(""));
  EXPECT_NE(std::find(lines.begin(), lines.end(), "uml:includes "), lines.end()) << ::testing::PrintToString(lines);
  EXPECT_NE(std::find(lines.begin(), lines.end(), "uml:depends uses"), lines.end()) << ::testing::PrintToString(lines);
  const std::string text = dsl::print(r.model);
  EXPECT_TRUE(test::warnings(dsl::parse(text)).empty()) << text;
}

// Every keyword the uml library draws, on a class or on a dashed arrow, imports as its kind, and
// such an import prints as text the lowering has nothing to say about. (A class with two kinds'
// keywords keeps the second as a classifier, which the lowering points out.)
TEST(PlantUml, EveryUmlKeywordImportsAsItsKind) {
  const Json* uml = library::builtin_bundle("uml");
  ASSERT_NE(uml, nullptr);
  const Json* kinds = uml->get("kinds");
  ASSERT_NE(kinds, nullptr);
  for (const auto& [id, kind] : kinds->as_object()) {
    const Json* keyword = kind.get("stereotype");
    if (!keyword || !library::is_uml_keyword_kind(id)) continue;
    for (const std::string prefix : {"class", "abstract class", "interface"}) {
      ImportResult r = import_plantuml("@startuml\n" + prefix + " X <<JPA>> <<" + keyword->as_string() + ">>\n@enduml");
      const Element* x = r.model.elements.find("X");
      ASSERT_NE(x, nullptr) << id;
      EXPECT_EQ(x->kind, "uml:" + id) << prefix << " " << keyword->as_string();
      const std::string text = dsl::print(r.model);
      const auto warnings = test::warnings(dsl::parse(text));
      EXPECT_TRUE(warnings.empty()) << text << ::testing::PrintToString(warnings);
    }
  }
  // The class keyword's own word stays a classifier; English plurals map too.
  ImportResult abstract = import_plantuml("@startuml\nabstract class M <<dataType>>\nA ..> M : <<applies>>\n@enduml");
  const Element* m = abstract.model.elements.find("M");
  ASSERT_NE(m, nullptr);
  EXPECT_EQ(m->kind, "uml:datatype");
  EXPECT_EQ(m->classifiers, (std::vector<std::string>{"abstract"}));
  ASSERT_EQ(abstract.model.relationships.size(), 1u);
  EXPECT_EQ(abstract.model.relationships.begin()->kind.value_or(""), "uml:applies");
  // A keyword that repeats the declaration's own is left out.
  ImportResult own = import_plantuml("@startuml\nenum Colour <<enumeration>>\n@enduml");
  ASSERT_NE(own.model.elements.find("Colour"), nullptr);
  EXPECT_TRUE(own.model.elements.find("Colour")->classifiers.empty());
  for (const auto& id : library::builtin_relationship_kind_ids("uml")) {
    const std::string_view keyword = library::uml_line_keyword(id);
    if (keyword.empty()) continue;
    for (const std::string& label : {"<<" + std::string(keyword) + ">>", "<< " + std::string(keyword) + " >>",
                                     "<<" + std::string(keyword) + "s>>",
                                     "<<" + js::to_upper(keyword) + "S>>"}) {
      ImportResult r = import_plantuml("@startuml\nclass A\nclass B\nA ..> B : " + label + "\n@enduml");
      ASSERT_EQ(r.model.relationships.size(), 1u) << label;
      EXPECT_EQ(r.model.relationships.begin()->kind.value_or(""), "uml:" + id) << label;
      EXPECT_FALSE(r.model.relationships.begin()->label) << label;
    }
  }
}

TEST(PlantUml, PortsInAComponentArePortsOfIt) {
  ImportResult r = import_plantuml(R"(@startuml
component API {
  port http
  portin admin
}
component Client
Client --> http
Client --> admin
@enduml)");
  const Element* http = r.model.elements.find("API.http");
  ASSERT_NE(http, nullptr);
  EXPECT_EQ(http->kind, "port");
  EXPECT_EQ(http->parent, std::optional<ElementId>("API"));
  const Element* admin = r.model.elements.find("API.admin");
  ASSERT_NE(admin, nullptr);
  EXPECT_EQ(admin->kind, "port");
  std::vector<std::string> ends;
  for (const auto& rel : r.model.relationships) ends.push_back(rel.source.element + " -> " + rel.target.element);
  EXPECT_EQ(ends, (std::vector<std::string>{"Client -> API.http", "Client -> API.admin"}));
  // What it writes reads back without errors.
  for (const auto& d : dsl::parse(dsl::print(r.model)).diagnostics) EXPECT_NE(d.severity, dsl::Severity::Error) << d.message;
}

TEST(PlantUml, ClassDiagramWithPreprocessor) {
  const char* src = R"(@startuml
!define ENTITY(name) class name <<entity>>
!$prefix = "Shop"
ENTITY(Order)
class Customer {
  +name: String
  +orders(): List
}
Customer "1" --> "*" Order : $prefix places
@enduml)";
  ImportResult r = import_plantuml(src);
  EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
  ASSERT_EQ(r.model.elements.size(), 2u);
  const Element& order = *r.model.elements.find("Order");
  EXPECT_EQ(order.classifiers, (std::vector<std::string>{"entity"}));
  const Element& customer = *r.model.elements.find("Customer");
  EXPECT_EQ(customer.compartments, (std::vector<Compartment>{{"attribute", {"+name: String"}},
                                                             {"method", {"+orders(): List"}}}));
  EXPECT_FALSE(customer.properties.find("uml.methods"));
  ASSERT_EQ(r.model.relationships.size(), 1u);
  const Relationship& rel = *r.model.relationships.begin();
  EXPECT_EQ(rel.label, std::optional<std::string>("Shop places"));
  EXPECT_EQ(rel.source_end.multiplicity, std::optional<std::string>("1"));
  EXPECT_EQ(rel.target_end.multiplicity, std::optional<std::string>("*"));
  EXPECT_TRUE(rel.properties.empty());
}

TEST(PlantUml, SequenceWithFrames) {
  const char* src = R"(@startuml
actor User
participant "Web App" as web
User -> web ++ : login
alt ok
  web --> User : token
else failed
  web --> User : error
end
return done
@enduml)";
  ImportResult r = import_plantuml(src);
  const View& v = *r.model.views.begin();
  EXPECT_EQ(v.layout.algorithm, "sequence");
  ASSERT_TRUE(v.scenario);
  const auto& steps = r.model.scenarios.find(*v.scenario)->steps;
  ASSERT_GE(steps.size(), 3u);
  const auto& frame = std::get<SequenceFrame>(steps[2]);
  EXPECT_EQ(frame.frame, FrameKind::Alt);
  ASSERT_EQ(frame.sections.size(), 2u);
  EXPECT_EQ(frame.sections[1].label, std::optional<std::string>("failed"));
  EXPECT_EQ(r.model.elements.find("web")->name, "Web App");
}

TEST(PlantUml, C4WithDirectionsAndIncludes) {
  const char* src = R"(@startuml
!include <C4/C4_Container>
Person(user, "User")
System_Boundary(s, "Shop") {
  Container(api, "API", "Go")
}
Rel_R(user, api, "Uses")
@enduml)";
  ImportResult r = import_plantuml(src);
  EXPECT_TRUE(r.report.dropped.empty());
  EXPECT_EQ(r.model.elements.find("s.api")->classifiers, (std::vector<std::string>{"Go"}));
  const View& v = *r.model.views.begin();
  ASSERT_EQ(v.hints.size(), 1u);
  EXPECT_EQ(std::get<PinHint>(v.hints[0]).placement, Placement::RightOf);
}

TEST(PlantUml, C4DatabasesAndQueuesAreTheirKinds) {
  const char* src = R"(@startuml
!include <C4/C4_Container>
System_Boundary(s, "Shop") {
  ContainerDb(db, "Orders", "Postgres")
  ContainerQueue(bus, "Events", "Kafka")
}
SystemDb(ledger, "Ledger")
SystemQueue_Ext(feed, "Partner feed")
ContainerDb_Ext(crm, "CRM")
Container_Boundary(c, "Orders") {
  ComponentDb(cache, "Cache")
  ComponentQueue(jobs, "Jobs")
}
@enduml)";
  ImportResult r = import_plantuml(src);
  EXPECT_TRUE(r.report.dropped.empty());
  for (const auto& [id, kind] : {std::pair{"s.db", "database"}, {"s.bus", "queue"}, {"ledger", "database"},
                                 {"feed", "queue"}, {"crm", "database"}, {"c.cache", "database"},
                                 {"c.jobs", "queue"}}) {
    const Element* e = r.model.elements.find(id);
    ASSERT_TRUE(e) << id;
    EXPECT_EQ(e->kind, kind) << id;
    EXPECT_FALSE(e->shape) << id;
  }
  for (const char* id : {"feed", "crm"}) {
    const auto& tags = r.model.elements.find(id)->tags;
    EXPECT_NE(std::find(tags.begin(), tags.end(), "external"), tags.end()) << id;
  }
}

TEST(PlantUml, AQueueKeywordIsAQueue) {
  ImportResult component = import_plantuml("@startuml\nqueue \"Jobs\" as jobs\ndatabase \"DB\" as db\n@enduml");
  const Element* jobs = component.model.elements.find("jobs");
  ASSERT_TRUE(jobs);
  EXPECT_EQ(jobs->kind, "queue");
  EXPECT_FALSE(jobs->shape);
  EXPECT_EQ(component.model.elements.find("db")->kind, "database");
  // Two participants outweigh the one component-diagram keyword, so this is a sequence diagram.
  ImportResult sequence =
      import_plantuml("@startuml\nparticipant A\nparticipant B\nqueue Q\nA -> Q : push\n@enduml");
  EXPECT_TRUE(sequence.report.dropped.empty());
  ASSERT_EQ(sequence.model.scenarios.size(), 1u);
  const Element* q = sequence.model.elements.find("Q");
  ASSERT_TRUE(q);
  EXPECT_EQ(q->kind, "queue");
  EXPECT_FALSE(q->shape);
}

TEST(Codec, HashesAndGzip) {
  auto hex = [](const std::string& raw) {
    std::string out;
    for (unsigned char c : raw) {
      out.push_back("0123456789abcdef"[c >> 4]);
      out.push_back("0123456789abcdef"[c & 15]);
    }
    return out;
  };
  EXPECT_EQ(hex(sha256("")), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  EXPECT_EQ(hex(sha256("abc")), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  EXPECT_EQ(base64_encode("hello"), "aGVsbG8=");
  EXPECT_EQ(base64_encode("hi!"), "aGkh");
  EXPECT_EQ(crc32("123456789"), 0xCBF43926u);
  std::string text(5000, 'x');
  EXPECT_EQ(dd::test::ok(gunzip(gzip(text))), text);
}

TEST(DrawioStencil, ConvertsShapesAndSkipsTheRest) {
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

TEST(ModelBuilder, AParticipantIsNotNamedAfterAMessageEnd) {
  EXPECT_EQ(to_identifier("lost"), "lost_");
  EXPECT_EQ(to_identifier("found"), "found_");
  EXPECT_EQ(to_identifier("new"), "new_");
  EXPECT_EQ(to_identifier("in"), "in_");
}

// An importer lists a scenario view's lifelines in `include`, in the order it read them; the view
// gets `include` only for an element no step names, and `order` only where the steps would put
// the lifelines in another order.
TEST(ModelBuilder, AScenarioViewsLifelinesBecomeAnOrderAndAnIncludeOnlyWhereNeeded) {
  auto view_of = [](std::vector<std::string> include, const std::string& algorithm = "sequence") {
    ModelBuilder b;
    ElementInit plain;
    plain.kind = "component";
    for (const char* id : {"a", "b", "y", "z"}) b.add_element(id, plain);
    ViewInit init;
    init.algorithm = algorithm;
    init.include = std::move(include);
    init.sequence = std::vector<SequenceItem>{SequenceMessage{"a", "b", std::string("hi")}};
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
  View same = view_of({"a", "b"});
  EXPECT_TRUE(same.include.empty());
  EXPECT_TRUE(same.hints.empty());
  // In another: an order.
  View other = view_of({"b", "a"});
  EXPECT_TRUE(other.include.empty());
  EXPECT_EQ(other.hints, (Hints{OrderHint{{"b", "a"}}}));
  // An element no step names keeps the list, with the participants it left out after it.
  View extra = view_of({"z", "a"});
  EXPECT_EQ(extra.include, (Ids{"z", "a", "b"}));
  EXPECT_EQ(extra.hints, (Hints{OrderHint{{"z", "a", "b"}}}));
  // Elements no step names are drawn in the model's order without an `order`.
  View model_order = view_of({"a", "b", "y", "z"});
  EXPECT_EQ(model_order.include, (Ids{"a", "b", "y", "z"}));
  EXPECT_TRUE(model_order.hints.empty());
  View reversed = view_of({"a", "b", "z", "y"});
  EXPECT_EQ(reversed.hints, (Hints{OrderHint{{"a", "b", "z", "y"}}}));
  // So does a wildcard, which picks more than the participants.
  View wild = view_of({"*", "b"});
  EXPECT_EQ(wild.include, (Ids{"*", "b", "a"}));
  EXPECT_EQ(wild.hints, (Hints{OrderHint{{"b", "a"}}}));
  // On the boxes `order` is the layered layout's, so none is written.
  View boxes = view_of({"b", "a"}, "layered");
  EXPECT_TRUE(boxes.include.empty());
  EXPECT_TRUE(boxes.hints.empty());
}

TEST(ModelBuilder, AnElementTakesAnotherNameThanAStyledLines) {
  ModelBuilder b;
  ElementInit plain;
  plain.kind = "process";
  b.add_element("a", plain);
  b.add_element("b", plain);
  RelationshipInit init;
  init.style = Style{{"dashed", "1"}};
  auto rid = b.add_relationship("a", "b", init);
  ASSERT_TRUE(rid);
  ElementInit later = plain;
  later.style = Style{{"fill", "#fff"}};
  b.add_element(*rid, later);
  ImportResult r = b.result();
  SCOPED_TRACE(dsl::print(r.model));
  auto back = dsl::parse(dsl::print(r.model));
  for (const auto& d : back.diagnostics) EXPECT_EQ(d.severity, dsl::Severity::Warning) << d.message;
  EXPECT_EQ(dsl::print(back.model), dsl::print(r.model));
  // The line keeps its name and its block; the element takes another, with its own.
  ASSERT_TRUE(own_rule(r.model, *rid));
  EXPECT_TRUE(own_rule(r.model, *rid)->find("dashed"));
  EXPECT_TRUE(r.model.relationships.contains(*rid));
  ASSERT_TRUE(own_rule(r.model, *rid + "2"));
  EXPECT_TRUE(own_rule(r.model, *rid + "2")->find("fill"));
  EXPECT_TRUE(r.model.elements.contains(*rid + "2"));
}

namespace {

/// A draw.io page of `cells` (mxCell elements) on the default layer.
std::string drawio_page(const std::string& cells) {
  return R"(<mxfile><diagram name="Main"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>)" +
         cells + "</root></mxGraphModel></diagram></mxfile>";
}

/// A vertex cell, `style` as draw.io writes it.
std::string vertex(const std::string& id, const std::string& value, const std::string& style, double x,
                   double y, double w, double h, const std::string& parent = "1") {
  return "<mxCell id=\"" + id + "\" value=\"" + value + "\" style=\"" + style + "\" vertex=\"1\" parent=\"" +
         parent + "\"><mxGeometry x=\"" + std::to_string(x) + "\" y=\"" + std::to_string(y) + "\" width=\"" +
         std::to_string(w) + "\" height=\"" + std::to_string(h) + "\" as=\"geometry\"/></mxCell>";
}

std::string edge(const std::string& id, const std::string& value, const std::string& style,
                 const std::string& source, const std::string& target) {
  return "<mxCell id=\"" + id + "\" value=\"" + value + "\" style=\"" + style + "\" edge=\"1\" parent=\"1\" source=\"" +
         source + "\" target=\"" + target + "\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>";
}

/// draw.io's class box, with its header's fontStyle (1 bold, 2 italic, 4 underlined).
std::string class_box(int font_style = 1) {
  return "swimlane;fontStyle=" + std::to_string(font_style) +
         ";align=center;verticalAlign=top;childLayout=stackLayout;horizontal=1;startSize=26;"
         "horizontalStack=0;resizeParent=1;resizeParentMax=0;resizeLast=0;collapsible=1;marginBottom=0;";
}
const std::string kClassBox = class_box();
const char* const kClassRow =
    "text;strokeColor=none;fillColor=none;align=left;verticalAlign=top;spacingLeft=4;spacingRight=4;";
const char* const kClassDivider = "line;strokeWidth=1;fillColor=none;align=left;verticalAlign=middle;";

/// The relationship drawn by the draw.io cell `id`.
const Relationship* line(const Model& m, const std::string& id) {
  for (const auto& r : m.relationships)
    if (const std::string* p = r.properties.find("drawio.id"); p && *p == id) return &r;
  return nullptr;
}

/// Every uml kind the import wrote is one the uml library has.
void expect_uml_library_kinds(const Model& m) {
  const auto& kinds = library::builtin_kind_ids("uml");
  const auto& lines = library::builtin_relationship_kind_ids("uml");
  for (const auto& e : m.elements) {
    if (e.kind.starts_with("uml:")) {
      EXPECT_TRUE(kinds.count(e.kind.substr(4))) << e.kind;
    }
  }
  for (const auto& r : m.relationships) {
    if (r.kind && r.kind->starts_with("uml:")) {
      EXPECT_TRUE(lines.count(r.kind->substr(4))) << *r.kind;
    }
  }
}

/// The element drawn by the draw.io cell `id`.
const Element* cell(const Model& m, const std::string& id) {
  for (const auto& e : m.elements)
    if (const std::string* p = e.properties.find("drawio.id"); p && *p == id) return &e;
  return nullptr;
}

}  // namespace

TEST(DrawioUml, ReadsAClassBoxAsAClassWithMembers) {
  const std::string xml = drawio_page(
      vertex("c", "Order", kClassBox, 0, 0, 160, 120) +
      vertex("c1", "- id: UUID", kClassRow, 0, 26, 160, 26, "c") +
      vertex("c2", "- placed: Date", kClassRow, 0, 52, 160, 26, "c") +
      vertex("c3", "", kClassDivider, 0, 78, 160, 8, "c") + vertex("c4", "+ place(): void", kClassRow, 0, 86, 160, 26, "c") +
      vertex("i", "«interface»&#xa;Gateway", kClassBox, 300, 0, 160, 60) +
      vertex("i1", "+ charge(): bool", kClassRow, 0, 26, 160, 26, "i") +
      vertex("a", "Shape", class_box(3), 0, 200, 160, 60) + vertex("a1", "+ area(): double", kClassRow, 0, 26, 160, 26, "a") +
      vertex("o", "order1 : Order", class_box(4), 300, 200, 160, 60) + vertex("o1", "id = 7", kClassRow, 0, 26, 160, 26, "o"));
  ImportResult r = import_drawio(xml);
  ASSERT_EQ(r.model.elements.size(), 4u);  // the rows are members, not elements
  const Element* order = cell(r.model, "c");
  ASSERT_NE(order, nullptr);
  EXPECT_EQ(order->kind, "uml:class");
  EXPECT_EQ(order->name, "Order");
  EXPECT_EQ(lines_in(*order, "attribute"), (std::vector<std::string>{"- id: UUID", "- placed: Date"}));
  EXPECT_EQ(lines_in(*order, "method"), (std::vector<std::string>{"+ place(): void"}));
  EXPECT_FALSE(order->shape);  // the kind draws it

  const Element* gateway = cell(r.model, "i");
  ASSERT_NE(gateway, nullptr);
  EXPECT_EQ(gateway->kind, "uml:class");  // as PlantUML writes `class Gateway <<interface>>`
  EXPECT_EQ(gateway->name, "Gateway");
  EXPECT_EQ(gateway->classifiers, (std::vector<std::string>{"interface"}));
  EXPECT_FALSE(gateway->shape);
  EXPECT_EQ(lines_in(*gateway, "method"), (std::vector<std::string>{"+ charge(): bool"}));  // no divider: '(' is a method

  EXPECT_EQ(cell(r.model, "a")->classifiers, (std::vector<std::string>{"abstract"}));  // an italic header
  EXPECT_EQ(cell(r.model, "o")->kind, "uml:object");
  ASSERT_FALSE(r.report.notes.empty());
  EXPECT_NE(std::find(r.report.notes.begin(), r.report.notes.end(),
                      "4 shapes and 0 lines on UML pages were read as kinds of the uml library"),
            r.report.notes.end());
}

TEST(DrawioUml, LeavesListsPoolsAndKanbanColumnsAsTheyWere) {
  // draw.io's List shape and a vertical pool have a class box's style; their items are no members.
  const std::string xml = drawio_page(
      vertex("l", "To do", kClassBox, 0, 0, 160, 80) + vertex("l1", "Write tests", kClassRow, 0, 26, 160, 26, "l") +
      vertex("l2", "Ship it", kClassRow, 0, 52, 160, 26, "l") +
      vertex("m", "Hall", kClassBox, 200, 0, 160, 120) + vertex("m1", "Area: 3x3m", kClassRow, 0, 26, 160, 26, "m") +
      vertex("m2", "", kClassDivider, 0, 52, 160, 8, "m") + vertex("m3", "Topics (4)", kClassRow, 0, 60, 160, 26, "m") +
      vertex("t", "Team", kClassBox, 400, 0, 160, 80) + vertex("t1", "- Owner: Alice", kClassRow, 0, 26, 160, 26, "t") +
      vertex("t2", "- Due: Friday", kClassRow, 0, 52, 160, 26, "t") +
      vertex("n", "Total: 5", "rounded=0;fontStyle=4;", 600, 0, 80, 40) + vertex("c", "Remember", "shape=note;", 700, 0, 80, 40) +
      vertex("p", "Pool", "swimlane;horizontal=0;childLayout=stackLayout;", 0, 200, 400, 120) +
      vertex("s", "Step", "rounded=1;whiteSpace=wrap;", 40, 20, 120, 40, "p") +
      vertex("d", "", "rhombus;", 200, 20, 40, 40, "p") + vertex("k", "", "shape=component;", 500, 0, 80, 60) +
      edge("e", "", "endArrow=block;endFill=0;", "s", "d"));
  ImportResult r = import_drawio(xml);
  for (const auto& e : r.model.elements) EXPECT_FALSE(e.kind.starts_with("uml:")) << e.id << " " << e.kind;
  EXPECT_NE(cell(r.model, "l1"), nullptr);  // the list's items stay elements
  EXPECT_TRUE(lines_in(*cell(r.model, "l"), "attribute").empty());
  EXPECT_NE(cell(r.model, "m1"), nullptr);  // `name: value` and a divider alone make no class here
  EXPECT_NE(cell(r.model, "t1"), nullptr);  // nor do bullets
  EXPECT_FALSE(line(r.model, "e")->kind);
  EXPECT_FALSE(r.model.libraries);
}

TEST(DrawioUml, NamesTheUmlKindOfDrawioShapes) {
  const std::string xml = drawio_page(
      vertex("s", "", "ellipse;fillColor=strokeColor;", 0, 0, 30, 30) +
      vertex("st", "Idle", "shape=umlState;rounded=1;whiteSpace=wrap;", 100, 0, 120, 40) +
      vertex("h", "H", "ellipse;", 300, 0, 30, 30) + vertex("f", "", "ellipse;shape=endState;fillColor=strokeColor;", 400, 0, 30, 30) +
      vertex("d", "", "rhombus;", 500, 0, 30, 30) + vertex("p", "Pkg", "shape=folder;tabWidth=60;tabHeight=14;", 0, 200, 120, 80) +
      vertex("n", "Note", "shape=note2;size=12;", 200, 200, 120, 40) +
      vertex("z", "", "rounded=0;fillColor=#000000;", 400, 200, 0, 0) +
      vertex("x", "Big: x", "rounded=0;fontStyle=1e300;", 500, 200, 80, 40) +
      vertex("y", "Odd: y", "rounded=0;fontStyle=nan;", 600, 200, 80, 40) +
      vertex("u", "«unclosed", "shape=note2;", 700, 200, 80, 40) +
      edge("e1", "", "endArrow=open;endFill=0;", "s", "st") + edge("e2", "", "endArrow=open;endFill=0;", "st", "d") +
      edge("e3", "", "endArrow=open;endFill=0;", "d", "f"));
  ImportResult r = import_drawio(xml);
  EXPECT_EQ(cell(r.model, "s")->kind, "uml:initial");
  EXPECT_EQ(cell(r.model, "s")->id, "initial");  // named by its kind, not draw.io's `ellipse`
  EXPECT_EQ(cell(r.model, "st")->kind, "uml:state");
  EXPECT_EQ(cell(r.model, "h")->kind, "uml:shallowhistory");
  EXPECT_EQ(cell(r.model, "f")->kind, "uml:final");
  EXPECT_EQ(cell(r.model, "d")->kind, "uml:decision");
  const Element* package = cell(r.model, "p");
  EXPECT_EQ(package->kind, "uml:package");
  EXPECT_EQ(package->shape, std::optional<std::string>("folder"));  // draw.io's look stays
  EXPECT_EQ(cell(r.model, "n")->kind, "uml:comment");
  EXPECT_EQ(cell(r.model, "n")->shape, std::optional<std::string>("note"));
  EXPECT_FALSE(cell(r.model, "z")->kind.starts_with("uml:"));  // no size: no bar
  EXPECT_FALSE(cell(r.model, "x")->kind.starts_with("uml:"));  // fontStyle past int: no underline
  EXPECT_FALSE(cell(r.model, "y")->kind.starts_with("uml:"));
  const Element* unclosed = cell(r.model, "u");
  EXPECT_EQ(unclosed->name, "«unclosed");
  EXPECT_TRUE(unclosed->classifiers.empty());
  EXPECT_EQ(line(r.model, "e1")->kind, std::optional<std::string>("uml:transition"));
  expect_uml_library_kinds(r.model);
}

TEST(DrawioUml, LeavesAPageWithoutUmlAsItWas) {
  const std::string xml = drawio_page(vertex("a", "", "ellipse;", 0, 0, 30, 30) + vertex("b", "Go?", "rhombus;", 100, 0, 60, 60) +
                                      vertex("c", "«JDBC»", "rounded=0;", 200, 0, 60, 60) +
                                      edge("e", "", "endArrow=block;endFill=0;", "a", "b"));
  ImportResult r = import_drawio(xml);
  for (const auto& e : r.model.elements) EXPECT_FALSE(e.kind.starts_with("uml:")) << e.kind;
  EXPECT_FALSE(line(r.model, "e")->kind);
  EXPECT_FALSE(r.model.libraries);
}

TEST(DrawioUml, CountsOnlyTheLinesOfUmlPagesInItsNote) {
  const std::string plain = drawio_page(vertex("a", "A", "rounded=0;", 0, 0, 60, 40) + vertex("b", "B", "rounded=0;", 200, 0, 60, 40) +
                                        edge("e", "«friend» owns", "endArrow=none;startArrow=diamondThin;startFill=1;", "a", "b"));
  ImportResult r = import_drawio(plain);
  for (const auto& n : r.report.notes) EXPECT_EQ(n.find("on UML pages"), std::string::npos) << n;
  const Relationship* kept = line(r.model, "e");  // off a UML page, a «keyword» stays label text
  ASSERT_NE(kept, nullptr);
  EXPECT_TRUE(kept->classifiers.empty());
  EXPECT_EQ(kept->label, std::optional<std::string>("«friend» owns"));
  const std::string uml = drawio_page(vertex("x", "Base", kClassBox, 0, 0, 120, 60) + vertex("x1", "+ id: int", kClassRow, 0, 26, 120, 26, "x") +
                                      vertex("z", "Api", kClassBox, 300, 0, 120, 60) + vertex("z1", "+ go()", kClassRow, 0, 26, 120, 26, "z") +
                                      edge("own", "«friend» owns", "endArrow=none;startArrow=diamondThin;startFill=1;", "x", "z"));
  r = import_drawio(uml);
  const Relationship* own = line(r.model, "own");
  ASSERT_NE(own, nullptr);
  EXPECT_EQ(own->kind, std::optional<std::string>("uml:associates"));
  EXPECT_EQ(own->classifiers, (std::vector<std::string>{"friend"}));
  EXPECT_EQ(own->label, std::optional<std::string>("owns"));
}

TEST(DrawioUml, AttachesAClassToALineFromItsRow) {
  const std::string xml = drawio_page(
      vertex("s", "Student", kClassBox, 0, 0, 120, 60) + vertex("s1", "+ id: int", kClassRow, 0, 26, 120, 26, "s") +
      vertex("c", "Course", kClassBox, 300, 0, 120, 60) + vertex("c1", "+ code: String", kClassRow, 0, 26, 120, 26, "c") +
      vertex("en", "Enrolment", kClassBox, 150, 150, 120, 60) +
      vertex("en1", "+ grade: int", kClassRow, 0, 26, 120, 26, "en") +
      vertex("au", "Audit", kClassBox, 300, 150, 120, 60) + vertex("au1", "+ log()", kClassRow, 0, 26, 120, 26, "au") +
      edge("link", "", "endArrow=none;dashed=1;html=1;", "en1", "e") +
      edge("dl", "", "endArrow=open;endFill=0;dashed=1;", "au", "e") +
      edge("e", "", "endArrow=none;startArrow=diamondThin;startFill=0;", "s", "c"));
  ImportResult r = import_drawio(xml);
  for (const auto& d : r.report.dropped) ADD_FAILURE() << d.message;
  const Relationship* e = line(r.model, "e");
  ASSERT_NE(e, nullptr);
  EXPECT_EQ(e->kind, std::optional<std::string>("uml:associates"));
  // Drawn from a row, the link still puts the class on the line: an association class.
  EXPECT_EQ(cell(r.model, "en")->on_relationship, std::optional<std::string>(e->id));
  // A line on the line has a kind from its own drawing; its line end names no element kind.
  const Relationship* dl = line(r.model, "dl");
  ASSERT_NE(dl, nullptr);
  EXPECT_EQ(dl->target.relationship, std::optional<std::string>(e->id));
  EXPECT_EQ(dl->kind, std::optional<std::string>("uml:depends"));
}

TEST(DrawioUml, NamesTheUmlKindOfALineFromItsEndsAndKeyword) {
  const std::string xml = drawio_page(
      vertex("a", "Actor", "shape=umlActor;verticalLabelPosition=bottom;", 0, 0, 30, 60) +
      vertex("u", "Buy", "ellipse;whiteSpace=wrap;", 200, 0, 120, 60) +
      vertex("v", "Pay", "ellipse;whiteSpace=wrap;", 400, 0, 120, 60) +
      vertex("x", "Base", kClassBox, 0, 200, 120, 60) + vertex("x1", "+ id: int", kClassRow, 0, 26, 120, 26, "x") +
      vertex("y", "Sub", kClassBox, 200, 200, 120, 60) + vertex("y1", "+ id: int", kClassRow, 0, 26, 120, 26, "y") +
      vertex("z", "Api", kClassBox, 400, 200, 120, 60) + vertex("z1", "+ go()", kClassRow, 0, 26, 120, 26, "z") +
      edge("inc", "«include»", "endArrow=open;endFill=0;dashed=1;", "u", "v") +
      edge("ext", "&lt;&lt;extend&gt;&gt; when paid", "endArrow=open;endFill=0;dashed=1;", "v", "u") +
      edge("gen", "", "endArrow=block;endFill=0;", "y", "x") + edge("rea", "", "endArrow=block;endFill=0;dashed=1;", "y", "z") +
      edge("own", "", "endArrow=none;startArrow=diamondThin;startFill=1;", "x", "z") +
      edge("dep", "«create»", "endArrow=open;endFill=0;dashed=1;", "x", "y") +
      edge("acc", "«access»", "endArrow=open;endFill=0;dashed=1;", "y", "z") +
      "<mxCell id=\"row\" style=\"endArrow=block;endFill=0;exitX=1;exitY=0.5;\" edge=\"1\" parent=\"1\" source=\"z1\" "
      "target=\"x\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>");
  ImportResult r = import_drawio(xml);
  EXPECT_EQ(cell(r.model, "a")->kind, "uml:actor");
  EXPECT_EQ(cell(r.model, "u")->kind, "uml:usecase");
  const Relationship* inc = line(r.model, "inc");
  EXPECT_EQ(inc->kind, std::optional<std::string>("uml:includes"));
  EXPECT_TRUE(inc->classifiers.empty());  // the kind draws «include»
  EXPECT_FALSE(inc->label);
  EXPECT_FALSE(inc->style && inc->style->find("labelAt"));
  const Relationship* ext = line(r.model, "ext");
  EXPECT_EQ(ext->kind, std::optional<std::string>("uml:extends"));
  EXPECT_EQ(ext->label, std::optional<std::string>("when paid"));
  EXPECT_EQ(line(r.model, "gen")->kind, std::optional<std::string>("uml:inherits"));
  EXPECT_EQ(line(r.model, "rea")->kind, std::optional<std::string>("uml:realizes"));
  const Relationship* own = line(r.model, "own");  // an association: its diamond is its end's
  ASSERT_NE(own, nullptr);
  EXPECT_FALSE(own->bidirectional);
  EXPECT_FALSE(own->style && own->style->find("startArrow"));
  EXPECT_EQ(own->kind, std::optional<std::string>("uml:associates"));
  EXPECT_EQ(own->source_end.aggregation, Aggregation::Composite);
  const Relationship* dep = line(r.model, "dep");
  EXPECT_EQ(dep->kind, std::optional<std::string>("uml:depends"));
  EXPECT_EQ(dep->classifiers, (std::vector<std::string>{"create"}));
  const Relationship* acc = line(r.model, "acc");  // a private import: drawn «access», not «import»
  EXPECT_EQ(acc->kind, std::optional<std::string>("uml:depends"));
  EXPECT_EQ(acc->classifiers, (std::vector<std::string>{"access"}));
  expect_uml_library_kinds(r.model);
  // A line drawn from a row leaves its class; the row's exit point is not the box's.
  const Relationship* from_row = line(r.model, "row");
  ASSERT_NE(from_row, nullptr);
  EXPECT_EQ(from_row->source.element, cell(r.model, "z")->id);
  EXPECT_EQ(from_row->kind, std::optional<std::string>("uml:inherits"));
  for (const auto& h : r.model.views.begin()->hints) {
    if (const auto* route = std::get_if<RouteHint>(&h); route && route->relationship == from_row->id) {
      EXPECT_FALSE(route->exit) << "exit kept from the row";
    }
  }
}

TEST(DrawioUml, ExportsMembersAsClassBoxRowsAndReadsThemBack) {
  auto doc = dsl::parse(R"(use "uml@^1" as uml
kind instance = uml:object {}
kind service = uml:component {
  compartment attribute
}
model {
  svc = service "Svc" attribute "x: int"
  Order = uml:class "Order" attribute "- id: UUID" method "+ place(): void"
  inst = instance "inst : Order" slot "id = 8"
  Gateway = uml:class "Gateway" classifier "interface" method "+ charge(): bool"
  Status = uml:enumeration "Status" literal "PAID"
  Shape = uml:class "Shape" classifier "abstract" method "+ area(): double"
  order1 = uml:object "order1 : Order" slot "id = 7"
  Order_m1 = uml:class "Other" attribute "x: List<int>"
  Repo = uml:class "Repo" classifier "entity" classifier "Java" attribute "- id: UUID"
}
view v {
  include *
}
)");
  ASSERT_TRUE(doc.diagnostics.empty()) << doc.diagnostics.front().message;
  auto v = dd::test::ok(resolve_view(doc.model, "v"));
  auto g = dd::test::ok(layout(v, create_measure()));
  const std::string drawio = export_drawio(doc.model, {DrawioPage{"v", g.nodes, g.edges}});
  EXPECT_NE(drawio.find("childLayout=stackLayout"), std::string::npos) << drawio;
  EXPECT_NE(drawio.find("line;"), std::string::npos) << drawio;  // the divider before the methods
  // Every cell id is written once, though a row's id is another element's.
  std::set<std::string> ids;
  for (std::size_t at = drawio.find(" id=\""); at != std::string::npos; at = drawio.find(" id=\"", at + 1)) {
    const std::size_t from = at + 5;
    EXPECT_TRUE(ids.insert(drawio.substr(from, drawio.find('"', from) - from)).second) << drawio;
  }
  ImportResult again = import_drawio(drawio);
  ASSERT_EQ(again.model.elements.size(), 9u) << drawio;
  auto named = [&](const std::string& name) -> const Element& {
    for (const auto& e : again.model.elements)
      if (e.name == name) return e;
    ADD_FAILURE() << "no " << name;
    return *again.model.elements.begin();
  };
  const Element& order = named("Order");
  EXPECT_EQ(order.kind, "uml:class");
  EXPECT_EQ(lines_in(order, "attribute"), (std::vector<std::string>{"- id: UUID"}));
  EXPECT_EQ(lines_in(order, "method"), (std::vector<std::string>{"+ place(): void"}));
  EXPECT_EQ(named("Gateway").kind, "uml:class");
  EXPECT_EQ(lines_in(named("Gateway"), "method"), (std::vector<std::string>{"+ charge(): bool"}));
  EXPECT_EQ(named("Gateway").classifiers, (std::vector<std::string>{"interface"}));
  EXPECT_EQ(named("Status").kind, "uml:enumeration");  // «enumeration» is the kind's, not a classifier
  EXPECT_TRUE(named("Status").classifiers.empty());
  EXPECT_EQ(lines_in(named("Status"), "literal"), (std::vector<std::string>{"PAID"}));  // the compartments it has
  const Element& repo = named("Repo");
  EXPECT_EQ(repo.id, "Repo");
  EXPECT_EQ(repo.classifiers, (std::vector<std::string>{"entity", "Java"}));
  EXPECT_EQ(named("Shape").classifiers, (std::vector<std::string>{"abstract"}));
  EXPECT_EQ(named("order1 : Order").kind, "uml:object");
  EXPECT_EQ(lines_in(named("order1 : Order"), "slot"), (std::vector<std::string>{"id = 7"}));
  // A kind of the document's own is drawn as the uml kind it is built on, with its slots.
  EXPECT_EQ(lines_in(named("inst : Order"), "slot"), (std::vector<std::string>{"id = 8"}));
  // A kind of its own over a uml kind without rows exports its attributes as any kind does.
  EXPECT_NE(drawio.find("x: int"), std::string::npos) << drawio;
  EXPECT_EQ(lines_in(named("Other"), "attribute"), (std::vector<std::string>{"x: List<int>"}));
}

TEST(DrawioUml, WritesAClassBoxHeaderAsItsStyleReadsLabels) {
  // An imported box with a plain-text label: its header goes back as text, not as HTML.
  const std::string xml = drawio_page(vertex("g", "«interface»&#xa;Gateway &amp; Co", kClassBox, 0, 0, 160, 60) +
                                      vertex("g1", "+ charge(): bool", kClassRow, 0, 26, 160, 26, "g"));
  ImportResult r = import_drawio(xml);
  auto v = dd::test::ok(resolve_view(r.model, "Main"));
  auto g = dd::test::ok(layout(v, create_measure()));
  const std::string drawio = export_drawio(r.model, {DrawioPage{"Main", g.nodes, g.edges}});
  EXPECT_EQ(drawio.find("&lt;br&gt;"), std::string::npos) << drawio;
  ImportResult again = import_drawio(drawio);
  ASSERT_EQ(again.model.elements.size(), 1u) << drawio;
  EXPECT_EQ(again.model.elements.begin()->name, "Gateway & Co");
}

TEST(DrawioUml, DropsTheFontStylesOfTheKeywordLine) {
  const std::string xml = drawio_page(
      vertex("d", "«device»&lt;br&gt;&lt;b&gt;Srv&lt;/b&gt;&lt;br&gt;&lt;i&gt;Linux&lt;/i&gt;", "shape=cube;html=1;", 0, 0, 120, 80) +
      vertex("i", "&lt;i&gt;«interface»&lt;/i&gt; &lt;b&gt;Foo&lt;/b&gt;", "rounded=0;html=1;", 200, 0, 120, 60));
  ImportResult r = import_drawio(xml);
  const Element* device = cell(r.model, "d");
  ASSERT_TRUE(device && device->style);
  EXPECT_EQ(device->kind, "uml:device");
  EXPECT_EQ(device->name, "Srv\nLinux");
  ASSERT_NE(device->style->find("lineFontStyles"), nullptr);
  EXPECT_EQ(*device->style->find("lineFontStyles"), "1,2");
  const Element* foo = cell(r.model, "i");
  ASSERT_TRUE(foo);
  EXPECT_EQ(foo->name, "Foo");
  EXPECT_FALSE(foo->style && foo->style->find("fontRuns"));  // they counted the keyword's letters
}

TEST(PlantUml, SequenceCreateDestroyGatesAndLostMessagesKeepTheirMeaning) {
  ImportResult r = import_plantuml(R"(@startuml
participant A
participant B
create C
A -> C : make
[-> A : call
A ->] : out
-> A : tick
A -> : ping
destroy C
@enduml)");
  ASSERT_EQ(r.model.scenarios.size(), 1u);
  const auto& steps = r.model.scenarios.begin()->steps;
  ASSERT_EQ(steps.size(), 6u);
  EXPECT_TRUE(std::get<SequenceMessage>(steps[0]).create);
  EXPECT_EQ(std::get<SequenceMessage>(steps[1]).from_end, MessageEnd::Gate);
  EXPECT_EQ(std::get<SequenceMessage>(steps[2]).to_end, MessageEnd::Gate);
  EXPECT_EQ(std::get<SequenceMessage>(steps[3]).from_end, MessageEnd::Found);
  EXPECT_EQ(std::get<SequenceMessage>(steps[4]).to_end, MessageEnd::Lost);
  EXPECT_EQ(std::get<SequenceDestroy>(steps[5]).element, "C");
  // What the importer writes reads back the same.
  auto again = dsl::parse(dsl::print(r.model));
  EXPECT_TRUE(test::errors(again).empty());
  EXPECT_EQ(again.model.scenarios.begin()->steps, steps);
}

TEST(PlantUml, ACreateTheLanguageCannotWriteIsReportedOnce) {
  for (const char* steps : {"C -> C : self\n", "activate C\nA -> C : later\n"}) {
    SCOPED_TRACE(steps);
    ImportResult r = import_plantuml(std::string("@startuml\nparticipant A\ncreate C\n") + steps + "@enduml");
    EXPECT_EQ(std::count_if(r.report.dropped.begin(), r.report.dropped.end(),
                            [](const auto& w) { return w.message.find("create C") != std::string::npos; }),
              1);
  }
}

TEST(PlantUml, ReversedGatesKeepTheirDirectionAndRefusedStepsAreDropped) {
  ImportResult r = import_plantuml(R"(@startuml
participant A
participant B
create C
C -> A : first
A -> C : later
[<- A : out
A <-] : in
destroy B
A -> B : after
-[#red]> A : found red
A -[#blue]> : lost blue
@enduml)");
  const auto& steps = r.model.scenarios.begin()->steps;
  ASSERT_EQ(steps.size(), 7u);
  // Colour brackets are not gates.
  EXPECT_EQ(std::get<SequenceMessage>(steps[5]).from_end, MessageEnd::Found);
  EXPECT_EQ(std::get<SequenceMessage>(steps[6]).to_end, MessageEnd::Lost);
  EXPECT_TRUE(std::any_of(r.report.dropped.begin(), r.report.dropped.end(),
                          [](const auto& w) { return w.message.find("create C") != std::string::npos; }));
  EXPECT_FALSE(std::get<SequenceMessage>(steps[1]).create);  // C took part already
  const auto& out = std::get<SequenceMessage>(steps[2]);
  EXPECT_EQ(out.from, "A");
  EXPECT_EQ(out.to_end, MessageEnd::Gate);
  const auto& in = std::get<SequenceMessage>(steps[3]);
  EXPECT_EQ(in.to, "A");
  EXPECT_EQ(in.from_end, MessageEnd::Gate);
  EXPECT_TRUE(std::holds_alternative<SequenceDestroy>(steps[4]));
  EXPECT_TRUE(test::errors(dsl::parse(dsl::print(r.model))).empty());
}

// ── draw.io's Entity Relation palette, read as the er library ─────────────────────────────────

namespace {

bool holds(const Facts& facts, std::string_view name, std::string_view value = "true") {
  const Fact* f = find_fact(facts, name);
  return f && !f->values.empty() && f->values.front() == value;
}

// A crow's foot page (two tables, a stacked Entity, a List) and a Chen page, in the palette's
// styles (draw.io's Sidebar-ER.js), and a page of plain shapes that is no entity relation diagram.
const char* const kErPages = R"er(<mxfile>
<diagram name="Crow"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="cust" value="Customer" vertex="1" parent="1" style="shape=table;startSize=30;container=1;childLayout=tableLayout;fontStyle=1;align=center;html=1;">
    <mxGeometry x="40" y="60" width="200" height="90" as="geometry"/></mxCell>
  <mxCell id="cr1" value="" vertex="1" parent="cust" style="shape=tableRow;horizontal=0;startSize=0;fillColor=none;bottom=1;">
    <mxGeometry y="30" width="200" height="30" as="geometry"/></mxCell>
  <mxCell id="cr1k" value="PK" vertex="1" parent="cr1" style="shape=partialRectangle;connectable=0;fillColor=none;fontStyle=1;">
    <mxGeometry width="40" height="30" as="geometry"/></mxCell>
  <mxCell id="cr1n" value="id" vertex="1" parent="cr1" style="shape=partialRectangle;connectable=0;fillColor=none;align=left;fontStyle=5;">
    <mxGeometry x="40" width="160" height="30" as="geometry"/></mxCell>
  <mxCell id="cr2" value="" vertex="1" parent="cust" style="shape=tableRow;horizontal=0;startSize=0;fillColor=none;">
    <mxGeometry y="60" width="200" height="30" as="geometry"/></mxCell>
  <mxCell id="cr2k" value="AK1" vertex="1" parent="cr2" style="shape=partialRectangle;connectable=0;fillColor=none;">
    <mxGeometry width="40" height="30" as="geometry"/></mxCell>
  <mxCell id="cr2n" value="email" vertex="1" parent="cr2" style="shape=partialRectangle;connectable=0;fillColor=none;">
    <mxGeometry x="40" width="160" height="30" as="geometry"/></mxCell>
  <mxCell id="ord" value="Order" vertex="1" parent="1" style="shape=table;startSize=30;container=1;childLayout=tableLayout;html=1;">
    <mxGeometry x="380" y="60" width="200" height="60" as="geometry"/></mxCell>
  <mxCell id="or1" value="" vertex="1" parent="ord" style="shape=tableRow;horizontal=0;startSize=0;">
    <mxGeometry y="30" width="200" height="30" as="geometry"/></mxCell>
  <mxCell id="or1k" value="PK,FK1" vertex="1" parent="or1" style="shape=partialRectangle;connectable=0;">
    <mxGeometry width="60" height="30" as="geometry"/></mxCell>
  <mxCell id="or1n" value="customer_id" vertex="1" parent="or1" style="shape=partialRectangle;connectable=0;">
    <mxGeometry x="60" width="100" height="30" as="geometry"/></mxCell>
  <mxCell id="or1t" value="uuid" vertex="1" parent="or1" style="shape=partialRectangle;connectable=0;">
    <mxGeometry x="160" width="40" height="30" as="geometry"/></mxCell>
  <mxCell id="cat" value="Category" vertex="1" parent="1" style="swimlane;childLayout=stackLayout;horizontal=1;startSize=50;rounded=1;fontSize=14;">
    <mxGeometry x="40" y="300" width="160" height="120" as="geometry"/></mxCell>
  <mxCell id="catx" value="+id&lt;br&gt;+name" vertex="1" parent="cat" style="align=left;strokeColor=none;fillColor=none;html=1;">
    <mxGeometry y="50" width="160" height="70" as="geometry"/></mxCell>
  <mxCell id="sup" value="Supplier" vertex="1" parent="1" style="swimlane;childLayout=stackLayout;horizontal=1;startSize=26;">
    <mxGeometry x="380" y="300" width="160" height="56" as="geometry"/></mxCell>
  <mxCell id="sup1" value="country" vertex="1" parent="sup" style="text;strokeColor=none;fillColor=none;">
    <mxGeometry y="26" width="160" height="30" as="geometry"/></mxCell>
  <mxCell id="places" value="places" edge="1" parent="1" source="cust" target="ord" style="edgeStyle=entityRelationEdgeStyle;endArrow=ERzeroToMany;startArrow=ERmandOne;">
    <mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="fk" value="" edge="1" parent="1" source="or1n" target="cr1" style="edgeStyle=entityRelationEdgeStyle;endArrow=ERone;startArrow=ERmany;dashed=1;">
    <mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="sc" value="" edge="1" parent="1" source="sup" target="cat" style="endArrow=ERzeroToOne;">
    <mxGeometry relative="1" as="geometry"/></mxCell>
</root></mxGraphModel></diagram>
<diagram name="Chen"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="stu" value="STUDENT" vertex="1" parent="1" style="whiteSpace=wrap;html=1;align=center;">
    <mxGeometry x="120" y="200" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="dep" value="DEPENDENT" vertex="1" parent="1" style="shape=ext;margin=3;double=1;whiteSpace=wrap;html=1;">
    <mxGeometry x="120" y="520" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="has" value="HAS" vertex="1" parent="1" style="shape=rhombus;double=1;perimeter=rhombusPerimeter;html=1;">
    <mxGeometry x="120" y="360" width="120" height="60" as="geometry"/></mxCell>
  <mxCell id="reg" value="Registration" vertex="1" parent="1" style="shape=associativeEntity;whiteSpace=wrap;html=1;">
    <mxGeometry x="400" y="360" width="140" height="60" as="geometry"/></mxCell>
  <mxCell id="ssn" value="Ssn" vertex="1" parent="1" style="ellipse;whiteSpace=wrap;html=1;fontStyle=4;">
    <mxGeometry x="0" y="100" width="100" height="40" as="geometry"/></mxCell>
  <mxCell id="phones" value="Phones" vertex="1" parent="1" style="ellipse;shape=doubleEllipse;margin=3;html=1;">
    <mxGeometry x="0" y="290" width="100" height="40" as="geometry"/></mxCell>
  <mxCell id="age" value="Age" vertex="1" parent="1" style="ellipse;html=1;dashed=1;">
    <mxGeometry x="260" y="100" width="100" height="40" as="geometry"/></mxCell>
  <mxCell id="nm" value="Name" vertex="1" parent="1" style="ellipse;html=1;">
    <mxGeometry x="120" y="60" width="100" height="40" as="geometry"/></mxCell>
  <mxCell id="first" value="First" vertex="1" parent="1" style="ellipse;html=1;">
    <mxGeometry x="30" y="0" width="90" height="36" as="geometry"/></mxCell>
  <mxCell id="pk" value="Name" vertex="1" parent="1" style="ellipse;html=1;fontStyle=20;">
    <mxGeometry x="300" y="530" width="100" height="40" as="geometry"/></mxCell>
  <mxCell id="t1" edge="1" parent="1" source="ssn" target="stu" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="t2" edge="1" parent="1" source="phones" target="stu" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="t3" edge="1" parent="1" source="age" target="stu" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="t4" edge="1" parent="1" source="nm" target="stu" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="t5" edge="1" parent="1" source="first" target="nm" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="t6" edge="1" parent="1" source="pk" target="dep" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="p1" edge="1" parent="1" source="stu" target="has" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="p1l" value="1" vertex="1" connectable="0" parent="p1" style="resizable=0;html=1;"><mxGeometry x="1" relative="1" as="geometry"/></mxCell>
  <mxCell id="p2" edge="1" parent="1" source="has" target="dep" style="shape=link;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="p3" edge="1" parent="1" source="reg" target="stu" style="endArrow=none;html=1;dashed=1;dashPattern=1 2;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="p3l" value="(0,N)" vertex="1" connectable="0" parent="p3" style="resizable=0;html=1;"><mxGeometry x="-1" relative="1" as="geometry"/></mxCell>
  <mxCell id="note" value="A note" vertex="1" parent="1" style="shape=note;size=20;whiteSpace=wrap;html=1;">
    <mxGeometry x="600" y="60" width="120" height="60" as="geometry"/></mxCell>
</root></mxGraphModel></diagram>
<diagram name="Flow"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="a" value="Start" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry width="80" height="40" as="geometry"/></mxCell>
  <mxCell id="b" value="Done" vertex="1" parent="1" style="ellipse;html=1;fontStyle=1;"><mxGeometry y="100" width="80" height="40" as="geometry"/></mxCell>
  <mxCell id="d" value="Ok?" vertex="1" parent="1" style="rhombus;html=1;"><mxGeometry y="200" width="80" height="40" as="geometry"/></mxCell>
  <mxCell id="ab" edge="1" parent="1" source="a" target="b" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
</root></mxGraphModel></diagram>
</mxfile>)er";

/// `m`'s view `view` (every view, without one) exported as draw.io by the hosts' export
/// (export_diagram), with the built-in libraries: in their own drawing when the view's notation
/// draws other elements and lines than the model's (an imported Chen page's `notation er:chen`).
std::string export_page(const Model& m, std::optional<std::string> view = std::nullopt) {
  host::ExportOptions options;
  options.view = std::move(view);
  auto out = host::export_diagram(m, host::ExportFormat::Drawio, options, test::builtin_art(m));
  const auto* exported = std::get_if<host::Exported>(&out);
  EXPECT_TRUE(exported) << std::get<host::ExportError>(out).message;
  return exported ? exported->bytes : std::string();
}

TEST(Drawio, ExportsALineImportedWithoutItsPropertiesStraight) {
  const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" vertex="1" parent="1"><mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="B" vertex="1" parent="1"><mxGeometry x="200" y="200" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" style="endArrow=classic;" edge="1" parent="1" source="a" target="b"><mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  DrawioOptions options;
  options.keep_properties = false;
  const ImportResult dropped = import_drawio(xml, options);
  const std::string exported = export_page(dropped.model);
  // draw.io's default line is straight, as DiaDraw draws it: not an elbow.
  EXPECT_FALSE(test::contains(exported, "orthogonalEdgeStyle")) << exported;
  EXPECT_TRUE(test::contains(exported, "edgeStyle=none")) << exported;
  const ImportResult back = import_drawio(exported);
  const LibraryArt art = test::builtin_art(dropped.model);
  auto before = host::render_view(dropped.model, "Main", art);
  auto after = host::render_view(back.model, "Main", art);
  ASSERT_TRUE(before && after);
  // The line itself: the first path in the SVG is the arrowhead's marker.
  ASSERT_EQ(back.model.relationships.size(), 1u);
  const std::string line_before =
      dd::test::item_svg(before->svg, "dd-edge", escape_xml(dropped.model.relationships.begin()->id));
  ASSERT_FALSE(line_before.empty()) << before->svg;
  EXPECT_EQ(line_before, dd::test::item_svg(after->svg, "dd-edge", escape_xml(back.model.relationships.begin()->id)));
}

/// The import's notes, one a line, for a failure's message.
std::string notes_of(const ImportResult& r) {
  std::string out;
  for (const auto& n : r.report.notes) out += n + "\n";
  return out;
}

bool noted(const ImportResult& r, std::string_view text) {
  return std::any_of(r.report.notes.begin(), r.report.notes.end(),
                     [&](const std::string& n) { return n.find(text) != std::string::npos; });
}

const Relationship* relationship_between(const Model& m, std::string_view from, std::string_view to) {
  for (const auto& r : m.relationships)
    if (r.source.element == from && r.target.element == to) return &r;
  return nullptr;
}

std::string kind_of(const Model& m, const std::string& id) {
  const Element* e = m.elements.find(id);
  return e ? e->kind : std::string("<missing>");
}

std::string vertex(const std::string& id, const std::string& value, const std::string& style,
                   const std::string& parent = "1", double x = 0, double width = 100) {
  return R"(<mxCell id=")" + id + R"(" value=")" + value + R"(" vertex="1" parent=")" + parent + R"(" style=")" +
         style + R"("><mxGeometry x=")" + js_number_string(x) + R"(" width=")" + js_number_string(width) +
         R"(" height="30" as="geometry"/></mxCell>)";
}

std::string er_edge(const std::string& id, const std::string& source, const std::string& target, const std::string& style,
                 const std::string& value = "") {
  return R"(<mxCell id=")" + id + R"(" value=")" + value + R"(" edge="1" parent="1" source=")" + source +
         R"(" target=")" + target + R"(" style=")" + style + R"("><mxGeometry relative="1" as="geometry"/></mxCell>)";
}

/// A palette table with rows of (key column, name).
std::string table(const std::string& id, const std::string& name,
                  const std::vector<std::pair<std::string, std::string>>& rows, const std::string& style =
                      "shape=table;startSize=30;container=1;childLayout=tableLayout;html=1;") {
  std::string out = vertex(id, name, style, "1", 0, 200);
  for (std::size_t i = 0; i < rows.size(); ++i) {
    const std::string row = id + "r" + std::to_string(i);
    out += vertex(row, "", "shape=tableRow;horizontal=0;startSize=0;", id);
    out += vertex(row + "k", rows[i].first, "shape=partialRectangle;connectable=0;", row, 0, 40);
    out += vertex(row + "n", rows[i].second, "shape=partialRectangle;connectable=0;", row, 40, 160);
  }
  return out;
}

using drawio_er::Values;

/// A page's vertices and lines for drawio_er, from (id, parent, style, label) and
/// (id, source, target, style); the styles are parsed as the importer parses them.
struct ErPage {
  std::vector<std::vector<std::string>> names;
  std::vector<Values> styles;
  std::vector<std::string> ids, labels;
  std::vector<drawio_er::Vertex> vertices;
  std::vector<drawio_er::Line> lines;

  // The vertices and lines point into the page's own vectors.
  ErPage(const ErPage&) = delete;
  ErPage& operator=(const ErPage&) = delete;
  ErPage(const std::vector<std::array<std::string, 4>>& vs, const std::vector<std::array<std::string, 4>>& ls) {
    names.resize(vs.size() + ls.size());
    styles.resize(vs.size() + ls.size());
    ids.reserve(vs.size() * 2 + ls.size() * 3);
    labels.reserve(vs.size());
    auto parse = [&](std::size_t at, const std::string& style) {
      for (std::size_t start = 0; start < style.size();) {
        auto end = std::min(style.find(';', start), style.size());
        auto part = style.substr(start, end - start);
        if (auto eq = part.find('='); eq == std::string::npos) names[at].push_back(part);
        else styles[at].emplace_back(part.substr(0, eq), part.substr(eq + 1));
        start = end + 1;
      }
    };
    for (std::size_t i = 0; i < vs.size(); ++i) {
      parse(i, vs[i][2]);
      ids.push_back(vs[i][0]);
      const std::string& id = ids.back();
      std::optional<std::string_view> parent;
      if (!vs[i][1].empty()) {
        ids.push_back(vs[i][1]);
        parent = ids.back();
      }
      labels.push_back(vs[i][3]);
      vertices.push_back({id, parent, &names[i], &styles[i], labels.back(), 0, 100});
    }
    for (std::size_t i = 0; i < ls.size(); ++i) {
      parse(vs.size() + i, ls[i][3]);
      ids.push_back(ls[i][0]);
      const std::string& id = ids.back();
      ids.push_back(ls[i][1]);
      const std::string& source = ids.back();
      ids.push_back(ls[i][2]);
      lines.push_back({id, source, ids.back(), &styles[vs.size() + i], nullptr, nullptr, {}});
    }
  }
};

}  // namespace

TEST(DrawioEr, ReadsCrowsFeetAndChensLabelsAsMultiplicities) {
  using namespace dd::io::drawio_er;
  EXPECT_EQ(arrow_multiplicity("ERmandOne"), std::optional<std::string>("1"));
  EXPECT_EQ(arrow_multiplicity("ERone"), std::optional<std::string>("1"));
  EXPECT_EQ(arrow_multiplicity("ERzeroToOne"), std::optional<std::string>("0..1"));
  EXPECT_EQ(arrow_multiplicity("ERoneToMany"), std::optional<std::string>("1..*"));
  EXPECT_EQ(arrow_multiplicity("ERzeroToMany"), std::optional<std::string>("0..*"));
  EXPECT_EQ(arrow_multiplicity("ERmany"), std::optional<std::string>("*"));
  EXPECT_EQ(arrow_multiplicity("classic"), std::nullopt);
  // UML's multiplicities, as the importer has always read them; Chen's letters and pairs on top.
  for (const char* both : {"1", "*", "0..1", "1..n", "0..*", " 2 .. 5 "}) {
    EXPECT_TRUE(is_multiplicity(both)) << both;
    EXPECT_TRUE(is_multiplicity(both, true)) << both;
  }
  for (const char* chen : {"N", "M", "(1,1)", "( 4 , N )", "1..N"}) {
    EXPECT_FALSE(is_multiplicity(chen)) << chen;
    EXPECT_TRUE(is_multiplicity(chen, true)) << chen;
  }
  for (const char* no : {"", "boss", "P", "Z", "NM", "(1,1", "1..", "(1)", "2-5", "n1"})
    EXPECT_FALSE(is_multiplicity(no, true)) << no;
  // Chen's (min,max) as a range; anything else as written.
  EXPECT_EQ(range_of("(1,1)"), "1");
  EXPECT_EQ(range_of("(0,1)"), "0..1");
  EXPECT_EQ(range_of("(4,N)"), "4..*");
  EXPECT_EQ(range_of("(0,N)"), "0..*");
  EXPECT_EQ(range_of("(1,M)"), "1..*");
  EXPECT_EQ(range_of("(2,5)"), "2..5");
  // Ranges evenly: a many bound is `*`.
  EXPECT_EQ(range_of("1..N"), "1..*");
  EXPECT_EQ(range_of("0..n"), "0..*");
  EXPECT_EQ(range_of(" 2 .. 5 "), "2..5");
  EXPECT_EQ(range_of("1..1"), "1");
  // A single bound as written: Chen's ratio stays a ratio.
  EXPECT_EQ(range_of("N"), "N");
  EXPECT_EQ(range_of("1"), "1");
}

TEST(DrawioEr, ReadsTheKeyColumnAndChensEllipses) {
  using namespace dd::io::drawio_er;
  Facts f = key_facts("PK,FK1");
  EXPECT_TRUE(holds(f, "key"));
  EXPECT_TRUE(holds(f, "foreign"));
  EXPECT_FALSE(find_fact(f, "alternate"));
  f = key_facts("AK1");
  EXPECT_TRUE(holds(f, "alternate", "AK1"));
  EXPECT_EQ(find_fact(f, "alternate")->value_kind, FactValueKind::Text);
  EXPECT_TRUE(holds(key_facts("AK1,AK2"), "alternate", "AK1, AK2"));  // every alternate key
  EXPECT_TRUE(key_facts("fk").size() == 1 && holds(key_facts("fk"), "foreign"));
  EXPECT_TRUE(key_facts("").empty());
  EXPECT_TRUE(key_facts("PF").empty());

  auto ellipse = [](const std::string& style) {
    ErPage page({{"e", "", "ellipse;" + style, "E"}}, {});
    return ellipse_facts(page.names[0], page.styles[0]);
  };
  EXPECT_TRUE(holds(ellipse("fontStyle=4"), "key"));
  f = ellipse("fontStyle=20");
  EXPECT_TRUE(holds(f, "partial"));
  EXPECT_FALSE(find_fact(f, "key"));
  EXPECT_TRUE(holds(ellipse("dashed=1"), "derived"));
  EXPECT_TRUE(holds(ellipse("shape=doubleEllipse"), "multivalued"));
  EXPECT_TRUE(ellipse("fontStyle=1").empty());

  EXPECT_EQ(attribute_lines("+id\n + name \n\n+"), (std::vector<std::string>{"id", "name"}));
}

TEST(DrawioEr, TellsAnEntityRelationPageByMoreThanATable) {
  using drawio_er::is_er_page;
  // Kanban boards and T-charts are tables with headers too; their rows' first cells mark no key.
  const ErPage kanban({{"t", "", "shape=table;startSize=30;container=1;", "To do"},
                       {"r", "t", "shape=tableRow;", ""},
                       {"a", "r", "shape=partialRectangle;", "Write"},
                       {"b", "r", "shape=partialRectangle;", "Review"}},
                      {});
  EXPECT_FALSE(is_er_page(kanban.vertices, kanban.lines));
  const ErPage t_chart({{"t", "", "shape=table;startSize=1;", ""}, {"r", "t", "shape=tableRow;", ""}}, {});
  EXPECT_FALSE(is_er_page(t_chart.vertices, t_chart.lines));
  const ErPage keyed({{"t", "", "shape=table;startSize=30;", "Customer"},
                      {"r", "t", "shape=tableRow;", ""},
                      {"a", "r", "shape=partialRectangle;", "PK"},
                      {"b", "r", "shape=partialRectangle;", "id"}},
                     {});
  EXPECT_TRUE(is_er_page(keyed.vertices, keyed.lines));
  // A crow's foot alone is enough.
  const ErPage feet({{"a", "", "whiteSpace=wrap;", "A"}, {"b", "", "whiteSpace=wrap;", "B"}},
                    {{"l", "a", "b", "endArrow=ERmany;"}});
  EXPECT_TRUE(is_er_page(feet.vertices, feet.lines));
  const auto r = drawio_er::read_page(feet.vertices, feet.lines);
  EXPECT_EQ(r.shapes.at("a").kind, "entity");
  EXPECT_EQ(r.lines.at(0).target_end.multiplicity, std::optional<std::string>("*"));
  // Plain shapes are not.
  const ErPage flow({{"a", "", "whiteSpace=wrap;", "A"}, {"b", "", "ellipse;fontStyle=1;", "B"}, {"d", "", "rhombus;", "?"}},
                    {{"l", "a", "b", "endArrow=none;"}});
  EXPECT_FALSE(is_er_page(flow.vertices, flow.lines));
}

TEST(DrawioEr, TiesOnlyEllipsesThatHaveOneOwner) {
  const ErPage page({{"e", "", "whiteSpace=wrap;", "E"},
                     {"loop", "", "ellipse;", "Loop"},
                     {"p", "", "ellipse;", "P"},
                     {"q", "", "ellipse;", "Q"},
                     {"two", "", "ellipse;", "Two"},
                     {"f", "", "whiteSpace=wrap;", "F"}},
                    {{"l0", "loop", "loop", "endArrow=none;"},
                     {"l1", "loop", "e", "endArrow=none;"},
                     {"l2", "p", "q", "endArrow=none;"},  // tied only to each other
                     {"l3", "two", "e", "endArrow=none;"},
                     {"l4", "two", "f", "endArrow=none;"},  // two owners
                     {"l5", "e", "f", "endArrow=ERmany;"}});
  const auto r = drawio_er::read_page(page.vertices, page.lines);
  for (const char* loose : {"loop", "p", "q", "two"}) EXPECT_FALSE(r.shapes.count(loose)) << loose;
  EXPECT_TRUE(r.ties.empty());
}

TEST(DrawioEr, ReadsALongChainOfPartsWithoutRecursion) {
  // An entity, then 20000 ellipses each the part of the one before.
  constexpr int kChain = 20000;
  std::vector<std::array<std::string, 4>> vs{{"e", "", "whiteSpace=wrap;", "E"}};
  std::vector<std::array<std::string, 4>> ls;
  for (int i = 0; i < kChain; ++i) {
    vs.push_back({"a" + std::to_string(i), "", "ellipse;", "A" + std::to_string(i)});
    ls.push_back({"l" + std::to_string(i), "a" + std::to_string(i), i == 0 ? "e" : "a" + std::to_string(i - 1),
                  "endArrow=none;"});
  }
  // And an entity holding 20000 ellipses nested in each other (an exported composite).
  vs.push_back({"h", "", "whiteSpace=wrap;", "H"});
  for (int i = 0; i < kChain; ++i)
    vs.push_back({"n" + std::to_string(i), i == 0 ? "h" : "n" + std::to_string(i - 1), "ellipse;", "N"});
  const ErPage page(vs, ls);
  const auto start = std::chrono::steady_clock::now();
  const auto r = drawio_er::read_page(page.vertices, page.lines);
  EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));
  const std::string last = "a" + std::to_string(kChain - 1);
  ASSERT_TRUE(r.shapes.count(last));
  EXPECT_EQ(r.shapes.at(last).owner, std::optional<std::string>("a" + std::to_string(kChain - 2)));
  EXPECT_EQ(r.ranks.at(last), kChain);
  EXPECT_EQ(r.ties.size(), static_cast<std::size_t>(kChain));
  const std::string deepest = "n" + std::to_string(kChain - 1);
  ASSERT_TRUE(r.shapes.count(deepest));
  EXPECT_EQ(r.shapes.at(deepest).kind, "attribute");
  EXPECT_EQ(r.ranks.at(deepest), kChain);
}

TEST(DrawioEr, ReadsRowsWithFewCellsAndDuplicateIds) {
  const ErPage page({{"t", "", "shape=table;startSize=30;", "T"},
                     {"none", "t", "shape=tableRow;", "plain"},  // no cells: its own label
                     {"one", "t", "shape=tableRow;", ""},
                     {"c", "one", "shape=partialRectangle;", "only"},
                     {"empty", "t", "shape=tableRow;", ""},  // nothing to name it: no attribute
                     {"x", "", "whiteSpace=wrap;", "First"},
                     {"x", "", "whiteSpace=wrap;", "Second"}},  // a later cell with the same id wins
                    {{"l", "x", "empty", "endArrow=ERone;"}});
  const auto r = drawio_er::read_page(page.vertices, page.lines);
  EXPECT_EQ(r.shapes.at("none").kind, "attribute");
  EXPECT_FALSE(r.shapes.at("none").name);
  EXPECT_FALSE(r.shapes.at("none").key);
  EXPECT_EQ(r.shapes.at("one").name, std::optional<std::string>("only"));
  EXPECT_FALSE(r.shapes.count("empty"));
  EXPECT_EQ(r.end_of("empty"), "t");  // a line to it ends on its table
  EXPECT_EQ(r.end_of("c"), "one");
  EXPECT_EQ(r.shapes.at("x").kind, "entity");
  EXPECT_EQ(r.lines.at(0).target_end.multiplicity, std::optional<std::string>("1"));
}

TEST(DrawioEr, ReadsAChenEndByWhatItCounts) {
  // An end's multiplicity is how many of its element take part for one of the other end.
  auto read = [](const std::string& style, std::vector<std::string> at_entity, std::vector<std::string> at_relation) {
    const ErPage page({{"e", "", "whiteSpace=wrap;", "E"}, {"r", "", "shape=rhombus;double=1;", "R"}},
                      {{"l", "e", "r", style}});
    std::vector<drawio_er::Line> lines = page.lines;
    lines[0].source_labels = &at_entity;
    lines[0].target_labels = &at_relation;
    auto reading = drawio_er::read_page(page.vertices, lines);
    return std::pair{reading.lines.at(0).source_end.multiplicity, reading.lines.at(0).target_end.multiplicity};
  };
  using M = std::optional<std::string>;
  // Chen's ratio is the entity's, wherever it is written.
  EXPECT_EQ(read("endArrow=none;", {"N"}, {}), (std::pair{M("N"), M()}));
  EXPECT_EQ(read("endArrow=none;", {}, {"1"}), (std::pair{M("1"), M()}));
  // A (min,max) pair counts the relationship, wherever it is written.
  EXPECT_EQ(read("endArrow=none;", {"(1,1)"}, {}), (std::pair{M(), M("1")}));
  EXPECT_EQ(read("endArrow=none;", {}, {"(4,N)"}), (std::pair{M(), M("4..*")}));
  // A double line is total participation: the relationship's end, lower bound 1.
  EXPECT_EQ(read("shape=link;", {}, {}), (std::pair{M(), M("1..*")}));
  EXPECT_EQ(read("shape=link;", {"M"}, {}), (std::pair{M("M"), M("1..*")}));
  EXPECT_EQ(read("shape=link;", {"(0,N)"}, {}), (std::pair{M(), M("0..*")}));  // a pair says it
  // A range is the end it is written at.
  EXPECT_EQ(read("endArrow=none;", {"0..1"}, {"1..N"}), (std::pair{M("0..1"), M("1..*")}));
}

TEST(DrawioEr, TellsAChenAttributeFromAFlowchartsEnd) {
  using drawio_er::is_er_page;
  // A flowchart's end is a double ellipse too, joined by arrows.
  const ErPage flow({{"s", "", "ellipse;", "Start"},
                     {"w", "", "whiteSpace=wrap;", "Do work"},
                     {"d", "", "rhombus;", "Done?"},
                     {"e", "", "ellipse;shape=doubleEllipse;", "End"}},
                    {{"a", "s", "w", ""}, {"b", "w", "d", ""}, {"c", "d", "e", ""}});
  EXPECT_FALSE(is_er_page(flow.vertices, flow.lines));
  // Chen's multivalued attribute: tied by a plain line to its owner, a box.
  const ErPage chen({{"o", "", "whiteSpace=wrap;", "STUDENT"}, {"p", "", "ellipse;shape=doubleEllipse;", "Phones"}},
                    {{"t", "p", "o", "endArrow=none;"}});
  EXPECT_TRUE(is_er_page(chen.vertices, chen.lines));
  // An underlined ellipse with two owners is no attribute.
  const ErPage two({{"o", "", "whiteSpace=wrap;", "A"},
                    {"q", "", "whiteSpace=wrap;", "B"},
                    {"k", "", "ellipse;fontStyle=4;", "Key"}},
                   {{"t", "k", "o", "endArrow=none;"}, {"u", "k", "q", "endArrow=none;"}});
  EXPECT_FALSE(is_er_page(two.vertices, two.lines));
}

TEST(DrawioEr, RanksEveryVertexAfterWhatHoldsIt) {
  // A shape inside a tied ellipse that is no attribute is added after the ellipse, which is added
  // after its owner.
  const ErPage page({{"x", "k", "rounded=0;", ""},
                     {"k", "", "ellipse;fontStyle=4;", "Key"},
                     {"e", "", "whiteSpace=wrap;", "E"}},
                    {{"t", "k", "e", "endArrow=none;"}});
  const auto r = drawio_er::read_page(page.vertices, page.lines);
  ASSERT_EQ(r.shapes.at("k").owner, std::optional<std::string>("e"));
  EXPECT_FALSE(r.shapes.count("x"));
  EXPECT_LT(r.ranks.at("e"), r.ranks.at("k"));
  EXPECT_LT(r.ranks.at("k"), r.ranks.at("x"));
}

TEST(Drawio, ImportsEntityRelationPagesAsTheErLibrary) {
  ImportResult r = import_drawio(kErPages);
  EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
  const Model& m = r.model;
  auto kind = [&](const std::string& id) { return kind_of(m, id); };
  // Tables: the rows are attributes, named by their name cell, with the key column's facts.
  EXPECT_EQ(kind("Customer"), "er:entity");
  EXPECT_EQ(kind("Customer.id"), "er:attribute");
  EXPECT_FALSE(m.elements.find("Customer.id")->shape);
  EXPECT_TRUE(holds(m.elements.find("Customer.id")->facts, "key"));
  EXPECT_TRUE(holds(m.elements.find("Customer.email")->facts, "alternate", "AK1"));
  const Element& fk = *m.elements.find("Order.customer_id");
  EXPECT_TRUE(holds(fk.facts, "key"));
  EXPECT_TRUE(holds(fk.facts, "foreign"));
  EXPECT_EQ(fk.classifiers, (std::vector<std::string>{"uuid"}));
  EXPECT_EQ(fk.properties.find("drawio.id") ? *fk.properties.find("drawio.id") : "", "or1");
  // The row keeps draw.io's style, and the key column's text where it numbers its marks.
  ASSERT_TRUE(fk.properties.find("drawio.style"));
  EXPECT_EQ(*fk.properties.find("drawio.key"), "PK,FK1");
  EXPECT_EQ(*fk.properties.find("drawio.keyWidth"), "60");
  // A key row's bold underline (fontStyle 5) is draw.io's ER palette's key row: the kind's to draw.
  const Element& id = *m.elements.find("Customer.id");
  EXPECT_FALSE(id.style && id.style->find("fontStyle"));
  // No cell of a row is an element of its own.
  for (const auto& e : m.elements)
    if (const std::string* drawio_id = e.properties.find("drawio.id")) {
      EXPECT_TRUE(*drawio_id != "cr1k" && *drawio_id != "cr1n" && *drawio_id != "catx") << *drawio_id;
    }
  // The stacked Entity's lines and the List's items.
  EXPECT_EQ(kind("Category"), "er:entity");
  EXPECT_EQ(kind("Category.id"), "er:attribute");
  EXPECT_EQ(kind("Category.name"), "er:attribute");
  EXPECT_EQ(kind("Supplier"), "er:entity");
  EXPECT_EQ(kind("Supplier.country"), "er:attribute");

  // Crow's feet: each end's multiplicity, and a line on a row ends on its attribute.
  const Relationship* places = relationship_between(m, "Customer", "Order");
  ASSERT_TRUE(places);
  EXPECT_EQ(places->kind, std::optional<std::string>("er:relates"));
  EXPECT_EQ(places->source_end.multiplicity, std::optional<std::string>("1"));
  EXPECT_EQ(places->target_end.multiplicity, std::optional<std::string>("0..*"));
  EXPECT_FALSE(places->bidirectional);
  EXPECT_TRUE(places->facts.empty());  // solid says nothing of identifying
  ASSERT_TRUE(places->style);
  EXPECT_EQ(places->style->find("dashed") ? *places->style->find("dashed") : "", "0");
  // The crow's feet are the kind's to draw from the multiplicities; draw.io's stay for the export.
  EXPECT_FALSE(places->style->find("startArrow"));
  EXPECT_FALSE(places->style->find("endArrow"));
  EXPECT_TRUE(test::contains(*places->properties.find("drawio.style"), "endArrow=ERzeroToMany"));
  const Relationship* key = relationship_between(m, "Order.customer_id", "Customer.id");
  ASSERT_TRUE(key);
  EXPECT_EQ(key->source_end.multiplicity, std::optional<std::string>("*"));
  EXPECT_EQ(key->target_end.multiplicity, std::optional<std::string>("1"));
  const Relationship* groups = relationship_between(m, "Supplier", "Category");
  ASSERT_TRUE(groups);
  EXPECT_EQ(groups->target_end.multiplicity, std::optional<std::string>("0..1"));

  // Chen: boxes are entities, the diamond a relationship, ellipses attributes of their owners.
  EXPECT_EQ(kind("STUDENT"), "er:entity");
  EXPECT_EQ(kind("DEPENDENT"), "er:entity");
  EXPECT_EQ(kind("HAS"), "er:relationship");
  EXPECT_TRUE(holds(m.elements.find("HAS")->facts, "identifying"));
  EXPECT_EQ(kind("Registration"), "er:associative");
  const Element& ssn = *m.elements.find("STUDENT.Ssn");
  EXPECT_TRUE(holds(ssn.facts, "key"));
  EXPECT_FALSE(ssn.style && ssn.style->find("fontStyle"));  // the kind underlines a key
  EXPECT_TRUE(holds(m.elements.find("STUDENT.Phones")->facts, "multivalued"));
  EXPECT_TRUE(holds(m.elements.find("STUDENT.Age")->facts, "derived"));
  EXPECT_EQ(kind("STUDENT.Name.First"), "er:attribute");  // a composite's part
  EXPECT_TRUE(holds(m.elements.find("DEPENDENT.Name")->facts, "partial"));
  EXPECT_EQ(kind("A_note"), "note");
  // The ties are the nesting: no line of their own.
  EXPECT_FALSE(relationship_between(m, "STUDENT.Ssn", "STUDENT"));
  // Participation runs from the entity. An end's multiplicity is how many of its element take part
  // for one of the other end: Chen's ratio is the entity's, a (min,max) pair and a double line's
  // total participation the relationship's.
  const Relationship* takes = relationship_between(m, "STUDENT", "HAS");
  ASSERT_TRUE(takes);
  EXPECT_EQ(takes->kind, std::optional<std::string>("er:participates"));
  EXPECT_EQ(takes->source_end.multiplicity, std::optional<std::string>("1"));
  EXPECT_FALSE(takes->target_end.multiplicity);  // a single line says nothing of it
  const Relationship* total = relationship_between(m, "DEPENDENT", "HAS");
  ASSERT_TRUE(total);  // drawn from the diamond, read from the entity
  EXPECT_FALSE(total->source_end.multiplicity);
  EXPECT_EQ(total->target_end.multiplicity, std::optional<std::string>("1..*"));  // a double line
  EXPECT_TRUE(test::contains(*total->properties.find("drawio.style"), "shape=link"));
  EXPECT_TRUE(!total->style || !total->style->find("double"));  // the notation draws it
  const Relationship* part = relationship_between(m, "STUDENT", "Registration");
  ASSERT_TRUE(part);
  EXPECT_FALSE(part->source_end.multiplicity);
  EXPECT_EQ(part->target_end.multiplicity, std::optional<std::string>("0..*"));  // Chen's (0,N)

  // A page with nothing only entity relation diagrams draw keeps its kinds.
  EXPECT_EQ(kind("Start"), "process");
  EXPECT_EQ(kind("Done"), "process");
  EXPECT_EQ(kind("Ok"), "decision");
  EXPECT_TRUE(noted(r, "read as kinds of the er library"));
  EXPECT_FALSE(noted(r, "DiaDraw can write facts"));  // it can: they print
}

namespace {
/// The view of `m` named `id`, or null.
const View* view_of(const Model& m, std::string_view id) { return m.views.find(id); }

/// The pin of `element` in `view`, if it has one.
const PinAtHint* pin_of(const View& view, std::string_view element) {
  for (const auto& h : view.hints)
    if (const auto* at = std::get_if<PinAtHint>(&h); at && at->element == element) return at;
  return nullptr;
}

/// The relationship of kind `kind` from `from` to `to`, if any.
const Relationship* line_of_kind(const Model& m, std::string_view from, std::string_view to, std::string_view kind) {
  for (const auto& r : m.relationships)
    if (r.source.element == from && r.target.element == to && r.kind && *r.kind == kind) return &r;
  return nullptr;
}

/// EER's specialization circles (draw.io's plain ellipse marked d, o or U) between plain boxes:
/// a disjoint one with a discriminator, an overlapping one with subset marks, a complete one (its
/// supertype's line double) and a union.
const char* const kEerPage = R"er(<mxfile><diagram name="EER"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="emp" value="EMPLOYEE" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="130" y="40" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="c1" value="d" vertex="1" parent="1" style="ellipse;html=1;aspect=fixed;fontStyle=1;"><mxGeometry x="175" y="170" width="30" height="30" as="geometry"/></mxCell>
  <mxCell id="sec" value="SECRETARY" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="40" y="300" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="eng" value="ENGINEER" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="220" y="300" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="l1" value="JobType" edge="1" parent="1" source="emp" target="c1" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l2" value="'Secr'" edge="1" parent="1" source="c1" target="sec" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l3" value="'Engr'" edge="1" parent="1" source="eng" target="c1" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="part" value="PART" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="570" y="40" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="c2" value="o" vertex="1" parent="1" style="ellipse;html=1;aspect=fixed;"><mxGeometry x="615" y="170" width="30" height="30" as="geometry"/></mxCell>
  <mxCell id="man" value="MANUFACTURED" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="480" y="300" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="l4" edge="1" parent="1" source="part" target="c2" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l5" value="&#8834;" edge="1" parent="1" source="c2" target="man" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="acc" value="ACCOUNT" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="1010" y="40" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="c3" value="d" vertex="1" parent="1" style="ellipse;html=1;aspect=fixed;"><mxGeometry x="1055" y="170" width="30" height="30" as="geometry"/></mxCell>
  <mxCell id="sav" value="SAVINGS" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="920" y="300" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="l6" edge="1" parent="1" source="acc" target="c3" style="shape=link;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l7" edge="1" parent="1" source="c3" target="sav" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="per" value="PERSON" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="40" y="460" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="bank" value="BANK" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="220" y="460" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="c4" value="&#8746;" vertex="1" parent="1" style="ellipse;html=1;aspect=fixed;"><mxGeometry x="175" y="590" width="30" height="30" as="geometry"/></mxCell>
  <mxCell id="own" value="OWNER" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="130" y="720" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="l8" edge="1" parent="1" source="per" target="c4" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l9" edge="1" parent="1" source="bank" target="c4" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l10" edge="1" parent="1" source="c4" target="own" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
</root></mxGraphModel></diagram></mxfile>)er";

/// Barker's supertype with its subtypes inside it, as draw.io's ER palette draws it, and a line
/// to it with a crow's foot.
const char* const kBarkerPage = R"er(<mxfile><diagram name="Barker"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="h" value="" vertex="1" parent="1" style="rounded=1;absoluteArcSize=1;html=1;arcSize=10;"><mxGeometry x="60" y="60" width="340" height="220" as="geometry"/></mxCell>
  <mxCell id="a" value="PARTY" vertex="1" parent="h" style="html=1;shape=mxgraph.er.anchor;whiteSpace=wrap;"><mxGeometry width="120" height="220" as="geometry"/></mxCell>
  <mxCell id="p" value="PERSON" vertex="1" parent="h" style="rounded=1;absoluteArcSize=1;html=1;arcSize=10;whiteSpace=wrap;points=[];strokeColor=inherit;fillColor=inherit;"><mxGeometry x="120" y="10" width="100" height="200" as="geometry"/></mxCell>
  <mxCell id="o" value="ORGANISATION" vertex="1" parent="h" style="rounded=1;absoluteArcSize=1;html=1;arcSize=10;whiteSpace=wrap;points=[];strokeColor=inherit;fillColor=inherit;"><mxGeometry x="230" y="10" width="100" height="200" as="geometry"/></mxCell>
  <mxCell id="acc" value="ACCOUNT" vertex="1" parent="1" style="rounded=1;arcSize=10;whiteSpace=wrap;html=1;"><mxGeometry x="600" y="140" width="140" height="60" as="geometry"/></mxCell>
  <mxCell id="held" value="held by" edge="1" parent="1" source="acc" target="h" style="edgeStyle=entityRelationEdgeStyle;endArrow=ERmandOne;startArrow=ERzeroToMany;"><mxGeometry relative="1" as="geometry"/></mxCell>
</root></mxGraphModel></diagram></mxfile>)er";
}  // namespace

TEST(Drawio, AChenPageIsDrawnInChensNotationWithItsAttributesWhereTheyWere) {
  const ImportResult r = import_drawio(kErPages);
  const View* chen = view_of(r.model, "Chen");
  const View* crow = view_of(r.model, "Crow");
  ASSERT_TRUE(chen && crow);
  // A page of Chen's diamonds and tied ellipses, and nothing of another notation, says it; a page
  // of tables does not.
  EXPECT_EQ(chen->notation, std::optional<std::string>("er:chen"));
  EXPECT_FALSE(crow->notation);
  // An attribute drawn outside its owner keeps its place, where Chen's notation draws it; a row
  // is placed by its table.
  const PinAtHint* ssn = pin_of(*chen, "STUDENT.Ssn");
  ASSERT_TRUE(ssn);
  EXPECT_EQ(std::tuple(ssn->x, ssn->y, ssn->width, ssn->height), std::tuple(0.0, 100.0, 100.0, 40.0));
  EXPECT_TRUE(pin_of(*chen, "STUDENT.Name.First"));
  EXPECT_FALSE(pin_of(*crow, "Customer.id"));
  EXPECT_TRUE(test::contains(dsl::print(r.model), "notation er:chen"));
}

TEST(Drawio, APageOfTwoNotationsGetsNone) {
  // A diamond beside a table, or beside a line straight between two entities (which Chen's
  // notation would draw a diamond on), says no one notation.
  for (const std::string& more :
       {table("t", "Order", {{"PK", "id"}}), vertex("c", "COURSE", "whiteSpace=wrap;", "1", 600) +
                                                 er_edge("ec", "e", "c", "endArrow=none;html=1;")}) {
    const std::string xml = drawio_page(vertex("e", "STUDENT", "whiteSpace=wrap;", "1", 0) +
                                        vertex("r", "ENROLS", "shape=rhombus;double=1;", "1", 300) +
                                        vertex("k", "Ssn", "ellipse;fontStyle=4;", "1", 0) +
                                        er_edge("er", "e", "r", "endArrow=none;html=1;") +
                                        er_edge("ek", "k", "e", "endArrow=none;html=1;") + more);
    const Model m = import_drawio(xml).model;
    ASSERT_EQ(kind_of(m, "ENROLS"), "er:relationship");
    ASSERT_EQ(kind_of(m, "STUDENT.Ssn"), "er:attribute");
    const View* main = view_of(m, "Main");
    ASSERT_TRUE(main) << more;
    EXPECT_FALSE(main->notation) << more;
    // Its attributes are rows of their entity, which places them: no pin.
    EXPECT_FALSE(pin_of(*main, "STUDENT.Ssn")) << more;
  }
}

TEST(Drawio, ReadsEersSpecializationCirclesAsCategorySets) {
  const ImportResult r = import_drawio(kEerPage);
  EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
  const Model& m = r.model;
  EXPECT_EQ(kind_of(m, "EMPLOYEE"), "er:entity");
  // The circle is the set, named for its supertype: its mark its facts, the discriminator on the
  // supertype's line its name.
  const Element* job = m.elements.find("EMPLOYEESet");
  ASSERT_TRUE(job);
  EXPECT_EQ(job->kind, "er:category");
  EXPECT_EQ(job->name, "JobType");
  EXPECT_TRUE(job->facts.empty());  // disjoint and partial: the kind's defaults
  // Each subtype's line runs to the supertype, in the set, with its value as its label; the
  // supertype's line is the set's stem, which the set draws.
  const Relationship* secr = line_of_kind(m, "SECRETARY", "EMPLOYEE", "er:subtype");
  ASSERT_TRUE(secr);
  EXPECT_EQ(secr->member_of, (std::vector<ElementId>{"EMPLOYEESet"}));
  EXPECT_EQ(secr->label, std::optional<std::string>("'Secr'"));
  EXPECT_TRUE(line_of_kind(m, "ENGINEER", "EMPLOYEE", "er:subtype"));  // drawn the other way round
  EXPECT_FALSE(relationship_between(m, "EMPLOYEE", "EMPLOYEESet"));
  for (const auto& l : m.relationships) EXPECT_NE(l.source.element, "EMPLOYEESet") << l.id;
  // The stems keep no draw.io cell, and the import says so.
  EXPECT_TRUE(noted(r, "4 line(s) that are a category set's stem")) << notes_of(r);
  // Overlapping; a subset mark says only that the line is a subtype's, and the import says so.
  const Element* part = m.elements.find("PARTSet");
  ASSERT_TRUE(part);
  EXPECT_TRUE(holds(part->facts, "overlap", "overlapping"));
  EXPECT_EQ(part->name, "PARTSet");  // a name not written, which the kind hides
  const Relationship* made = line_of_kind(m, "MANUFACTURED", "PART", "er:subtype");
  ASSERT_TRUE(made);
  EXPECT_FALSE(made->label);
  EXPECT_TRUE(noted(r, "1 subset mark(s) on a specialization's lines"));
  // A double line to the supertype: complete.
  const Element* accounts = m.elements.find("ACCOUNTSet");
  ASSERT_TRUE(accounts);
  EXPECT_TRUE(holds(accounts->facts, "complete"));
  ASSERT_TRUE(line_of_kind(m, "SAVINGS", "ACCOUNT", "er:subtype"));
  // A union: the one subtype's lines to each supertype, which share their source.
  ASSERT_TRUE(line_of_kind(m, "OWNER", "PERSON", "er:subtype"));
  const Relationship* bank = line_of_kind(m, "OWNER", "BANK", "er:subtype");
  ASSERT_TRUE(bank);
  EXPECT_EQ(bank->member_of, (std::vector<ElementId>{"OWNERSet"}));
  // EER is Chen's notation's, and the circles keep their places.
  const View* view = view_of(m, "EER");
  ASSERT_TRUE(view);
  EXPECT_EQ(view->notation, std::optional<std::string>("er:chen"));
  EXPECT_TRUE(pin_of(*view, "EMPLOYEESet"));
  // A subtype line goes to the circle as the set draws it, not by draw.io's route.
  for (const auto& h : view->hints) {
    if (const auto* route = std::get_if<RouteHint>(&h)) {
      EXPECT_NE(route->relationship, secr->id);
    }
  }
  // It reads back from the text.
  test::parse_clean(dsl::print(m));
}

namespace {

/// An EER page of one disjoint circle under EMPLOYEE, with SECRETARY and ENGINEER below it, its
/// lines' labels as given (`more` adds cells).
std::string eer_labels_page(const std::string& stem_label, const std::string& secr, const std::string& engr,
                            const std::string& more = {}) {
  return R"(<mxfile><diagram name="EER"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="emp" value="EMPLOYEE" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="130" y="40" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="c1" value="d" vertex="1" parent="1" style="ellipse;html=1;"><mxGeometry x="175" y="170" width="30" height="30" as="geometry"/></mxCell>
  <mxCell id="sec" value="SECRETARY" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="40" y="300" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="eng" value="ENGINEER" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="220" y="300" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="l1" value=")" + stem_label + R"(" edge="1" parent="1" source="emp" target="c1" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l2" value=")" + secr + R"(" edge="1" parent="1" source="c1" target="sec" style="endArrow=none;html=1;"><mxGeometry x="0.9" relative="1" as="geometry"/></mxCell>
  <mxCell id="l3" value=")" + engr + R"(" edge="1" parent="1" source="eng" target="c1" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  )" + more + R"(
</root></mxGraphModel></diagram></mxfile>)";
}

/// A label on the edge `edge`, at `along` (-1 its source, 1 its target).
std::string edge_label(const std::string& id, const std::string& edge, const std::string& text, double along) {
  return "<mxCell id=\"" + id + "\" value=\"" + text + "\" vertex=\"1\" connectable=\"0\" parent=\"" + edge +
         "\" style=\"edgeLabel;html=1;\"><mxGeometry x=\"" + js_number_string(along) +
         "\" relative=\"1\" as=\"geometry\"><mxPoint as=\"offset\"/></mxGeometry></mxCell>";
}

}  // namespace

TEST(Drawio, KeepsTheLabelsOnASpecializationsLines) {
  // A subtype line's own label at an end, a label of its own at an end, and a label on the stem
  // besides the discriminator.
  const ImportResult r = import_drawio(eer_labels_page(
      "JobType", "'Secr'", "", edge_label("e1", "l3", "'Engr'", -0.9) + edge_label("e2", "l1", "by title", 0)));
  EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
  const Model& m = r.model;
  const Relationship* secr = line_of_kind(m, "SECRETARY", "EMPLOYEE", "er:subtype");
  const Relationship* engr = line_of_kind(m, "ENGINEER", "EMPLOYEE", "er:subtype");
  ASSERT_TRUE(secr && engr);
  EXPECT_EQ(secr->label, std::optional<std::string>("'Secr'"));
  EXPECT_EQ(engr->label, std::optional<std::string>("'Engr'"));
  // A spot along draw.io's line says nothing of the line the set draws.
  for (const Relationship* l : {secr, engr}) EXPECT_FALSE(l->style && l->style->find("labelAt")) << l->id;
  const Element* set = m.elements.find("EMPLOYEESet");
  ASSERT_TRUE(set);
  EXPECT_EQ(set->name, "JobType");
  EXPECT_EQ(set->description, std::optional<std::string>("by title"));
  EXPECT_TRUE(noted(r, "became their set's description")) << notes_of(r);
  // A subset mark at an end or along the line is no label; a cup on a line is one (only a circle's cup is a union).
  const ImportResult marks = import_drawio(eer_labels_page(
      "", "&#8834;", "&#8746;", edge_label("e1", "l3", "&#8835;", 0.9) + edge_label("e2", "l3", "&#8834;", 0)));
  const Relationship* marked = line_of_kind(marks.model, "SECRETARY", "EMPLOYEE", "er:subtype");
  const Relationship* cup = line_of_kind(marks.model, "ENGINEER", "EMPLOYEE", "er:subtype");
  ASSERT_TRUE(marked && cup);
  EXPECT_FALSE(marked->label);
  EXPECT_EQ(cup->label, std::optional<std::string>("∪"));
  EXPECT_TRUE(noted(marks, "3 subset mark(s) on a specialization's lines")) << notes_of(marks);
}

TEST(Drawio, AStemsLabelAlongItIsTheDiscriminatorWhenItHasNoneOfItsOwn) {
  const ImportResult r = import_drawio(eer_labels_page("", "", "", edge_label("e1", "l1", "JobType", 0)));
  const Element* set = r.model.elements.find("EMPLOYEESet");
  ASSERT_TRUE(set);
  EXPECT_EQ(set->name, "JobType");
  EXPECT_FALSE(set->description);
  EXPECT_FALSE(noted(r, "became their set's description")) << notes_of(r);
  // The first label along it, and a subset mark is none: the import counts it.
  const ImportResult more = import_drawio(eer_labels_page(
      "", "", "",
      edge_label("e1", "l1", "&#8834;", -0.2) + edge_label("e2", "l1", "JobType", 0) +
          edge_label("e3", "l1", "by title", 0.2)));
  const Element* titled = more.model.elements.find("EMPLOYEESet");
  ASSERT_TRUE(titled);
  EXPECT_EQ(titled->name, "JobType");
  EXPECT_EQ(titled->description, std::optional<std::string>("by title"));
  EXPECT_TRUE(noted(more, "1 subset mark(s)")) << notes_of(more);
  // A subset mark as the stem's own label is counted too, and leaves the label along it the name.
  const ImportResult marked = import_drawio(eer_labels_page("&#8834;", "", "", edge_label("e1", "l1", "JobType", 0)));
  const Element* named = marked.model.elements.find("EMPLOYEESet");
  ASSERT_TRUE(named);
  EXPECT_EQ(named->name, "JobType");
  EXPECT_TRUE(noted(marked, "1 subset mark(s)")) << notes_of(marked);
}

TEST(Drawio, TellsASpecializationCircleByItsLinesAndPlace) {
  // A lettered circle between boxes is a flowchart's connector, or a state, unless its lines are
  // plain and it has one box above it and others below (a union: the other way round).
  auto page = [](const std::string& mark, const std::string& line_style, double sub_y) {
    return drawio_page(vertex("sup", "A", "whiteSpace=wrap;html=1;", 0, 0, 120, 50) +
                       vertex("c", mark, "ellipse;html=1;", 45, 100, 30, 30) +
                       vertex("s1", "B", "whiteSpace=wrap;html=1;", 0, sub_y, 120, 50) +
                       vertex("s2", "C", "whiteSpace=wrap;html=1;", 200, sub_y, 120, 50) +
                       er_edge("l1", "sup", "c", line_style) + er_edge("l2", "c", "s1", line_style) +
                       er_edge("l3", "c", "s2", line_style));
  };
  EXPECT_EQ(kind_of(import_drawio(page("d", "endArrow=none;", 200)).model, "A"), "er:entity");
  EXPECT_EQ(kind_of(import_drawio(page("o", "endArrow=none;", 200)).model, "A"), "er:entity");
  EXPECT_NE(kind_of(import_drawio(page("d", "html=1;", 200)).model, "A"), "er:entity");  // arrowheads
  EXPECT_NE(kind_of(import_drawio(page("X", "endArrow=none;", 200)).model, "A"), "er:entity");  // no mark
  EXPECT_NE(kind_of(import_drawio(page("U", "endArrow=none;", 200)).model, "A"), "er:entity");  // a union: one below
  EXPECT_NE(kind_of(import_drawio(page("d", "endArrow=none;", 90)).model, "A"), "er:entity");  // beside it
  const Model sideways = import_drawio(page("d", "endArrow=none;", 90)).model;
  EXPECT_FALSE(sideways.libraries && !sideways.libraries->empty());
}

TEST(Drawio, ALetteredCircleBesideAnotherLibrarysShapesIsNoSpecialization) {
  // A circle marked d between plain boxes, with something of another library's on the page: an
  // org chart's photo, a picture box under the circle, a swimlane. None is EER's.
  auto page = [](const std::string& sub_style, const std::string& more) {
    return drawio_page(vertex("sup", "A", "whiteSpace=wrap;html=1;", 0, 0, 120, 50) +
                       vertex("c", "d", "ellipse;html=1;", 45, 100, 30, 30) +
                       vertex("s1", "B", sub_style, 0, 200, 120, 50) +
                       vertex("s2", "C", "whiteSpace=wrap;html=1;", 200, 200, 120, 50) +
                       er_edge("l1", "sup", "c", "endArrow=none;") + er_edge("l2", "c", "s1", "endArrow=none;") +
                       er_edge("l3", "c", "s2", "endArrow=none;") + more);
  };
  const std::string plain = "whiteSpace=wrap;html=1;";
  EXPECT_EQ(kind_of(import_drawio(page(plain, "")).model, "ASet"), "er:category");  // the page alone is EER
  // A general shape (a note) is no other library's.
  EXPECT_EQ(kind_of(import_drawio(page(plain, vertex("n", "Note", "shape=note;whiteSpace=wrap;", 400, 0, 80, 60)))
                        .model,
                    "ASet"),
            "er:category");
  for (const auto& [sub, more] : std::vector<std::pair<std::string, std::string>>{
           {plain, vertex("photo", "Ann", "shape=image;image=data:image/png,x;", 400, 0, 60, 60)},
           {"label;image=data:image/png,x;whiteSpace=wrap;html=1;", ""},
           {plain, vertex("lane", "Team", "swimlane;startSize=20;", 400, 0, 200, 200)},
           // A flowchart: a process and a decision.
           {plain, vertex("start", "Start", "shape=process;whiteSpace=wrap;html=1;", 400, 0, 120, 50) +
                       vertex("dec", "Ok?", "rhombus;whiteSpace=wrap;html=1;", 400, 100, 120, 60) +
                       er_edge("a1", "start", "dec", "endArrow=classic;html=1;")}}) {
    const Model m = import_drawio(page(sub, more)).model;
    for (const auto& e : m.elements) EXPECT_FALSE(e.kind.starts_with("er:")) << e.id << " " << sub << more;
  }
}

TEST(Drawio, ReadsBarkersNestedSubtypesAsSubtypeLines) {
  const ImportResult r = import_drawio(kBarkerPage);
  EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
  const Model& m = r.model;
  // The box is the supertype, named by its anchor, which is no element of its own.
  const Element* party = m.elements.find("PARTY");
  ASSERT_TRUE(party);
  EXPECT_EQ(party->kind, "er:entity");
  const std::string* party_cell = party->properties.find("drawio.id");
  ASSERT_TRUE(party_cell);
  EXPECT_EQ(*party_cell, "h");
  for (const auto& e : m.elements) {
    const std::string* cell = e.properties.find("drawio.id");
    EXPECT_FALSE(cell && *cell == "a") << e.id;
  }
  EXPECT_TRUE(noted(r, "1 Barker supertype name(s)")) << notes_of(r);
  const View* barker = view_of(m, "Barker");
  ASSERT_TRUE(barker);
  // Nothing of where the anchor sat is written into the model; the renderer finds the name room.
  for (const char* k : {"spacingLeft", "spacingRight", "verticalAlign"})
    EXPECT_FALSE(party->style && party->style->find(k)) << k;
  // Each subtype is an entity beside its supertype, with a subtype line to it; Barker's notation
  // draws it inside again.
  for (const char* sub : {"PERSON", "ORGANISATION"}) {
    const Element* e = m.elements.find(sub);
    ASSERT_TRUE(e) << sub;
    EXPECT_EQ(e->kind, "er:entity") << sub;
    EXPECT_FALSE(e->parent) << sub;
    EXPECT_TRUE(line_of_kind(m, sub, "PARTY", "er:subtype")) << sub;
    // draw.io's `inherit` is the container's colour, here its default: no colour of its own.
    EXPECT_FALSE(e->style && (e->style->find("fill") || e->style->find("stroke"))) << sub;
    EXPECT_TRUE(pin_of(*barker, sub)) << sub;
  }
  const Relationship* held = relationship_between(m, "ACCOUNT", "PARTY");
  ASSERT_TRUE(held);
  EXPECT_EQ(held->kind, std::optional<std::string>("er:relates"));
  EXPECT_EQ(barker->notation, std::optional<std::string>("er:barker"));
  EXPECT_FALSE(test::contains(dsl::print(m), "inherit\"")) << dsl::print(m);
  // Barker's notation draws them inside it, without their lines.
  const LibraryArt library_art = test::builtin_art(m);
  auto drawn = test::ok(resolve_view(m, "Barker", kind_bases(library_art.kinds)));
  draw_in_notation(drawn, notation_art(library_art, drawn.view.notation));
  for (const auto& e : drawn.elements) {
    if (e.id == "PERSON" || e.id == "ORGANISATION") {
      EXPECT_EQ(e.parent, std::optional<std::string>("PARTY")) << e.id;
    }
  }
  for (const auto& l : drawn.relationships) EXPECT_NE(l.kind, std::optional<std::string>("er:subtype")) << l.id;
}

TEST(Drawio, ReadsBarkersSupertypesNestedInOthers) {
  // ORGANISATION is PARTY's subtype and COMPANY's and AGENCY's supertype.
  const std::string box = "rounded=1;arcSize=10;whiteSpace=wrap;html=1;";
  const std::string anchor = "html=1;shape=mxgraph.er.anchor;whiteSpace=wrap;";
  const ImportResult r = import_drawio(drawio_page(
      vertex("h", "", box, 0, 0, 600, 300) + vertex("a", "PARTY", anchor, 0, 0, 100, 300, "h") +
      vertex("p", "PERSON", box, 110, 20, 120, 260, "h") + vertex("o", "", box, 250, 20, 330, 260, "h") +
      vertex("oa", "ORGANISATION", anchor, 0, 0, 110, 260, "o") + vertex("c", "COMPANY", box, 110, 20, 90, 220, "o") +
      vertex("g", "AGENCY", box, 220, 20, 90, 220, "o")));
  EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
  const Model& m = r.model;
  for (const char* id : {"PARTY", "PERSON", "ORGANISATION", "COMPANY", "AGENCY"}) {
    const Element* e = m.elements.find(id);
    ASSERT_TRUE(e) << id;
    EXPECT_EQ(e->kind, "er:entity") << id;
    EXPECT_FALSE(e->parent) << id;
  }
  EXPECT_TRUE(line_of_kind(m, "PERSON", "PARTY", "er:subtype"));
  EXPECT_TRUE(line_of_kind(m, "ORGANISATION", "PARTY", "er:subtype"));
  EXPECT_TRUE(line_of_kind(m, "COMPANY", "ORGANISATION", "er:subtype"));
  EXPECT_TRUE(line_of_kind(m, "AGENCY", "ORGANISATION", "er:subtype"));
  const View* main = view_of(m, "Main");
  ASSERT_TRUE(main);
  EXPECT_EQ(main->notation, std::optional<std::string>("er:barker"));
  EXPECT_TRUE(noted(r, "2 Barker supertype name(s)")) << notes_of(r);
}

TEST(Drawio, ABoxInsideItselfIsNoBarkerSupertype) {
  // Two anchored boxes, each the other's parent: neither is read as a supertype, and the import
  // ends.
  const std::string box = "rounded=1;whiteSpace=wrap;html=1;";
  const std::string anchor = "html=1;shape=mxgraph.er.anchor;";
  const ImportResult r = import_drawio(drawio_page(
      vertex("x", "", box, 0, 0, 300, 200, "y") + vertex("xa", "X", anchor, 0, 0, 80, 200, "x") +
      vertex("y", "", box, 0, 0, 300, 200, "x") + vertex("ya", "Y", anchor, 0, 0, 80, 200, "y") +
      vertex("s", "S", box, 100, 20, 80, 100, "x")));
  for (const auto& e : r.model.elements) EXPECT_NE(e.kind, "er:entity") << e.id;
}

TEST(Drawio, BarkersSupertypeNameIsDrawnClearOfItsSubtypes) {
  // In the page as drawn, and laid out.
  const std::string source = dsl::print(import_drawio(kBarkerPage).model) +
                             "\nview Layered {\n  include *\n  notation er:barker\n}\n";
  const Model m = test::parse_clean(source).model;
  for (const char* view : {"Barker", "Layered"}) {
    const std::string svg = test::render_with_libraries(m, view);
    const Geometry g = test::layout_with_libraries(m, view);
    const auto name = test::text_box(svg, "PARTY", 5);
    ASSERT_TRUE(name) << view << svg;
    const Box* party = g.nodes.find("PARTY");
    ASSERT_TRUE(party) << view;
    EXPECT_TRUE(within(*name, *party)) << view << " " << name->x << "," << name->y;
    for (const char* sub : {"PERSON", "ORGANISATION"}) {
      const Box* b = g.nodes.find(sub);
      ASSERT_TRUE(b) << view << sub;
      EXPECT_FALSE(overlaps(*name, *b)) << view << " " << sub << " " << name->x << "," << name->y;
    }
  }
}

TEST(Drawio, AnInheritedColourIsItsContainers) {
  const Model m = import_drawio(drawio_page(
                                    vertex("box", "Box", "fillColor=#dae8fc;strokeColor=#6c8ebf;", 0, 0, 200, 100) +
                                    vertex("in", "In", "fillColor=inherit;strokeColor=inherit;fontColor=inherit;", 10, 10, 50, 30, "box")))
                      .model;
  const Element* in = m.elements.find("Box.In");
  ASSERT_TRUE(in && in->style);
  EXPECT_EQ(in->style->find("fill") ? *in->style->find("fill") : "", "#dae8fc");
  EXPECT_EQ(in->style->find("stroke") ? *in->style->find("stroke") : "", "#6c8ebf");
  EXPECT_FALSE(in->style->find("fontColor"));  // the container has none of its own
}

TEST(Drawio, AnInheritedColourComesThroughContainersThatInheritIt) {
  const Model m =
      import_drawio(drawio_page(vertex("box", "Box", "fillColor=#dae8fc;", 0, 0, 300, 200) +
                                vertex("mid", "Mid", "fillColor=inherit;", 10, 10, 200, 150, "box") +
                                vertex("in", "In", "fillColor=inherit;", 10, 10, 50, 30, "mid")))
          .model;
  for (const char* id : {"Box.Mid", "Box.Mid.In"}) {
    const Element* e = m.elements.find(id);
    ASSERT_TRUE(e && e->style) << id;
    EXPECT_EQ(e->style->find("fill") ? *e->style->find("fill") : "", "#dae8fc") << id;
  }
}

TEST(Drawio, AnImportedEntityRelationPagePrintsItsFacts) {
  const Model m = import_drawio(kErPages).model;
  const std::string text = dsl::print(m);
  // The facts print; the key column's text stays only where it says more than they do (a
  // numbered foreign key), and a fontStyle only where it is more than the key row's look.
  EXPECT_TRUE(test::contains(text, "key true")) << text;
  EXPECT_TRUE(test::contains(text, "foreign true")) << text;
  EXPECT_TRUE(test::contains(text, R"(alternate "AK1")")) << text;
  EXPECT_TRUE(test::contains(text, R"(prop "drawio.key" "PK,FK1")")) << text;
  EXPECT_FALSE(test::contains(text, R"(prop "drawio.key" "AK1")")) << text;
  EXPECT_FALSE(test::contains(text, R"(prop "drawio.key" "PK")")) << text;
  EXPECT_FALSE(test::contains(text, "fontStyle=5")) << text;
  EXPECT_FALSE(test::contains(text, R"(style "fontStyle=20")")) << text;  // a partial key's dotted underline: its fact's
  // An er line or element whose look is all its kind's prints no empty style.
  for (std::size_t start = 0; start < text.size();) {
    const std::size_t end = std::min(text.find('\n', start), text.size());
    const std::string line = text.substr(start, end - start);
    if (test::contains(line, "-[er:") || test::contains(line, "= er:")) {
      EXPECT_FALSE(test::contains(line, "style \"\"")) << line;
    }
    start = end + 1;
  }
  // And they come back from the text, which the draw.io export writes back as the key column.
  const Model back = test::parse_clean(text).model;
  const Geometry g = test::layout_with_libraries(back, "Crow");
  const std::string exported = export_drawio(back, {DrawioPage{"Crow", g.nodes, g.edges}}, test::builtin_art(back));
  EXPECT_TRUE(test::contains(exported, R"(value="PK,FK1")")) << exported;
  EXPECT_TRUE(test::contains(exported, R"(value="AK1")")) << exported;  // from the fact
  const Model again = import_drawio(exported).model;
  ASSERT_TRUE(again.elements.find("Customer.id"));
  EXPECT_TRUE(holds(again.elements.find("Customer.id")->facts, "key"));
  EXPECT_EQ(dsl::print(again).find("fontStyle=4\""), std::string::npos);  // no underline of its own
}

namespace {
/// The draw.io cell `id` of `xml`, from its `<mxCell` to the end of its line.
std::string cell_text(const std::string& xml, std::string_view id) {
  const std::size_t at = xml.find("id=\"" + std::string(id) + "\"");
  if (at == std::string::npos) return {};
  const std::size_t start = xml.rfind('<', at);
  return xml.substr(start, xml.find('\n', at) - start);
}

/// `m` with element `id`'s facts replaced by `facts`.
void set_facts(Model& m, const std::string& id, Facts facts) {
  Element edited = *m.elements.find(id);
  edited.facts = std::move(facts);
  m.elements.set(std::string(id), std::move(edited));
}

/// `m` exported as draw.io, view `view` laid out with the built-in libraries (export_page).
std::string export_view(const Model& m, const std::string& view) { return export_page(m, view); }
}  // namespace

TEST(Drawio, AnErRowsEditedFactsWinOverItsKeptKeyText) {
  Model m = import_drawio(kErPages).model;
  ASSERT_EQ(*m.elements.find("Order.customer_id")->properties.find("drawio.key"), "PK,FK1");
  // Unedited, draw.io's numbered text goes back.
  EXPECT_TRUE(test::contains(cell_text(export_view(m, "Crow"), "or1-key"), R"(value="PK,FK1")"));
  // Without the foreign key, the facts' marks go back, and the key does not come back.
  set_facts(m, "Order.customer_id", {Fact{"key", {"true"}, FactValueKind::Word}});
  std::string exported = export_view(m, "Crow");
  EXPECT_TRUE(test::contains(cell_text(exported, "or1-key"), R"(value="PK")")) << exported;
  Model again = import_drawio(exported).model;
  EXPECT_TRUE(holds(again.elements.find("Order.customer_id")->facts, "key"));
  EXPECT_FALSE(holds(again.elements.find("Order.customer_id")->facts, "foreign"));
  // Without the key: a foreign key alone, its name not underlined, still numbered as draw.io had it.
  set_facts(m, "Order.customer_id", {Fact{"foreign", {"true"}, FactValueKind::Word}});
  exported = export_view(m, "Crow");
  EXPECT_TRUE(test::contains(cell_text(exported, "or1-key"), R"(value="FK1")")) << exported;
  EXPECT_FALSE(test::contains(cell_text(exported, "or1-name"), "fontStyle")) << exported;
  again = import_drawio(exported).model;
  EXPECT_FALSE(holds(again.elements.find("Order.customer_id")->facts, "key"));
  EXPECT_TRUE(holds(again.elements.find("Order.customer_id")->facts, "foreign"));
  // A key added to a row: its mark, and the key row's bold underline on its name.
  set_facts(m, "Customer.email",
            {Fact{"alternate", {"AK1"}, FactValueKind::Text}, Fact{"key", {"true"}, FactValueKind::Word}});
  exported = export_view(m, "Crow");
  EXPECT_TRUE(test::contains(cell_text(exported, "cr2-key"), R"(value="PK,AK1")")) << exported;
  EXPECT_TRUE(test::contains(cell_text(exported, "cr2-name"), "fontStyle=5;")) << exported;
  again = import_drawio(exported).model;
  EXPECT_TRUE(holds(again.elements.find("Customer.email")->facts, "key"));
  EXPECT_TRUE(holds(again.elements.find("Customer.email")->facts, "alternate", "AK1"));
}

TEST(Drawio, AnErRowsKeptKeyTextGoesBackWhileItSaysItsFacts) {
  // Key column texts in other spellings than the marks the kind draws, and a key row underlined
  // but not bold.
  std::string pages = kErPages;
  auto replace = [&](std::string_view from, std::string_view to) {
    const std::size_t at = pages.find(from);
    ASSERT_NE(at, std::string::npos) << from;
    pages.replace(at, from.size(), to);
  };
  replace(R"(value="PK,FK1")", R"(value="FK1,FK2")");
  replace(R"(id="cr2k" value="AK1")", R"(id="cr2k" value="FK1,AK1")");
  replace("align=left;fontStyle=5;", "align=left;fontStyle=4;");
  // A row of one cell, its name underlined: no key column, a plain underline its own.
  replace(R"(<mxCell id="ord")",
          R"(<mxCell id="or2" value="" vertex="1" parent="ord" style="shape=tableRow;horizontal=0;startSize=0;">)"
          R"(<mxGeometry y="60" width="200" height="30" as="geometry"/></mxCell>)"
          R"(<mxCell id="or2n" value="note" vertex="1" parent="or2" style="shape=partialRectangle;connectable=0;fontStyle=4;">)"
          R"(<mxGeometry width="200" height="30" as="geometry"/></mxCell>)"
          R"(<mxCell id="or3" value="" vertex="1" parent="ord" style="shape=tableRow;horizontal=0;startSize=0;">)"
          R"(<mxGeometry y="90" width="200" height="30" as="geometry"/></mxCell>)"
          R"(<mxCell id="or3n" value="code" vertex="1" parent="or3" style="shape=partialRectangle;connectable=0;fontStyle=5;">)"
          R"(<mxGeometry width="200" height="30" as="geometry"/></mxCell><mxCell id="ord")");
  Model m = import_drawio(pages).model;
  EXPECT_EQ(*m.elements.find("Order.customer_id")->properties.find("drawio.key"), "FK1,FK2");
  EXPECT_EQ(*m.elements.find("Customer.email")->properties.find("drawio.key"), "FK1,AK1");
  const Element& id = *m.elements.find("Customer.id");
  ASSERT_TRUE(id.style && id.style->find("fontStyle"));
  EXPECT_EQ(*id.style->find("fontStyle"), "4");  // not the palette's key row: its own
  std::string exported = export_view(m, "Crow");
  EXPECT_TRUE(test::contains(cell_text(exported, "or1-key"), R"(value="FK1,FK2")")) << exported;
  EXPECT_TRUE(test::contains(cell_text(exported, "cr2-key"), R"(value="FK1,AK1")")) << exported;
  EXPECT_TRUE(test::contains(cell_text(exported, "cr1-name"), "fontStyle=4;")) << exported;
  const Element* note = cell(m, "or2");
  ASSERT_TRUE(note && note->style && note->style->find("fontStyle"));
  EXPECT_EQ(*note->style->find("fontStyle"), "4");
  EXPECT_TRUE(test::contains(cell_text(exported, "or2-name"), "fontStyle=4;")) << exported;
  // A one-cell row in the palette's key row look: a key, its look all the kind's, written back.
  const Element* code = cell(m, "or3");
  ASSERT_TRUE(code);
  EXPECT_TRUE(holds(code->facts, "key"));
  EXPECT_FALSE(code->style) << dsl::print(m);
  EXPECT_TRUE(test::contains(cell_text(exported, "or3-name"), "fontStyle=5;")) << exported;
  // A key added to the row: its mark, beside the numbered foreign keys.
  Element row = *m.elements.find("Order.customer_id");
  row.facts.push_back(Fact{"key", {"true"}, FactValueKind::Word});
  m.elements.set(std::string("Order.customer_id"), std::move(row));
  exported = export_view(m, "Crow");
  EXPECT_TRUE(test::contains(cell_text(exported, "or1-key"), R"(value="PK,FK1,FK2")")) << exported;
}

TEST(Drawio, AnErRowsDottedUnderlineIsAPartialKey) {
  // A row whose key column says `PK` and whose name has a dotted underline too, bold as draw.io's
  // key row: a partial key, its look all the kind's. And a text cell in a table, read as an
  // attribute by nested(), with a dotted underline.
  std::string pages = kErPages;
  auto replace = [&](std::string_view from, std::string_view to) {
    const std::size_t at = pages.find(from);
    ASSERT_NE(at, std::string::npos) << from;
    pages.replace(at, from.size(), to);
  };
  replace("align=left;fontStyle=5;", "align=left;fontStyle=21;");
  replace(R"(<mxCell id="ord")",
          R"(<mxCell id="cx" value="nickname" vertex="1" parent="cust" style="text;fontStyle=20;">)"
          R"(<mxGeometry y="90" width="200" height="30" as="geometry"/></mxCell><mxCell id="ord")");
  // A row whose key column says only `FK`, its name underlined dotted and bold: a partial key
  // that is a foreign key.
  replace(R"(id="cr2k" value="AK1")", R"(id="cr2k" value="FK")");
  replace(R"(value="email" vertex="1" parent="cr2" style="shape=partialRectangle;connectable=0;fillColor=none;")",
          R"(value="email" vertex="1" parent="cr2" style="shape=partialRectangle;connectable=0;fillColor=none;fontStyle=21;")");
  Model m = import_drawio(pages).model;
  const Element& email = *m.elements.find("Customer.email");
  EXPECT_TRUE(holds(email.facts, "partial"));
  EXPECT_TRUE(holds(email.facts, "foreign"));
  EXPECT_FALSE(holds(email.facts, "key"));
  EXPECT_FALSE(email.style && email.style->find("fontStyle"));
  const Element& id = *m.elements.find("Customer.id");
  EXPECT_TRUE(holds(id.facts, "partial"));
  EXPECT_FALSE(holds(id.facts, "key"));
  EXPECT_FALSE(id.style && id.style->find("fontStyle"));
  const Element* nick = cell(m, "cx");
  ASSERT_TRUE(nick);
  EXPECT_TRUE(holds(nick->facts, "partial"));
  EXPECT_FALSE(holds(nick->facts, "key"));
  // A key made partial comes back partial, with no style of its own.
  m = import_drawio(kErPages).model;
  set_facts(m, "Customer.id", {Fact{"partial", {"true"}, FactValueKind::Word}});
  const std::string exported = export_view(m, "Crow");
  EXPECT_TRUE(test::contains(cell_text(exported, "cr1-name"), "fontStyle=21;")) << exported;
  const Model again = import_drawio(exported).model;
  const Element& back = *again.elements.find("Customer.id");
  EXPECT_TRUE(holds(back.facts, "partial"));
  EXPECT_FALSE(holds(back.facts, "key"));
  EXPECT_FALSE(back.style) << dsl::print(again);
}

TEST(Drawio, AListItemsDashesAreItsDerivedFactBothWays) {
  // A List item with dashes is derived, the dashes the kind's.
  std::string pages = kErPages;
  const std::string from = R"(parent="sup" style="text;strokeColor=none;fillColor=none;")";
  const std::size_t at = pages.find(from);
  ASSERT_NE(at, std::string::npos);
  pages.replace(at, from.size(), R"(parent="sup" style="text;strokeColor=none;fillColor=none;dashed=1;")");
  // And a dashed text cell nested in a table, which nested() reads.
  const std::size_t ord = pages.find(R"(<mxCell id="ord")");
  ASSERT_NE(ord, std::string::npos);
  pages.insert(ord, R"(<mxCell id="cy" value="age" vertex="1" parent="cust" style="text;dashed=1;">)"
                    R"(<mxGeometry y="90" width="200" height="30" as="geometry"/></mxCell>)");
  const Model imported = import_drawio(pages).model;
  const Element* dashed = cell(imported, "sup1");
  ASSERT_TRUE(dashed);
  EXPECT_TRUE(holds(dashed->facts, "derived"));
  EXPECT_FALSE(dashed->style && dashed->style->find("dashed"));
  const Element* nested = cell(imported, "cy");
  ASSERT_TRUE(nested);
  EXPECT_EQ(nested->kind, "er:attribute");
  EXPECT_TRUE(holds(nested->facts, "derived"));
  EXPECT_FALSE(nested->style && nested->style->find("dashed"));
  // One made derived exports dashed and comes back derived, with no style of its own.
  Model m = import_drawio(kErPages).model;
  const std::string id = cell(m, "sup1")->id;
  set_facts(m, id, {Fact{"derived", {"true"}, FactValueKind::Word}});
  const std::string exported = export_view(m, "Crow");
  EXPECT_TRUE(test::contains(cell_text(exported, "sup1"), "dashed=1;")) << exported;
  const Model again = import_drawio(exported).model;
  const Element* back = cell(again, "sup1");
  ASSERT_TRUE(back);
  EXPECT_TRUE(holds(back->facts, "derived"));
  EXPECT_FALSE(back->style) << dsl::print(again);
}

TEST(Drawio, AChenAttributesFactLooksAreTheKinds) {
  const Model m = import_drawio(kErPages).model;
  // A derived attribute's dashes and a partial key's dotted underline are their facts' looks.
  const Element* age = cell(m, "age");
  const Element* pk = cell(m, "pk");
  ASSERT_TRUE(age && pk);
  EXPECT_TRUE(holds(age->facts, "derived"));
  EXPECT_FALSE(age->style && age->style->find("dashed"));
  EXPECT_TRUE(holds(pk->facts, "partial"));
  EXPECT_FALSE(pk->style && pk->style->find("fontStyle"));
  // An own style over them wins on export: dashes on an attribute that is not derived.
  Model edited = m;
  Element nm = *cell(edited, "nm");
  nm.style.emplace();
  nm.style->set("dashed", "1");
  std::string id = nm.id;
  edited.elements.set(std::move(id), std::move(nm));
  const std::string exported = export_view(edited, "Chen");
  EXPECT_TRUE(test::contains(cell_text(exported, "nm"), "dashed=1;")) << exported;
  EXPECT_TRUE(test::contains(cell_text(exported, "age"), "dashed=1;")) << exported;
  EXPECT_TRUE(test::contains(cell_text(exported, "pk"), "fontStyle=20;")) << exported;
}

namespace {
/// A crow's foot page of `n` tables of three rows (a key, a numbered foreign key, a plain one),
/// each table's foreign key row joined to the one before.
std::string er_tables(int n) {
  std::string cells;
  for (int i = 0; i < n; ++i) {
    const std::string t = "t" + std::to_string(i);
    cells += R"(<mxCell id=")" + t + R"(" value="T)" + std::to_string(i) +
             R"(" vertex="1" parent="1" style="shape=table;startSize=30;container=1;childLayout=tableLayout;html=1;">)" +
             R"(<mxGeometry x=")" + std::to_string(250 * i) + R"(" y="0" width="200" height="120" as="geometry"/></mxCell>)";
    const std::array<std::pair<const char*, const char*>, 3> rows{
        {{"PK", "id"}, {"FK1", "parent_id"}, {"", "name"}}};
    for (std::size_t r = 0; r < rows.size(); ++r) {
      const std::string row = t + "r" + std::to_string(r);
      cells += R"(<mxCell id=")" + row + R"(" value="" vertex="1" parent=")" + t +
               R"(" style="shape=tableRow;horizontal=0;startSize=0;fillColor=none;"><mxGeometry y=")" +
               std::to_string(30 + 30 * r) + R"(" width="200" height="30" as="geometry"/></mxCell>)" +
               R"(<mxCell id=")" + row + R"(k" value=")" + rows[r].first + R"(" vertex="1" parent=")" + row +
               R"(" style="shape=partialRectangle;connectable=0;fontStyle=1;"><mxGeometry width="40" height="30" as="geometry"/></mxCell>)" +
               R"(<mxCell id=")" + row + R"(n" value=")" + rows[r].second + R"(" vertex="1" parent=")" + row +
               R"(" style="shape=partialRectangle;connectable=0;align=left;"><mxGeometry x="40" width="160" height="30" as="geometry"/></mxCell>)";
    }
    if (i > 0)
      cells += R"(<mxCell id="e)" + std::to_string(i) + R"(" edge="1" parent="1" source=")" + t + R"(r1" target="t)" +
               std::to_string(i - 1) +
               R"(r0" style="edgeStyle=entityRelationEdgeStyle;endArrow=ERmandOne;startArrow=ERmany;"><mxGeometry relative="1" as="geometry"/></mxCell>)";
  }
  return R"(<mxfile><diagram name="Crow"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>)" + cells +
         "</root></mxGraphModel></diagram></mxfile>";
}

}  // namespace

namespace {

const char* const kBpmnTask =
    "shape=mxgraph.bpmn.task2;whiteSpace=wrap;rectStyle=rounded;size=10;html=1;container=1;expand=0;collapsible=0;";
std::string bpmn_event(const std::string& outline, const std::string& symbol) {
  return "shape=mxgraph.bpmn.event;html=1;verticalLabelPosition=bottom;verticalAlign=top;align=center;"
         "perimeter=ellipsePerimeter;outlineConnect=0;aspect=fixed;outline=" +
         outline + ";symbol=" + symbol + ";";
}
const char* const kBpmnFlow = "edgeStyle=elbowEdgeStyle;html=1;endArrow=block;endFill=1;";

/// The fact called `name` of an element or a line, as its values.
std::vector<std::string> fact_of(const Facts& facts, std::string_view name) {
  const Fact* f = find_fact(facts, name);
  return f ? f->values : std::vector<std::string>{};
}

}  // namespace

// Four times the tables should take about four times as long to import and to export; sixteen
// would be quadratic. The bound leaves room for noise and sanitizers.
TEST(Cost, ErTablesImportAndExportInLinearTime) {
  {
    const Model few = import_drawio(er_tables(3)).model;
    ASSERT_TRUE(few.elements.find("T1.parent_id"));
    EXPECT_TRUE(holds(few.elements.find("T1.parent_id")->facts, "foreign"));
  }
  struct Timed {
    double import = 0, export_ = 0;
  };
  auto timed = [](int n) {
    const std::string text = er_tables(n);
    const Model m = import_drawio(text).model;
    const Geometry g = test::layout_with_libraries(m, "Crow");
    const LibraryArt art = test::builtin_art(m);
    Timed t;
    t.import = test::fastest_seconds([&] { EXPECT_FALSE(import_drawio(text).model.elements.empty()); });
    t.export_ = test::fastest_seconds([&] { EXPECT_FALSE(export_drawio(m, {DrawioPage{"Crow", g.nodes, g.edges}}, art).empty()); });
    return t;
  };
  const Timed small = timed(50), large = timed(200);
  EXPECT_LT(large.import, 9 * small.import + 0.005) << small.import << " s for 50, " << large.import << " s for 200";
  EXPECT_LT(large.export_, 9 * small.export_ + 0.005) << small.export_ << " s for 50, " << large.export_ << " s for 200";
}

namespace {

/// EER pages: one circle under one supertype with `n` subtypes (`wide`), or `n` circles each
/// under a supertype of its own with two subtypes.
std::string eer_page_of(int n, bool wide) {
  std::string cells;
  auto box = [&](const std::string& id, double x, double y) {
    cells += vertex(id, id, "whiteSpace=wrap;html=1;", x, y, 100, 40);
  };
  auto line = [&](const std::string& id, const std::string& from, const std::string& to) {
    cells += er_edge(id, from, to, "endArrow=none;html=1;");
  };
  for (int c = 0; c < (wide ? 1 : n); ++c) {
    const std::string k = std::to_string(c);
    const double x = c * 400.0;
    box("SUP" + k, x, 0);
    cells += vertex("c" + k, "d", "ellipse;html=1;", x + 35, 100, 30, 30);
    line("s" + k, "SUP" + k, "c" + k);
    for (int i = 0; i < (wide ? n : 2); ++i) {
      const std::string sub = "SUB" + k + "_" + std::to_string(i);
      box(sub, x + i * 120.0, 200);
      line("l" + sub, "c" + k, sub);
    }
  }
  return drawio_page(cells);
}

/// A Barker supertype with `n` subtypes side by side (`wide`), or `n` supertypes each inside the
/// one before with one subtype of its own.
std::string barker_page_of(int n, bool wide) {
  const std::string box = "rounded=1;whiteSpace=wrap;html=1;";
  const std::string anchor = "html=1;shape=mxgraph.er.anchor;";
  std::string cells;
  if (wide) {
    cells += vertex("h", "", box, 0, 0, 120.0 * n + 120, 200) + vertex("a", "TOP", anchor, 0, 0, 100, 200, "h");
    for (int i = 0; i < n; ++i)
      cells += vertex("s" + std::to_string(i), "S" + std::to_string(i), box, 110 + i * 120.0, 10, 100, 180, "h");
    return drawio_page(cells);
  }
  std::string parent = "1";
  for (int i = 0; i < n; ++i) {
    const std::string k = std::to_string(i);
    cells += vertex("h" + k, "", box, 10, 10, 300, 200, parent) +
             vertex("a" + k, "T" + k, anchor, 0, 0, 80, 200, "h" + k) +
             vertex("s" + k, "S" + k, box, 90, 10, 60, 100, "h" + k);
    parent = "h" + k;
  }
  // The innermost holds its subtype only.
  return drawio_page(cells);
}

/// `n` containers each inside the one before, the outermost filled, the others `fill` (`inherit`
/// or a colour of their own).
std::string nested_page_of(int n, const std::string& fill) {
  std::string cells = vertex("b0", "B0", "fillColor=#dae8fc;", 0, 0, 300, 200);
  for (int i = 1; i < n; ++i)
    cells += vertex("b" + std::to_string(i), "B" + std::to_string(i), "fillColor=" + fill + ";", 1, 1, 280, 180,
                    "b" + std::to_string(i - 1));
  return drawio_page(cells);
}

}  // namespace

TEST(Cost, EerCirclesAndBarkerSubtypesImportInLinearTime) {
  {
    const Model wide = import_drawio(eer_page_of(3, true)).model;
    ASSERT_EQ(kind_of(wide, "SUP0Set"), "er:category");
    ASSERT_TRUE(line_of_kind(wide, "SUB0_2", "SUP0", "er:subtype"));
    const Model many = import_drawio(eer_page_of(3, false)).model;
    ASSERT_EQ(kind_of(many, "SUP2Set"), "er:category");
    ASSERT_TRUE(line_of_kind(import_drawio(barker_page_of(3, true)).model, "S2", "TOP", "er:subtype"));
    ASSERT_TRUE(line_of_kind(import_drawio(barker_page_of(3, false)).model, "T2", "T1", "er:subtype"));
  }
  auto ratio = [](const std::function<std::string(int)>& page, const char* what) {
    const std::string small = page(50), large = page(200);
    const double a = test::fastest_seconds([&] { EXPECT_FALSE(import_drawio(small).model.elements.empty()); });
    const double b = test::fastest_seconds([&] { EXPECT_FALSE(import_drawio(large).model.elements.empty()); });
    EXPECT_LT(b, 9 * a + 0.005) << what << ": " << a << " s for 50, " << b << " s for 200";
  };
  ratio([](int n) { return eer_page_of(n, true); }, "one circle, many subtypes");
  ratio([](int n) { return eer_page_of(n, false); }, "many circles");
  ratio([](int n) { return barker_page_of(n, true); }, "one supertype, many subtypes");
}

TEST(Cost, DeepBarkerSupertypesAndInheritedColoursAddLittleToADeepPage) {
  // A page nested `n` deep costs what its depth costs (its ids grow with it); Barker's supertypes
  // and `inherit` colours add a part of that, not another factor of `n`.
  constexpr int kDepth = 150;
  const Model inherited = import_drawio(nested_page_of(3, "inherit")).model;
  const Element* inner = inherited.elements.find("B0.B1.B2");
  ASSERT_TRUE(inner && inner->style && inner->style->find("fill"));
  EXPECT_EQ(*inner->style->find("fill"), "#dae8fc");
  // `inherit` adds what the depth costs anyway, not more: 75 deep against 300 deep.
  auto added = [](int depth) {
    const std::string plain = nested_page_of(depth, "#ffffff"), inherit = nested_page_of(depth, "inherit");
    const double own = test::fastest_seconds([&] { EXPECT_FALSE(import_drawio(plain).model.elements.empty()); });
    const double lent = test::fastest_seconds([&] { EXPECT_FALSE(import_drawio(inherit).model.elements.empty()); });
    return std::pair{own, lent};
  };
  const auto [own_small, lent_small] = added(kDepth / 2);
  const auto [own, lent] = added(kDepth * 2);
  // Against the same page with colours of its own: no dearer, in proportion, four times as deep.
  EXPECT_LT(lent / own, 1.5 * lent_small / own_small + 0.25)
      << own_small << " s with their own colours and " << lent_small << " s inherited " << kDepth / 2 << " deep; "
      << own << " s and " << lent << " s " << kDepth * 2 << " deep";
  const std::string barker = barker_page_of(kDepth * 2, false);
  const double nested = test::fastest_seconds([&] { EXPECT_FALSE(import_drawio(barker).model.elements.empty()); });
  EXPECT_LT(nested, 4 * own + 0.005) << own << " s for plain boxes, " << nested << " s for Barker's";
}

TEST(Drawio, AnErKeyRowsNameIsBoldAndUnderlinedOnExport) {
  const Model m = import_drawio(kErPages).model;
  ASSERT_FALSE(m.elements.find("Customer.id")->style);  // its fontStyle 5 was the kind's
  const std::string exported = export_view(m, "Crow");
  EXPECT_TRUE(test::contains(cell_text(exported, "cr1-name"), "fontStyle=5;")) << exported;
  EXPECT_FALSE(test::contains(cell_text(exported, "cr2-name"), "fontStyle")) << exported;
}

TEST(Drawio, AChenShapesKeptLookFollowsItsEditedFacts) {
  Model m = import_drawio(kErPages).model;
  const std::string ssn = cell(m, "ssn")->id;
  const std::string phones = cell(m, "phones")->id;
  const std::string age = cell(m, "age")->id;
  const std::string has = cell(m, "has")->id;
  // Unedited, each keeps draw.io's style as it was.
  std::string exported = export_view(m, "Chen");
  EXPECT_TRUE(test::contains(cell_text(exported, "ssn"), "fontStyle=4;")) << exported;
  EXPECT_TRUE(test::contains(cell_text(exported, "phones"), "shape=doubleEllipse;")) << exported;
  EXPECT_TRUE(test::contains(cell_text(exported, "has"), "double=1;")) << exported;
  set_facts(m, ssn, {});
  set_facts(m, phones, {});
  set_facts(m, age, {Fact{"key", {"true"}, FactValueKind::Word}});
  set_facts(m, has, {});
  exported = export_view(m, "Chen");
  EXPECT_FALSE(test::contains(cell_text(exported, "ssn"), "fontStyle")) << exported;
  EXPECT_FALSE(test::contains(cell_text(exported, "phones"), "doubleEllipse")) << exported;
  EXPECT_TRUE(test::contains(cell_text(exported, "age"), "fontStyle=4;")) << exported;
  EXPECT_FALSE(test::contains(cell_text(exported, "age"), "dashed")) << exported;
  EXPECT_FALSE(test::contains(cell_text(exported, "has"), "double=1")) << exported;
  const Model again = import_drawio(exported).model;
  EXPECT_FALSE(holds(cell(again, "ssn")->facts, "key"));
  EXPECT_FALSE(holds(cell(again, "phones")->facts, "multivalued"));
  EXPECT_TRUE(holds(cell(again, "age")->facts, "key"));
  EXPECT_FALSE(holds(cell(again, "age")->facts, "derived"));
  EXPECT_FALSE(holds(cell(again, "has")->facts, "identifying"));
}

TEST(Drawio, AChenShapesLookFollowsItsEditedFactsAfterATextRoundTrip) {
  // Printed, the shared keys move into tag blocks; the export reads them back as the item's own
  // style, so the same edit exports the same cells as on the model the import made.
  Model imported = import_drawio(kErPages).model;
  auto parsed = dsl::parse(dsl::print(imported));
  Model& read = parsed.model;
  for (Model* m : {&imported, &read}) {
    set_facts(*m, cell(*m, "ssn")->id, {});
    set_facts(*m, cell(*m, "age")->id, {Fact{"key", {"true"}, FactValueKind::Word}});
  }
  const std::string want = export_view(imported, "Chen"), got = export_view(read, "Chen");
  for (const char* id : {"ssn", "age", "phones", "has"}) EXPECT_EQ(cell_text(got, id), cell_text(want, id)) << id;
}

TEST(Drawio, ATableRowOfAnotherKindKeepsItsLabelOnExport) {
  Model m = import_drawio(kErPages).model;
  Element row = *m.elements.find("Customer.email");
  row.kind.clear();
  std::string id = row.id;
  m.elements.set(std::move(id), std::move(row));
  const std::string exported = export_view(m, "Crow");
  EXPECT_TRUE(test::contains(cell_text(exported, "cr2"), R"(value="email")")) << exported;
  EXPECT_TRUE(cell_text(exported, "cr2-name").empty()) << exported;
}

TEST(Drawio, AnImportedMultiplicityDrawsItsFootWhenEdited) {
  Model m = import_drawio(kErPages).model;
  const Relationship* places = relationship_between(m, "Customer", "Order");
  ASSERT_TRUE(places);
  // Only this line ends in zero or many.
  std::string svg = test::render_with_libraries(m, "Crow");
  EXPECT_TRUE(test::contains(svg, "dd-m-ERzeroToMany")) << svg;
  EXPECT_FALSE(test::contains(svg, "dd-m-ERoneToMany")) << svg;
  Relationship edited = *places;
  edited.target_end.multiplicity = "1..*";
  std::string id = edited.id;
  m.relationships.set(std::move(id), std::move(edited));
  svg = test::render_with_libraries(m, "Crow");
  EXPECT_TRUE(test::contains(svg, "dd-m-ERoneToMany")) << svg;
  EXPECT_FALSE(test::contains(svg, "dd-m-ERzeroToMany")) << svg;
}

/// `m` with the multiplicities of the line from `from` to `to` set.
void set_ends(Model& m, std::string_view from, std::string_view to, std::optional<std::string> source,
              std::optional<std::string> target) {
  const Relationship* found = relationship_between(m, from, to);
  ASSERT_TRUE(found) << from << " -> " << to;
  Relationship edited = *found;
  edited.source_end.multiplicity = std::move(source);
  edited.target_end.multiplicity = std::move(target);
  std::string id = edited.id;
  m.relationships.set(std::move(id), std::move(edited));
}

TEST(Drawio, AnEntityRelationPageRoundTrips) {
  Model first = import_drawio(kErPages).model;
  // Chen's (1,1) on a relationship's end, and a relationship end edited since the import.
  set_ends(first, "STUDENT", "HAS", "1", "1");
  set_ends(first, "STUDENT", "Registration", std::nullopt, "2..5");
  const std::string exported = export_page(first);
  // A crow's foot already says its multiplicity, and a double line its total participation.
  EXPECT_FALSE(test::contains(exported, "places-target-multiplicity")) << exported;
  // A relationship's end goes back as Chen's pair, which the import reads at that end.
  EXPECT_TRUE(test::contains(exported, "p1-target-multiplicity\" value=\"(1,1)\"")) << exported;
  EXPECT_TRUE(test::contains(exported, "p3-target-multiplicity\" value=\"(2,5)\"")) << exported;
  EXPECT_FALSE(test::contains(exported, "value=\"1..*\"")) << exported;
  const ImportResult again = import_drawio(exported);
  EXPECT_TRUE(again.report.dropped.empty()) << again.report.dropped[0].message;
  const Model& m = again.model;
  int er_elements = 0;
  for (const auto& e : first.elements) {
    if (!e.kind.starts_with("er:")) continue;
    ++er_elements;
    const Element* back = m.elements.find(e.id);
    ASSERT_TRUE(back) << e.id;
    EXPECT_EQ(back->kind, e.kind) << e.id;
    EXPECT_EQ(back->facts, e.facts) << e.id;
    EXPECT_EQ(back->classifiers, e.classifiers) << e.id;  // a row's type column
  }
  EXPECT_GT(er_elements, 0);  // the page's kinds are the er library's
  EXPECT_EQ(m.elements.find("Order.customer_id")->classifiers, (std::vector<std::string>{"uuid"}));
  for (const auto& r : first.relationships) {
    if (!r.kind) continue;
    const Relationship* back = relationship_between(m, r.source.element, r.target.element);
    ASSERT_TRUE(back) << r.id;
    EXPECT_EQ(back->kind, r.kind) << r.id;
    EXPECT_EQ(back->source_end, r.source_end) << r.id;
    EXPECT_EQ(back->target_end, r.target_end) << r.id;
  }
}

TEST(Drawio, AnEditedMultiplicityComesBackFromTheDrawioExport) {
  Model m = import_drawio(kErPages).model;
  // A crow's foot to another, and one no crow's foot draws.
  for (const auto& [from, to, source, target] :
       {std::tuple{"Customer", "Order", std::optional<std::string>("0..1"), std::optional<std::string>("1..*")},
        std::tuple{"Supplier", "Category", std::optional<std::string>("2..5"), std::optional<std::string>()}}) {
    Relationship edited = *relationship_between(m, from, to);
    edited.source_end.multiplicity = source;
    edited.target_end.multiplicity = target;
    std::string id = edited.id;
    m.relationships.set(std::move(id), std::move(edited));
  }
  const Geometry g = test::layout_with_libraries(m, "Crow");
  const std::string exported = export_drawio(m, {DrawioPage{"Crow", g.nodes, g.edges}}, test::builtin_art(m));
  // The edited ends' crow's feet are redrawn, and only a multiplicity no foot draws is a label.
  EXPECT_TRUE(test::contains(exported, "startArrow=ERzeroToOne;")) << exported;
  EXPECT_TRUE(test::contains(exported, "endArrow=ERoneToMany;")) << exported;
  EXPECT_TRUE(test::contains(exported, "startFill=0;endFill=0;")) << exported;
  EXPECT_FALSE(test::contains(exported, "places-source-multiplicity")) << exported;
  EXPECT_TRUE(test::contains(exported, "value=\"2..5\"")) << exported;
  EXPECT_TRUE(test::contains(exported, "endArrow=none;")) << exported;
  const Model back = import_drawio(exported).model;
  const Relationship* places = relationship_between(back, "Customer", "Order");
  ASSERT_TRUE(places);
  EXPECT_EQ(places->source_end.multiplicity, std::optional<std::string>("0..1"));
  EXPECT_EQ(places->target_end.multiplicity, std::optional<std::string>("1..*"));
  EXPECT_EQ(places->label, std::optional<std::string>("places"));  // its verb, without a multiplicity
  const Relationship* groups = relationship_between(back, "Supplier", "Category");
  ASSERT_TRUE(groups);
  EXPECT_EQ(groups->source_end.multiplicity, std::optional<std::string>("2..5"));
  EXPECT_FALSE(groups->target_end.multiplicity);
}

TEST(Drawio, KeepsTheEndsOfEdgesThatShareAnId) {
  const std::string xml = drawio_page(vertex("a", "A", "whiteSpace=wrap;") + vertex("b", "B", "whiteSpace=wrap;", "1", 300) +
                                      er_edge("l", "a", "b", "endArrow=ERmany;startArrow=ERmandOne;") +
                                      er_edge("l", "b", "a", "endArrow=ERzeroToOne;"));
  const Model m = import_drawio(xml).model;
  const Relationship* ab = relationship_between(m, "A", "B");
  const Relationship* ba = relationship_between(m, "B", "A");
  ASSERT_TRUE(ab && ba);
  EXPECT_EQ(ab->source_end.multiplicity, std::optional<std::string>("1"));
  EXPECT_EQ(ab->target_end.multiplicity, std::optional<std::string>("*"));
  EXPECT_EQ(ba->target_end.multiplicity, std::optional<std::string>("0..1"));
}

TEST(Drawio, AddsAShapeInATiedAttributeAfterIt) {
  // The shape comes first in the file; it still lands in the ellipse, in its owner.
  const std::string xml = drawio_page(vertex("x", "", "rounded=0;", "k") + vertex("k", "Ssn", "ellipse;fontStyle=4;", "1", 300) +
                                      vertex("e", "STUDENT", "whiteSpace=wrap;", "1", 0) + er_edge("t", "k", "e", "endArrow=none;"));
  const Model m = import_drawio(xml).model;
  EXPECT_EQ(kind_of(m, "STUDENT.Ssn"), "er:attribute");
  const Element* inside = nullptr;
  for (const auto& e : m.elements)
    if (const std::string* id = e.properties.find("drawio.id"); id && *id == "x") inside = &e;
  ASSERT_TRUE(inside);
  EXPECT_EQ(inside->parent, std::optional<std::string>("STUDENT.Ssn"));
}

TEST(Drawio, KeepsAFlowchartWithADoubleEllipseAsItWas) {
  const std::string xml = drawio_page(
      vertex("s", "Start", "ellipse;whiteSpace=wrap;") + vertex("w", "Do work", "rounded=0;whiteSpace=wrap;", "1", 150) +
      vertex("d", "Done?", "rhombus;whiteSpace=wrap;", "1", 300) +
      vertex("e", "End", "ellipse;shape=doubleEllipse;whiteSpace=wrap;", "1", 450) + er_edge("a", "s", "w", "html=1;") +
      er_edge("b", "w", "d", "html=1;") + er_edge("c", "d", "e", "html=1;"));
  const ImportResult r = import_drawio(xml);
  EXPECT_TRUE(!r.model.libraries || r.model.libraries->empty());
  for (const auto& e : r.model.elements) EXPECT_FALSE(e.kind.starts_with("er:")) << e.id;
  for (const auto& l : r.model.relationships) EXPECT_FALSE(l.kind) << l.id;
  EXPECT_EQ(kind_of(r.model, "Done"), "decision");
}

TEST(Drawio, ARelationshipsEndComesBackAtItsEnd) {
  // Written as Chen's pair, by one grammar both ways: a many alone is (0,N), back as 0..*.
  for (const auto& [target, pair, back_as] :
       {std::tuple{"N", "(0,N)", "0..*"}, std::tuple{"M", "(0,N)", "0..*"}, std::tuple{"n", "(0,N)", "0..*"},
        std::tuple{"*", "(0,N)", "0..*"}, std::tuple{" 1..*", "(1,N)", "1..*"}, std::tuple{"0..1", "(0,1)", "0..1"},
        std::tuple{"(4,N)", "(4,N)", "4..*"}}) {
    Model m = import_drawio(kErPages).model;
    set_ends(m, "STUDENT", "HAS", "1", target);
    const std::string exported = export_page(m, "Chen");
    EXPECT_TRUE(test::contains(exported, std::string("p1-target-multiplicity\" value=\"") + pair + "\"")) << target;
    const ImportResult again = import_drawio(exported);
    const Relationship* line = relationship_between(again.model, "STUDENT", "HAS");
    ASSERT_TRUE(line) << target;
    EXPECT_EQ(line->source_end.multiplicity, std::optional<std::string>("1")) << target;
    EXPECT_EQ(line->target_end.multiplicity, std::optional<std::string>(back_as)) << target;
    EXPECT_FALSE(line->label) << target;
  }
  // Text that is no multiplicity cannot be a pair: it goes as written, and the import says where
  // it put it.
  Model m = import_drawio(kErPages).model;
  set_ends(m, "STUDENT", "HAS", "1", "many");
  const ImportResult again = import_drawio(export_page(m, "Chen"));
  const Relationship* line = relationship_between(again.model, "STUDENT", "HAS");
  ASSERT_TRUE(line);
  EXPECT_EQ(line->source_end.role, std::optional<std::string>("many"));
  EXPECT_TRUE(std::any_of(again.report.notes.begin(), again.report.notes.end(), [](const std::string& n) {
    return n.find("1 label(s) at the relationship end of participation lines are not multiplicities") != std::string::npos;
  }));
}

TEST(DrawioEr, WritesAMultiplicityAsChensPair) {
  using drawio_er::pair_of;
  EXPECT_EQ(pair_of("1"), std::optional<std::string>("(1,1)"));
  EXPECT_EQ(pair_of("1..*"), std::optional<std::string>("(1,N)"));
  EXPECT_EQ(pair_of(" 1 .. n "), std::optional<std::string>("(1,N)"));
  EXPECT_EQ(pair_of("2..5"), std::optional<std::string>("(2,5)"));
  EXPECT_EQ(pair_of("(4,M)"), std::optional<std::string>("(4,N)"));
  for (const char* many : {"*", "n", "N", "M"}) EXPECT_EQ(pair_of(many), std::optional<std::string>("(0,N)")) << many;
  for (const char* no : {"many", "", "N..1"}) EXPECT_FALSE(pair_of(no)) << no;
  // And back: range_of reads each pair as the range it came from.
  for (const char* m : {"1", "1..*", "0..1", "2..5", "0..*"})
    EXPECT_EQ(drawio_er::range_of(*pair_of(m)), m) << m;
  EXPECT_EQ(drawio_er::least_of("1..*"), 1);
  EXPECT_EQ(drawio_er::least_of("(4,N)"), 4);
  EXPECT_EQ(drawio_er::least_of("*"), 0);
  EXPECT_EQ(drawio_er::least_of("N"), 0);
  EXPECT_EQ(drawio_er::least_of("many"), 0);
}

TEST(Drawio, AnEditedDoubleLineComesBackFromTheDrawioExport) {
  // DEPENDENT's total participation in HAS is a double line; an edit that drops the lower bound
  // of 1 drops the double line, and one that keeps it keeps it.
  for (const auto& [target, link] : {std::pair{std::optional<std::string>(), false},
                                     std::pair{std::optional<std::string>("0..*"), false},
                                     std::pair{std::optional<std::string>("2..5"), true},
                                     std::pair{std::optional<std::string>("1..*"), true}}) {
    Model m = import_drawio(kErPages).model;
    set_ends(m, "DEPENDENT", "HAS", std::nullopt, target);
    const std::string exported = export_page(m, "Chen");
    const Model back = import_drawio(exported).model;
    const Relationship* line = relationship_between(back, "DEPENDENT", "HAS");
    ASSERT_TRUE(line) << target.value_or("none");
    EXPECT_EQ(line->target_end.multiplicity, target) << exported;
    EXPECT_FALSE(line->source_end.multiplicity) << exported;
    const std::string* style = line->properties.find("drawio.style");
    ASSERT_TRUE(style);
    EXPECT_EQ(test::contains(*style, "shape=link"), link) << exported;
  }
}

TEST(Drawio, KeepsAUmlDoubleLinesMultiplicityLabel) {
  // Only Chen's participation line draws a lower bound with a double line.
  const std::string xml = drawio_page(
      vertex("a", "Order", "whiteSpace=wrap;") + vertex("b", "Item", "whiteSpace=wrap;", "1", 300) +
      R"(<mxCell id="l" value="" edge="1" parent="1" source="a" target="b" style="shape=link;endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>)"
      R"(<mxCell id="m" value="1..*" vertex="1" connectable="0" parent="l" style="edgeLabel;html=1;"><mxGeometry x="1" relative="1" as="geometry"/></mxCell>)");
  const Model first = import_drawio(xml).model;
  const Relationship* line = relationship_between(first, "Order", "Item");
  ASSERT_TRUE(line);
  ASSERT_EQ(line->kind, std::optional<std::string>("uml:associates"));
  ASSERT_EQ(line->target_end.multiplicity, std::optional<std::string>("1..*"));
  const Geometry g = test::layout_with_libraries(first, "Main");
  const std::string exported = export_drawio(first, {DrawioPage{"Main", g.nodes, g.edges}}, test::builtin_art(first));
  EXPECT_TRUE(test::contains(exported, "value=\"1..*\"")) << exported;
  const Model again = import_drawio(exported).model;
  const Relationship* back = relationship_between(again, "Order", "Item");
  ASSERT_TRUE(back);
  EXPECT_EQ(back->target_end.multiplicity, std::optional<std::string>("1..*"));
}

TEST(Drawio, KeepsATypeCellAQuarterOfItsRow) {
  // Order.customer_id's cells: key, name and its type, uuid.
  auto widths = [](const std::string& name_width) {
    Model m = import_drawio(kErPages).model;
    Element row = *m.elements.find("Order.customer_id");
    row.properties.set("drawio.nameWidth", name_width);
    std::string key = row.id;
    m.elements.set(std::move(key), std::move(row));
    const Geometry g = test::layout_with_libraries(m, "Crow");
    const std::string exported = export_drawio(m, {DrawioPage{"Crow", g.nodes, g.edges}}, test::builtin_art(m));
    auto width_of = [&](const std::string& id) {
      const std::size_t at = exported.find("id=\"" + id + "\"");
      EXPECT_NE(at, std::string::npos) << id;
      const std::size_t w = exported.find("width=\"", at) + 7;
      return std::stod(exported.substr(w, exported.find('"', w) - w));
    };
    return std::pair{width_of("or1-name"), width_of("or1-type")};
  };
  auto [name, type] = widths("100000");
  EXPECT_NEAR(name / (name + type), 0.5, 0.01);  // the whole row: half
  std::tie(name, type) = widths("0");  // no name cell is 0 wide: half
  EXPECT_NEAR(name, type, 0.01);
  const auto [kept_name, kept_type] = widths("1");
  EXPECT_NEAR(kept_name, 1, 0.01);  // a width that leaves room is kept
  // Just under the whole row: three quarters.
  const double left = kept_name + kept_type;
  std::tie(name, type) = widths(js_number_string(left - 1));
  EXPECT_NEAR(name, left * 0.75, 0.01);
  EXPECT_NEAR(type, left * 0.25, 0.01);
}

TEST(Drawio, GivesATypeAddedToARowARoomOfItsOwn) {
  // Customer.id came without a type column: its name took the row.
  Model m = import_drawio(kErPages).model;
  Element id = *m.elements.find("Customer.id");
  id.classifiers = {"uuid"};
  std::string key = id.id;
  m.elements.set(std::move(key), std::move(id));
  const Geometry g = test::layout_with_libraries(m, "Crow");
  const std::string exported = export_drawio(m, {DrawioPage{"Crow", g.nodes, g.edges}}, test::builtin_art(m));
  const std::size_t at = exported.find("id=\"cr1-type\"");
  ASSERT_NE(at, std::string::npos) << exported;
  const std::string cell = exported.substr(at, exported.find("</mxCell>", at) - at);
  EXPECT_FALSE(test::contains(cell, "width=\"0\"")) << cell;
  const Model again = import_drawio(exported).model;
  const Element* back = again.elements.find("Customer.id");
  ASSERT_TRUE(back);
  EXPECT_EQ(back->classifiers, (std::vector<std::string>{"uuid"}));
}

TEST(Drawio, ReversesAParticipationLineWithItsEnds) {
  // Drawn from the diamond to the entity, with a crow's foot and fixed ends: read from the entity.
  const std::string xml = drawio_page(
      vertex("e", "Order", "whiteSpace=wrap;", "1", 0) + vertex("r", "places", "shape=rhombus;double=1;", "1", 300) +
      R"(<mxCell id="l" edge="1" parent="1" source="r" target="e" style="endArrow=ERoneToMany;startArrow=none;exitX=0;exitY=0.5;entryX=1;entryY=0.5;"><mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="200" y="10"/><mxPoint x="150" y="20"/></Array></mxGeometry></mxCell>)");
  const Model first = import_drawio(xml).model;
  const Relationship* line = relationship_between(first, "Order", "places");
  ASSERT_TRUE(line);
  EXPECT_EQ(line->kind, std::optional<std::string>("er:participates"));
  EXPECT_EQ(line->source_end.multiplicity, std::optional<std::string>("1..*"));
  EXPECT_EQ(*line->properties.find("drawio.style"),
            "startArrow=ERoneToMany;endArrow=none;entryX=0;entryY=0.5;exitX=1;exitY=0.5;");
  const View& view = *first.views.begin();
  ASSERT_EQ(view.hints.size(), 3u);
  const auto& route = std::get<RouteHint>(view.hints[2]);
  EXPECT_EQ(route.points, (std::vector<Point2>{{150, 20}, {200, 10}}));
  EXPECT_EQ(route.exit, (std::optional<Point2>(Point2{1, 0.5})));
  EXPECT_EQ(route.entry, (std::optional<Point2>(Point2{0, 0.5})));
  // And it comes back the same way.
  const Geometry g = test::layout_with_libraries(first, "Main");
  const Model back =
      import_drawio(export_drawio(first, {DrawioPage{"Main", g.nodes, g.edges}}, test::builtin_art(first))).model;
  const Relationship* again = relationship_between(back, "Order", "places");
  ASSERT_TRUE(again);
  EXPECT_EQ(again->kind, line->kind);
  EXPECT_EQ(again->source_end, line->source_end);
  EXPECT_EQ(*again->properties.find("drawio.style"), *line->properties.find("drawio.style"));
}

TEST(Drawio, AnErLineKeepsItsArrowheadsThroughADrawioRoundTrip) {
  // Drawn from the diamond: a double line (no arrowheads painted) and a plain line naming no
  // endArrow (draw.io paints a classic one); and drawn from the entity, a crow's foot at its start
  // and no endArrow. Each keeps the same look after export and import.
  struct Case {
    const char* style;
    bool from_diamond;
    std::optional<std::string> start, end;
  };
  for (const Case& c : {Case{"shape=link;html=1;", true, std::nullopt, std::nullopt},
                        Case{"html=1;", true, "classic", std::nullopt},
                        Case{"startArrow=ERmany;html=1;", false, std::nullopt, "classic"}}) {
    const std::string xml = drawio_page(
        vertex("e", "DEPENDENT", "whiteSpace=wrap;", "1", 0) + vertex("r", "HAS", "shape=rhombus;double=1;", "1", 300) +
        R"(<mxCell id="l" edge="1" parent="1" source=")" + (c.from_diamond ? "r" : "e") + R"(" target=")" +
        (c.from_diamond ? "e" : "r") + R"(" style=")" + c.style + R"("><mxGeometry relative="1" as="geometry"/></mxCell>)");
    const Model first = import_drawio(xml).model;
    const Relationship* line = relationship_between(first, "DEPENDENT", "HAS");
    ASSERT_TRUE(line) << c.style;
    EXPECT_EQ(line->kind, std::optional<std::string>("er:participates")) << c.style;
    auto arrow = [](const Relationship& r, const char* key) -> std::optional<std::string> {
      const std::string* v = r.style ? r.style->find(key) : nullptr;
      return v ? std::optional<std::string>(*v) : std::nullopt;
    };
    EXPECT_EQ(arrow(*line, "startArrow"), c.start) << c.style << dsl::print(first);
    EXPECT_EQ(arrow(*line, "endArrow"), c.end) << c.style << dsl::print(first);
    const Model back = import_drawio(export_page(first, "Main")).model;
    const Relationship* again = relationship_between(back, "DEPENDENT", "HAS");
    ASSERT_TRUE(again) << c.style;
    EXPECT_EQ(again->style, line->style) << c.style << dsl::print(back);
    EXPECT_EQ(*again->properties.find("drawio.style"), *line->properties.find("drawio.style")) << c.style;
  }
}

TEST(Drawio, ReadsAnErLinesOwnLabelAtAnEndAsThatEnds) {
  // Chen's `N` dragged to the entity's end of the line is that end's, as a label on it would be.
  auto page = [](const std::string& line) {
    return drawio_page(vertex("e", "STUDENT", "whiteSpace=wrap;", "1", 0) +
                       vertex("r", "ENROLS", "shape=rhombus;double=1;", "1", 300) + line);
  };
  const Model own = import_drawio(page(
      R"(<mxCell id="l" value="N" edge="1" parent="1" source="e" target="r" style="endArrow=none;html=1;"><mxGeometry x="-1" relative="1" as="geometry"/></mxCell>)")).model;
  const Model child = import_drawio(page(
      R"(<mxCell id="l" value="" edge="1" parent="1" source="e" target="r" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>)"
      R"(<mxCell id="m" value="N" vertex="1" connectable="0" parent="l" style="edgeLabel;html=1;"><mxGeometry x="-1" relative="1" as="geometry"/></mxCell>)")).model;
  const Relationship* a = relationship_between(own, "STUDENT", "ENROLS");
  const Relationship* b = relationship_between(child, "STUDENT", "ENROLS");
  ASSERT_TRUE(a);
  ASSERT_TRUE(b);
  EXPECT_TRUE(a->source_end.multiplicity) << dsl::print(own);
  EXPECT_EQ(a->source_end, b->source_end) << dsl::print(own);
  EXPECT_EQ(a->target_end, b->target_end) << dsl::print(own);
  EXPECT_FALSE(a->label) << dsl::print(own);
}

namespace {

/// Whether the model uses the library `name`.
bool uses_library(const Model& m, std::string_view name) {
  return m.libraries && std::ranges::any_of(*m.libraries, [&](const LibraryUse& u) { return u.name == name; });
}

}  // namespace

TEST(Drawio, ReadsAPageWithMarksOfTwoKindsByOneOrder) {
  // UML before entity relation: an «interface» box makes a UML page, whatever its crow's foot says,
  // and the import says so.
  const std::string uml = drawio_page(
      vertex("i", "«interface»\nShape", "whiteSpace=wrap;html=1;", "1", 0) + vertex("c", "Circle", "whiteSpace=wrap;", "1", 300) +
      er_edge("l", "c", "i", "endArrow=ERmandOne;startArrow=ERzeroToMany;"));
  const ImportResult u = import_drawio(uml);
  EXPECT_FALSE(uses_library(u.model, "er")) << dsl::print(u.model);
  EXPECT_TRUE(std::ranges::any_of(u.report.notes, [](const auto& n) { return n.find("were read as UML pages") != std::string::npos; }));
  // Entity relation before flowchart: a double diamond is a relationship, not a decision, beside a
  // parallelogram too.
  const std::string chen = drawio_page(
      vertex("e", "STUDENT", "whiteSpace=wrap;", "1", 0) + vertex("r", "ENROLS", "shape=rhombus;double=1;", "1", 300) +
      vertex("p", "Data", "shape=parallelogram;perimeter=parallelogramPerimeter;", "1", 600) +
      er_edge("l", "e", "r", "endArrow=none;"));
  const Model m = import_drawio(chen).model;
  EXPECT_EQ(kind_of(m, "ENROLS"), "er:relationship") << dsl::print(m);
  EXPECT_FALSE(uses_library(m, "flowchart")) << dsl::print(m);
  // But a double diamond alone does not make a flowchart ER: beside a terminator, it is a decision.
  const std::string flow = drawio_page(
      vertex("t", "Start", "shape=mxgraph.flowchart.terminator;", "1", 0) +
      vertex("d", "OK?", "shape=rhombus;double=1;", "1", 300) +
      vertex("p", "Data", "shape=parallelogram;perimeter=parallelogramPerimeter;", "1", 600) +
      er_edge("a", "t", "d", "") + er_edge("b", "d", "p", ""));
  const Model f = import_drawio(flow).model;
  EXPECT_FALSE(uses_library(f, "er")) << dsl::print(f);
  const Element* decision = cell(f, "d");
  ASSERT_TRUE(decision) << dsl::print(f);
  EXPECT_EQ(decision->kind, "decision") << dsl::print(f);
  // Unless another mark only ER draws is there too.
  const Model both = import_drawio(drawio_page(
      vertex("t", "Start", "shape=mxgraph.flowchart.terminator;", "1", 0) +
      vertex("d", "ENROLS", "shape=rhombus;double=1;", "1", 300) +
      vertex("x", "Registration", "shape=associativeEntity;whiteSpace=wrap;", "1", 600) +
      er_edge("a", "x", "d", "endArrow=none;"))).model;
  EXPECT_TRUE(uses_library(both, "er")) << dsl::print(both);
}

TEST(Drawio, NotesLinesFromAShapeToItself) {
  const ImportResult r = import_drawio(drawio_page(
      vertex("a", "A", "rounded=0;", "1", 0) + er_edge("l", "a", "a", "endArrow=classic;")));
  EXPECT_TRUE(std::ranges::any_of(r.report.notes, [](const auto& n) { return n.find("from a shape to itself") != std::string::npos; }));
}

TEST(Drawio, NestsAnAttributeInAnOwnerInAContainer) {
  const std::string xml = drawio_page(
      vertex("g", "Group", "rounded=1;", "1", 0, 400) + vertex("e", "STUDENT", "whiteSpace=wrap;", "g", 20) +
      vertex("k", "Ssn", "ellipse;fontStyle=4;", "1", 500) + er_edge("t", "k", "e", "endArrow=none;"));
  const ImportResult r = import_drawio(xml);
  EXPECT_EQ(kind_of(r.model, "Group.STUDENT"), "er:entity");
  EXPECT_EQ(kind_of(r.model, "Group.STUDENT.Ssn"), "er:attribute");
  EXPECT_TRUE(r.model.relationships.empty());  // the tie is the nesting
}

TEST(Drawio, KeepsKanbanAndTChartTablesAsTheyWere) {
  // The general palette's tables: a kanban column with a header, a T-chart without one.
  const std::string xml = drawio_page(
      table("k", "To do", {{"Write", "the docs"}}, "shape=table;startSize=30;container=1;childLayout=tableLayout;") +
      table("t", "", {{"Pros", "Cons"}}, "shape=table;startSize=1;container=1;childLayout=tableLayout;"));
  const ImportResult r = import_drawio(xml);
  EXPECT_TRUE(!r.model.libraries || r.model.libraries->empty());
  for (const auto& e : r.model.elements) EXPECT_FALSE(e.kind.starts_with("er:")) << e.id;
  EXPECT_EQ(kind_of(r.model, "To_do"), "process");
}

TEST(Drawio, ImportsLargeEntityRelationPagesInTime) {
  // A few thousand tables, joined in a row by crow's feet, and a long Chen chain of parts.
  std::string cells;
  constexpr int kTables = 3000;
  for (int i = 0; i < kTables; ++i) {
    const std::string id = "t" + std::to_string(i);
    cells += table(id, "T" + std::to_string(i), {{"PK", "id"}, {"FK1", "other_id"}, {"", "name"}});
    if (i > 0) cells += er_edge("l" + std::to_string(i), "t" + std::to_string(i - 1), id, "endArrow=ERzeroToMany;startArrow=ERmandOne;");
  }
  constexpr int kChain = 1000;
  cells += vertex("e", "E", "whiteSpace=wrap;");
  for (int i = 0; i < kChain; ++i) {
    cells += vertex("a" + std::to_string(i), "A" + std::to_string(i), "ellipse;");
    cells += er_edge("c" + std::to_string(i), "a" + std::to_string(i), i == 0 ? "e" : "a" + std::to_string(i - 1), "endArrow=none;");
  }
  const auto start = std::chrono::steady_clock::now();
  const ImportResult r = import_drawio(drawio_page(cells));
  EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(30));
  EXPECT_EQ(kind_of(r.model, "T2999.other_id"), "er:attribute");
  EXPECT_EQ(r.model.relationships.size(), static_cast<std::size_t>(kTables - 1));
  std::string deepest = "E";
  for (int i = 0; i < kChain; ++i) deepest += ".A" + std::to_string(i);
  EXPECT_EQ(kind_of(r.model, deepest), "er:attribute");
}

TEST(DrawioBpmn, ReadsTasksEventsGatewaysAndDataAsBpmnKindsWithFacts) {
  const std::string xml = drawio_page(
      vertex("s", "", bpmn_event("eventNonint", "timer"), 0, 0, 40, 40) +
      vertex("t", "Review", std::string(kBpmnTask) + "taskMarker=user;isLoopStandard=1;", 100, 0, 120, 80) +
      vertex("g", "", "shape=mxgraph.bpmn.gateway2;html=1;outline=none;symbol=none;gwType=exclusive;", 300, 0, 50, 50) +
      vertex("d", "Order [approved]", "shape=mxgraph.bpmn.data2;html=1;bpmnTransferType=input;isCollection=1;", 100, 150,
             40, 60) +
      vertex("x", "Done", "rounded=1;whiteSpace=wrap;html=1;", 400, 0, 80, 40) +
      edge("f1", "", kBpmnFlow, "s", "t") + edge("f2", "", kBpmnFlow, "t", "g") +
      edge("ok", "approved", std::string(kBpmnFlow) + "startArrow=diamondThin;startFill=0;", "g", "x") +
      edge("no", "", std::string(kBpmnFlow) + "startArrow=dash;startFill=0;", "g", "t") +
      edge("da", "", "dashed=1;endArrow=open;html=1;", "d", "t"));
  ImportResult r = import_drawio(xml);
  const Element* start = cell(r.model, "s");
  ASSERT_NE(start, nullptr);
  EXPECT_EQ(start->kind, "bpmn:start");
  EXPECT_EQ(fact_of(start->facts, "trigger"), (std::vector<std::string>{"timer"}));
  EXPECT_EQ(fact_of(start->facts, "interrupting"), (std::vector<std::string>{"false"}));
  EXPECT_FALSE(start->shape);  // the kind draws it
  const Element* task = cell(r.model, "t");
  EXPECT_EQ(task->kind, "bpmn:usertask");
  EXPECT_EQ(task->name, "Review");
  EXPECT_EQ(fact_of(task->facts, "loop"), (std::vector<std::string>{"standard"}));
  EXPECT_EQ(cell(r.model, "g")->kind, "bpmn:exclusive");
  const Element* data = cell(r.model, "d");
  EXPECT_EQ(data->kind, "bpmn:datainput");
  EXPECT_EQ(data->name, "Order");
  EXPECT_EQ(fact_of(data->facts, "collection"), (std::vector<std::string>{"true"}));
  ASSERT_TRUE(find_fact(data->facts, "state"));
  EXPECT_EQ(find_fact(data->facts, "state")->values, (std::vector<std::string>{"approved"}));
  EXPECT_EQ(find_fact(data->facts, "state")->value_kind, FactValueKind::Text);
  // A plain shape on a BPMN page stays what it was.
  EXPECT_FALSE(cell(r.model, "x")->kind.starts_with("bpmn:"));

  EXPECT_FALSE(line(r.model, "f1")->kind);  // a sequence flow is a plain line
  EXPECT_TRUE(line(r.model, "f1")->facts.empty());
  const Relationship* ok = line(r.model, "ok");
  EXPECT_FALSE(ok->kind);
  ASSERT_TRUE(find_fact(ok->facts, "condition"));
  EXPECT_EQ(find_fact(ok->facts, "condition")->values, (std::vector<std::string>{"approved"}));
  EXPECT_EQ(find_fact(ok->facts, "condition")->value_kind, FactValueKind::Text);
  EXPECT_EQ(ok->label, std::optional<std::string>("approved"));  // the line's name, which BPMN shows
  EXPECT_FALSE(ok->bidirectional);  // the mini-diamond is the condition's, not an arrowhead
  EXPECT_EQ(fact_of(line(r.model, "no")->facts, "default"), (std::vector<std::string>{"true"}));
  EXPECT_FALSE(line(r.model, "no")->bidirectional);
  EXPECT_EQ(line(r.model, "da")->kind, std::optional<std::string>("bpmn:dataassociation"));
}

TEST(DrawioBpmn, ReadsLinesBetweenPoolsAndArtifacts) {
  const std::string xml = drawio_page(
      vertex("p", "Buyer", "swimlane;html=1;horizontal=0;startSize=20;", 0, 0, 400, 200) +
      vertex("l", "Desk", "swimlane;html=1;horizontal=0;startSize=20;", 20, 0, 380, 200, "p") +
      vertex("t", "Order", std::string(kBpmnTask) + "taskMarker=send;", 60, 40, 120, 80, "l") +
      "<mxCell id=\"b\" value=\"\" style=\"" + bpmn_event("boundInt", "timer") +
      "\" vertex=\"1\" parent=\"t\"><mxGeometry x=\"1\" y=\"1\" width=\"30\" height=\"30\" relative=\"1\" "
      "as=\"geometry\"><mxPoint x=\"-40\" y=\"-15\" as=\"offset\"/></mxGeometry></mxCell>" +
      vertex("q", "Seller", "swimlane;html=1;horizontal=0;startSize=20;", 0, 300, 400, 200) +
      vertex("n", "Note", "shape=mxgraph.flowchart.annotation_2;align=left;labelPosition=right;html=1;", 500, 0, 50,
             80) +
      edge("m", "", "dashed=1;dashPattern=8 4;endArrow=blockThin;endFill=1;startArrow=oval;startFill=0;html=1;", "t", "q") +
      "<mxCell id=\"a\" value=\"see\" style=\"dashed=1;dashPattern=1 2;endArrow=none;startArrow=open;exitX=1;html=1;\" "
      "edge=\"1\" parent=\"1\" source=\"n\" target=\"t\"><mxGeometry x=\"0.5\" y=\"10\" relative=\"1\" "
      "as=\"geometry\"/></mxCell>");
  ImportResult r = import_drawio(xml);
  EXPECT_EQ(cell(r.model, "p")->kind, "bpmn:pool");
  EXPECT_EQ(cell(r.model, "l")->kind, "bpmn:lane");
  EXPECT_EQ(cell(r.model, "l")->parent, cell(r.model, "p")->id);
  EXPECT_EQ(cell(r.model, "t")->kind, "bpmn:sendtask");
  // A lane's flow nodes are its pool's children, `in` the lane, as BPMN's own importer writes them.
  EXPECT_EQ(cell(r.model, "t")->parent, cell(r.model, "p")->id);
  EXPECT_EQ(cell(r.model, "t")->member_of, (std::vector<ElementId>{cell(r.model, "l")->id}));
  // A boundary event on one sits beside it, in the pool too.
  EXPECT_EQ(cell(r.model, "b")->on, cell(r.model, "t")->id);
  EXPECT_EQ(cell(r.model, "b")->parent, cell(r.model, "p")->id);
  EXPECT_EQ(cell(r.model, "n")->kind, "bpmn:annotation");
  EXPECT_EQ(line(r.model, "m")->kind, std::optional<std::string>("bpmn:messageflow"));
  // An association drawn with its arrow at its start runs the other way.
  const Relationship* a = line(r.model, "a");
  EXPECT_EQ(a->kind, std::optional<std::string>("bpmn:association"));
  EXPECT_EQ(fact_of(a->facts, "towards"), (std::vector<std::string>{"target"}));
  EXPECT_EQ(a->source.element, cell(r.model, "t")->id);
  EXPECT_EQ(a->target.element, cell(r.model, "n")->id);
  // Its arrow is `towards`'s to draw, not its own style's, so that an edit to the fact shows.
  ASSERT_TRUE(a->style);
  for (const char* k : {"startArrow", "endArrow", "startFill", "endFill"}) EXPECT_FALSE(a->style->find(k)) << k;
  EXPECT_FALSE(line(r.model, "m")->style && line(r.model, "m")->style->find("startArrow"));
  // Its draw.io style and its label's spot are turned around with it.
  EXPECT_EQ(*a->properties.find("drawio.style"),
            "dashed=1;dashPattern=1 2;startArrow=none;endArrow=open;entryX=1;html=1;");
  EXPECT_EQ(*a->style->find("labelAt"), "-0.5,-10");
  // A message flow's oval is its notation: the flow goes one way.
  EXPECT_FALSE(line(r.model, "m")->bidirectional);
}

TEST(DrawioBpmn, DrawsGatewaysAndFlowsFromTheirKindsAndFacts) {
  const std::string gateway = "shape=mxgraph.bpmn.gateway2;html=1;outline=none;symbol=none;";
  const std::string xml = drawio_page(
      vertex("plain", "", gateway, 0, 0, 50, 50) +
      vertex("x", "", gateway + "gwType=exclusive;", 200, 0, 50, 50) +
      vertex("odd", "", "shape=mxgraph.bpmn.gateway2;html=1;outline=end;symbol=message;", 400, 0, 50, 50) +
      vertex("t", "Next", kBpmnTask, 200, 200, 120, 80) +
      edge("c", "approved", std::string(kBpmnFlow) + "startArrow=diamondThin;startFill=0;", "x", "t") +
      edge("d", "", std::string(kBpmnFlow) + "startArrow=dash;startFill=0;", "plain", "t"));
  ImportResult r = import_drawio(xml);
  // draw.io's plain diamond and a diamond BPMN does not define are an exclusive gateway with its
  // marker hidden, as BPMN's own importer writes one.
  for (const char* id : {"plain", "odd"}) {
    const Element* g = cell(r.model, id);
    ASSERT_NE(g, nullptr);
    EXPECT_EQ(g->kind, "bpmn:exclusive");
    ASSERT_TRUE(g->style) << id;
    EXPECT_EQ(*g->style->find("gatewayMarker"), "0");
  }
  EXPECT_FALSE(cell(r.model, "x")->style && cell(r.model, "x")->style->find("gatewayMarker"));
  // A sequence flow's diamond and slash are its facts' to draw: not in its own style.
  for (const char* id : {"c", "d"}) {
    const Relationship* flow = line(r.model, id);
    ASSERT_NE(flow, nullptr);
    EXPECT_FALSE(flow->style && flow->style->find("startArrow")) << id;
  }

  const std::string svg = dd::test::render_with_libraries(r.model, "Main");
  const std::string marked = dd::test::item_svg(svg, "dd-node", cell(r.model, "x")->id);
  const std::string plain = dd::test::item_svg(svg, "dd-node", cell(r.model, "plain")->id);
  const std::string odd = dd::test::item_svg(svg, "dd-node", cell(r.model, "odd")->id);
  ASSERT_FALSE(marked.empty());
  // The X is the only path a gateway draws inside its diamond.
  auto paths = [](const std::string& node) {
    std::size_t n = 0;
    for (std::size_t at = node.find("<path"); at != std::string::npos; at = node.find("<path", at + 1)) ++n;
    return n;
  };
  EXPECT_GT(paths(marked), paths(plain)) << marked << "\n" << plain << "\n" << dsl::print(r.model);
  EXPECT_EQ(paths(plain), paths(odd));
}

TEST(DrawioBpmn, PutsEveryLaneOnMembershipHoweverDrawioNestsIt) {
  // A pool with a lane that holds two lanes (BPMN's child lane set), and a stacked lane: draw.io
  // nests each task in its lane, and BPMN keeps it in the pool, `in` the lane.
  const std::string lane = "swimlane;html=1;horizontal=0;startSize=20;";
  const std::string inside =
      "<mxCell id=\"b\" value=\"\" style=\"" + bpmn_event("boundInt", "timer") +
      "\" vertex=\"1\" parent=\"t\"><mxGeometry x=\"1\" y=\"1\" width=\"30\" height=\"30\" relative=\"1\" "
      "as=\"geometry\"><mxPoint x=\"-40\" y=\"-15\" as=\"offset\"/></mxGeometry></mxCell>";
  const std::string xml = drawio_page(
      vertex("p", "Shop", lane, 0, 0, 600, 400) +
      vertex("l", "Sales", lane, 20, 0, 580, 200, "p") +
      vertex("s1", "Desk", lane, 20, 0, 560, 100, "l") +
      vertex("t", "Quote", kBpmnTask, 60, 10, 120, 80, "s1") + inside +
      vertex("s2", "Phone", lane, 20, 100, 560, 100, "l") +
      vertex("u", "Call", kBpmnTask, 60, 10, 120, 80, "s2") +
      vertex("k", "Stock", lane + "childLayout=stackLayout;", 20, 200, 580, 200, "p") +
      vertex("w", "Pick", kBpmnTask, 60, 40, 120, 80, "k") + edge("f", "", kBpmnFlow, "t", "w"));
  ImportResult r = import_drawio(xml);
  const ElementId pool = cell(r.model, "p")->id;
  for (const char* id : {"l", "s1", "s2", "k"}) EXPECT_EQ(cell(r.model, id)->kind, "bpmn:lane") << id;
  EXPECT_EQ(cell(r.model, "s1")->parent, cell(r.model, "l")->id);
  for (const auto& [id, in] : {std::pair{"t", "s1"}, std::pair{"u", "s2"}, std::pair{"w", "k"}}) {
    EXPECT_EQ(cell(r.model, id)->parent, pool) << id;
    EXPECT_EQ(cell(r.model, id)->member_of, (std::vector<ElementId>{cell(r.model, in)->id})) << id;
  }
  // The boundary event on a task in a lane is in the lane too, as one drawn loose over it is.
  EXPECT_EQ(cell(r.model, "b")->parent, pool);
  EXPECT_EQ(cell(r.model, "b")->member_of, (std::vector<ElementId>{cell(r.model, "s1")->id}));
  const std::string text = dsl::print(r.model);
  SCOPED_TRACE(text);
  for (const auto& d : dsl::parse(text).diagnostics) EXPECT_NE(d.severity, dsl::Severity::Error) << d.message;
}

TEST(DrawioBpmn, ASecondCellWithAKeptCellsIdGivesNoKind) {
  const std::string inside =
      "<mxCell id=\"x\" value=\"\" style=\"" + bpmn_event("boundInt", "timer") +
      "\" vertex=\"1\" parent=\"t\"><mxGeometry x=\"1\" y=\"1\" width=\"30\" height=\"30\" relative=\"1\" "
      "as=\"geometry\"><mxPoint x=\"-40\" y=\"-15\" as=\"offset\"/></mxGeometry></mxCell>";
  const std::string xml = drawio_page(vertex("x", "Ship", kBpmnTask, 300, 0, 120, 80) +
                                      vertex("t", "Pay", kBpmnTask, 0, 0, 120, 80) + inside);
  ImportResult r = import_drawio(xml);
  const Element* kept = cell(r.model, "x");
  ASSERT_NE(kept, nullptr);
  EXPECT_EQ(kept->kind, "bpmn:task");
  EXPECT_FALSE(kept->on);
}

TEST(Cost, BpmnBoundaryEventsAttachWithNoLookupPerPair) {
  // Each activity's box is worked out once, not per boundary event: n tasks, each with a boundary event drawn as the page's child: half on their task's edge,
  // half on no activity.
  auto page = [](int n) {
    std::string cells;
    for (int i = 0; i < n; ++i) {
      const double x = 200.0 * (i % 20), y = 200.0 * (i / 20);
      const std::string id = std::to_string(i);
      cells += vertex("t" + id, "Task " + id, kBpmnTask, x, y, 120, 80);
      cells += vertex("b" + id, "", bpmn_event("boundInt", "timer"), i % 2 ? x + 105 : x + 60, i % 2 ? y + 65 : y + 120,
                      30, 30);
    }
    return drawio_page(cells);
  };
  {
    const Model few = import_drawio(page(2)).model;
    EXPECT_EQ(cell(few, "b1")->on, cell(few, "t1")->id);
    EXPECT_FALSE(cell(few, "b0")->on);
  }
  auto timed = [&](int n) {
    const std::string text = page(n);
    return test::fastest_seconds([&] { EXPECT_FALSE(import_drawio(text).model.elements.empty()); });
  };
  const double small = timed(50), large = timed(200);
  EXPECT_LT(large, 9 * small + 0.005) << small << " s for 50, " << large << " s for 200";
}

TEST(DrawioBpmn, AttachesBoundaryEventsToTheirActivity) {
  const std::string inside =
      "<mxCell id=\"b\" value=\"\" style=\"" + bpmn_event("boundInt", "error") +
      "\" vertex=\"1\" parent=\"t\"><mxGeometry x=\"1\" y=\"1\" width=\"30\" height=\"30\" relative=\"1\" "
      "as=\"geometry\"><mxPoint x=\"-40\" y=\"-15\" as=\"offset\"/></mxGeometry></mxCell>";
  const std::string xml = drawio_page(
      vertex("t", "Pay", std::string(kBpmnTask) + "taskMarker=service;", 100, 100, 120, 80) + inside +
      vertex("u", "Ship", kBpmnTask, 400, 100, 120, 80) +
      vertex("c", "", bpmn_event("boundNonint", "message"), 500, 165, 30, 30) +
      vertex("f", "", bpmn_event("boundInt", "timer"), 900, 900, 30, 30));
  ImportResult r = import_drawio(xml);
  const Element* on_pay = cell(r.model, "b");
  ASSERT_NE(on_pay, nullptr);
  EXPECT_EQ(on_pay->kind, "bpmn:boundary");
  // Holding its boundary event does not make the task a sub-process.
  EXPECT_EQ(cell(r.model, "t")->kind, "bpmn:servicetask");
  EXPECT_EQ(on_pay->on, cell(r.model, "t")->id);
  EXPECT_FALSE(on_pay->parent);  // beside its activity, not inside it
  EXPECT_FALSE(on_pay->style && on_pay->style->find("anchor"));
  EXPECT_EQ(fact_of(on_pay->facts, "trigger"), (std::vector<std::string>{"error"}));
  const Element* on_ship = cell(r.model, "c");
  EXPECT_EQ(on_ship->on, cell(r.model, "u")->id);
  EXPECT_EQ(fact_of(on_ship->facts, "interrupting"), (std::vector<std::string>{"false"}));
  EXPECT_FALSE(cell(r.model, "f")->on);
  EXPECT_NE(std::find_if(r.report.notes.begin(), r.report.notes.end(),
                         [](const std::string& n) { return n.find("attached to none: f") != std::string::npos; }),
            r.report.notes.end());
  // The event drawn inside its task is placed where draw.io drew it.
  bool pinned = false;
  for (const auto& h : r.model.views.begin()->hints)
    if (const auto* pin = std::get_if<PinAtHint>(&h); pin && pin->element == on_pay->id) {
      pinned = true;
      EXPECT_EQ(pin->x, 180);
      EXPECT_EQ(pin->y, 165);
    }
  EXPECT_TRUE(pinned);
}

TEST(DrawioBpmn, ReadsAChoreographyAsOneElementWithItsParticipants) {
  const std::string band = "shape=mxgraph.basic.rect;html=1;whiteSpace=wrap;";
  const std::string xml = drawio_page(
      vertex("p", "Buyer", "swimlane;html=1;", 0, 400, 400, 100) +
      vertex("c", "", "rounded=1;whiteSpace=wrap;html=1;childLayout=stackLayout;horizontalStack=0;", 0, 0, 120, 120) +
      vertex("c1", "Seller", band + "fillColor=#C0C0C0;", 0, 0, 120, 20, "c") +
      vertex("c2", "Order", std::string(kBpmnTask) + "isLoopMultiParallel=1;", 0, 20, 120, 80, "c") +
      vertex("c3", "Buyer", band + "fillColor=#ffffff;", 0, 100, 120, 20, "c") +
      vertex("s", "", bpmn_event("standard", "general"), 300, 0, 40, 40) + edge("f", "", kBpmnFlow, "s", "c2"));
  ImportResult r = import_drawio(xml);
  const Element* c = cell(r.model, "c");
  ASSERT_NE(c, nullptr);
  EXPECT_EQ(c->kind, "bpmn:choreographytask");
  EXPECT_EQ(c->name, "Order");
  EXPECT_FALSE(cell(r.model, "c1"));  // the bands and the task are drawn parts of it
  EXPECT_FALSE(cell(r.model, "c2"));
  EXPECT_EQ(fact_of(c->facts, "loop"), (std::vector<std::string>{"parallel"}));
  // Buyer is the page's pool; Seller, drawn only as a band, a pool that no view shows.
  const std::vector<std::string> participants = fact_of(c->facts, "party");
  ASSERT_EQ(participants.size(), 2u);
  EXPECT_EQ(participants[1], cell(r.model, "p")->id);
  const Element* seller = r.model.elements.find(participants[0]);
  ASSERT_NE(seller, nullptr);
  EXPECT_EQ(seller->kind, "bpmn:pool");
  EXPECT_EQ(seller->name, "Seller");
  EXPECT_EQ(fact_of(c->facts, "initiator"), (std::vector<std::string>{participants[1]}));
  EXPECT_EQ(find_fact(c->facts, "initiator")->value_kind, FactValueKind::Element);
  const auto& include = r.model.views.begin()->include;
  EXPECT_EQ(std::count(include.begin(), include.end(), seller->id), 0);
  // A line drawn to the inner task is drawn to the choreography.
  EXPECT_EQ(line(r.model, "f")->target.element, c->id);
}

TEST(DrawioBpmn, GivesAnEventSubProcessItsStartEvent) {
  const std::string xml = drawio_page(vertex(
      "e", "Cancel", std::string(kBpmnTask) + "bpmnShapeType=subprocess;outline=eventNonint;symbol=message;", 0, 0, 200,
      120));
  ImportResult r = import_drawio(xml);
  const Element* sub = cell(r.model, "e");
  ASSERT_NE(sub, nullptr);
  EXPECT_EQ(sub->kind, "bpmn:eventsubprocess");
  const Element* start = nullptr;
  for (const auto& el : r.model.elements)
    if (el.parent == sub->id) start = &el;
  ASSERT_NE(start, nullptr);
  EXPECT_EQ(start->kind, "bpmn:start");
  EXPECT_EQ(fact_of(start->facts, "trigger"), (std::vector<std::string>{"message"}));
  EXPECT_EQ(fact_of(start->facts, "interrupting"), (std::vector<std::string>{"false"}));
}

TEST(DrawioBpmn, WritesWhatItReadsAsDslThatReadsBack) {
  const std::string band = "shape=mxgraph.basic.rect;html=1;whiteSpace=wrap;";
  const std::string inside =
      "<mxCell id=\"b\" value=\"\" style=\"" + bpmn_event("boundNonint", "timer") +
      "\" vertex=\"1\" parent=\"t\"><mxGeometry x=\"1\" y=\"1\" width=\"30\" height=\"30\" relative=\"1\" "
      "as=\"geometry\"><mxPoint x=\"-40\" y=\"-15\" as=\"offset\"/></mxGeometry></mxCell>";
  const std::string xml = drawio_page(
      vertex("p", "Buyer", "swimlane;html=1;", 0, 600, 400, 100) +
      vertex("t", "Pay", std::string(kBpmnTask) + "taskMarker=user;isLoopMultiSeq=1;", 100, 100, 120, 80) + inside +
      vertex("g", "", "shape=mxgraph.bpmn.gateway2;html=1;outline=none;symbol=none;gwType=exclusive;", 300, 100, 50, 50) +
      vertex("d", "Order [paid]", "shape=mxgraph.bpmn.data2;html=1;", 100, 300, 40, 60) +
      vertex("c", "", "rounded=1;whiteSpace=wrap;html=1;childLayout=stackLayout;horizontalStack=0;", 400, 300, 120, 120) +
      vertex("c1", "Seller", band + "fillColor=#C0C0C0;", 0, 0, 120, 20, "c") +
      vertex("c2", "Ship", kBpmnTask, 0, 20, 120, 80, "c") + vertex("c3", "Buyer", band, 0, 100, 120, 20, "c") +
      edge("f", "", kBpmnFlow, "t", "g") +
      edge("ok", "big", std::string(kBpmnFlow) + "startArrow=diamondThin;startFill=0;", "g", "c2") +
      edge("da", "", "dashed=1;endArrow=open;html=1;", "d", "t"));
  ImportResult r = import_drawio(xml);
  const std::string text = dsl::print(r.model);
  SCOPED_TRACE(text);
  auto back = dsl::parse(text);
  // Until the bpmn library declares its kinds, they and their facts are only warned about.
  for (const auto& d : back.diagnostics) EXPECT_EQ(d.severity, dsl::Severity::Warning) << d.message;
  EXPECT_EQ(dsl::print(back.model), text);
  for (const char* id : {"t", "b", "d", "c"}) {
    const Element* read = cell(back.model, id);
    ASSERT_NE(read, nullptr) << id;
    EXPECT_EQ(read->kind, cell(r.model, id)->kind) << id;
    // Until then, too, an element-valued fact reads back as words: compare names and values.
    auto plain = [](const Facts& facts) {
      std::vector<std::pair<std::string, std::vector<std::string>>> out;
      for (const Fact& f : facts) out.emplace_back(f.name, f.values);
      return out;
    };
    EXPECT_EQ(plain(read->facts), plain(cell(r.model, id)->facts)) << id;
    EXPECT_EQ(read->on, cell(r.model, id)->on) << id;
  }
  EXPECT_EQ(line(back.model, "ok")->facts, line(r.model, "ok")->facts);
}

TEST(DrawioBpmn, MadeUpElementsTakeNoCellsIdAndAreNotExported) {
  // Cells whose ids are the ones the import would make up for a start event and a party.
  const std::string band = "shape=mxgraph.basic.rect;html=1;whiteSpace=wrap;";
  const std::string xml = drawio_page(
      vertex("e", "Cancel", std::string(kBpmnTask) + "bpmnShapeType=subprocess;outline=eventInt;symbol=error;", 0, 0,
             200, 120) +
      vertex("e#start", "Mine", "rounded=1;", 300, 0, 80, 40) + vertex("party:Seller", "Seller", "rounded=1;", 300, 100, 80, 40) +
      vertex("c", "", "rounded=1;whiteSpace=wrap;html=1;childLayout=stackLayout;horizontalStack=0;", 0, 300, 120, 120) +
      vertex("c1", "Seller", band + "fillColor=#C0C0C0;", 0, 0, 120, 20, "c") +
      vertex("c2", "Ship", kBpmnTask, 0, 20, 120, 80, "c") + vertex("c3", "Buyer", band, 0, 100, 120, 20, "c"));
  ImportResult r = import_drawio(xml);
  const Element* mine = cell(r.model, "e#start");
  ASSERT_NE(mine, nullptr);
  EXPECT_EQ(mine->name, "Mine");
  const Element* start = nullptr;
  for (const auto& el : r.model.elements)
    if (el.parent == cell(r.model, "e")->id) start = &el;
  ASSERT_NE(start, nullptr);
  EXPECT_NE(start->id, mine->id);
  EXPECT_EQ(start->kind, "bpmn:start");
  const std::vector<std::string> parties = fact_of(cell(r.model, "c")->facts, "party");
  ASSERT_EQ(parties.size(), 2u);
  EXPECT_NE(parties[0], cell(r.model, "party:Seller")->id);
  EXPECT_EQ(r.model.elements.find(parties[0])->kind, "bpmn:pool");
  // Each shape in the view once.
  const auto& include = r.model.views.begin()->include;
  EXPECT_EQ(std::set<std::string>(include.begin(), include.end()).size(), include.size());

  // draw.io draws the start event as its event sub-process's corner marker: no shape of its own.
  auto view = dd::test::ok(resolve_view(r.model, r.model.views.begin()->id));
  auto g = dd::test::ok(layout(view, create_measure()));
  const std::string drawio = export_drawio(r.model, {DrawioPage{r.model.views.begin()->id, g.nodes, g.edges}});
  EXPECT_EQ(drawio.find("id=\"" + start->id + "\""), std::string::npos);
  EXPECT_NE(drawio.find("Mine"), std::string::npos);
}

TEST(DrawioBpmn, KeepsAConditionsSpotAndExportsItAsTheLinesText) {
  const std::string cond =
      "<mxCell id=\"ok\" value=\"big\" style=\"" + std::string(kBpmnFlow) +
      "startArrow=diamondThin;startFill=0;\" edge=\"1\" parent=\"1\" source=\"g\" target=\"t\"><mxGeometry x=\"-0.5\" "
      "y=\"10\" relative=\"1\" as=\"geometry\"><mxPoint x=\"4\" y=\"6\" as=\"offset\"/></mxGeometry></mxCell>";
  const std::string xml = drawio_page(
      vertex("g", "", "shape=mxgraph.bpmn.gateway2;html=1;outline=none;symbol=none;gwType=exclusive;", 0, 0, 50, 50) +
      vertex("t", "Ship", kBpmnTask, 200, 0, 120, 80) +
      vertex("e", "Cancel", std::string(kBpmnTask) + "bpmnShapeType=subprocess;outline=eventInt;symbol=error;", 0, 200,
             200, 120) +
      cond);
  ImportResult r = import_drawio(xml);
  const Relationship* ok = line(r.model, "ok");
  ASSERT_TRUE(ok && ok->style);
  EXPECT_EQ(ok->label, std::optional<std::string>("big"));
  EXPECT_EQ(ok->style->find("labelAt") ? *ok->style->find("labelAt") : "", "-0.5,10");
  EXPECT_EQ(ok->style->find("labelOffset") ? *ok->style->find("labelOffset") : "", "4,6");
  const Element* sub = cell(r.model, "e");
  const Element* start = nullptr;
  for (const auto& el : r.model.elements)
    if (el.parent == sub->id) start = &el;
  ASSERT_NE(start, nullptr);

  // The start event prints and reads back with its mark.
  auto back = dsl::parse(dsl::print(r.model));
  for (const auto& d : back.diagnostics) EXPECT_EQ(d.severity, dsl::Severity::Warning) << d.message;
  const Element* start_back = back.model.elements.find(start->id);
  ASSERT_NE(start_back, nullptr);
  EXPECT_EQ(start_back->properties.find(kDrawioDerivedProperty) ? *start_back->properties.find(kDrawioDerivedProperty)
                                                                 : "",
            "1");

  auto drawio_of = [](const Model& m) {
    auto view = dd::test::ok(resolve_view(m, m.views.begin()->id));
    auto g = dd::test::ok(layout(view, create_measure()));
    return export_drawio(m, {DrawioPage{m.views.begin()->id, g.nodes, g.edges}});
  };
  const std::string drawio = drawio_of(r.model);
  EXPECT_NE(drawio.find("value=\"big\""), std::string::npos) << drawio;
  EXPECT_EQ(drawio.find("id=\"" + start->id + "\""), std::string::npos);

  // A line drawn to the start event gives it a shape of its own, so the line has an end.
  Model with_line = r.model;
  with_line.relationships.set("to_start", make_relationship("to_start", Endpoint{cell(r.model, "t")->id, std::nullopt},
                                                           Endpoint{start->id, std::nullopt}));
  const std::string drawn = drawio_of(with_line);
  EXPECT_NE(drawn.find("id=\"" + start->id + "\""), std::string::npos);
  // Read back, the sub-process holds that one start event, not another made for its marker.
  ImportResult again = import_drawio(drawn);
  const Element* sub_again = nullptr;
  for (const auto& el : again.model.elements)
    if (el.kind == "bpmn:eventsubprocess") sub_again = &el;
  ASSERT_NE(sub_again, nullptr);
  int starts = 0;
  for (const auto& el : again.model.elements)
    if (el.parent == sub_again->id && el.kind == "bpmn:start") ++starts;
  EXPECT_EQ(starts, 1) << drawn;
}

TEST(DrawioBpmn, APageThatBorrowsOnlyAnEndEventIsNotBpmn) {
  // draw.io's UML activity template: partitions, plain actions and BPMN's terminate end event.
  const std::string xml = drawio_page(
      vertex("p", "Lane 1", "swimlane;html=1;startSize=20;", 0, 0, 300, 400) +
      vertex("a", "Act", "rounded=1;whiteSpace=wrap;html=1;", 40, 40, 120, 40, "p") +
      vertex("f", "", bpmn_event("end", "terminate"), 80, 300, 30, 30, "p"));
  ImportResult r = import_drawio(xml);
  EXPECT_FALSE(cell(r.model, "p")->kind.starts_with("bpmn:"));
  EXPECT_EQ(cell(r.model, "f")->kind, "bpmn:end");
}

TEST(DrawioImport, UsesAStencilSetUnderTheCoresAlias) {
  dd::io::DrawioIndex index;
  index.sets.push_back({"drawio-test-set", "2.1.0"});
  index.styles.emplace("mxgraph.test.box", std::pair<std::size_t, std::string>(0, "box"));
  dd::io::DrawioOptions options;
  options.stencils = &index;
  const std::string xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Box" style="shape=mxgraph.test.box;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
  dd::io::ImportResult r = dd::io::import_drawio(xml, options);
  // library::preferred_library_alias's name for the set, as the web palette and MCP give it.
  ASSERT_TRUE(r.model.libraries);
  ASSERT_EQ(r.model.libraries->size(), 1u);
  EXPECT_EQ(r.model.libraries->front(), (LibraryUse{"drawio-test-set", "^2", "test_set"}));
}

TEST(Labels, StartABlockOpenedAfterTextOnANewLine) {
  // A browser draws `text<div>more</div>` on two lines; a block opened on an empty line adds none.
  EXPECT_EQ(html_to_text("this is a multi line&nbsp;<div>text</div><div>oh, even a 3-line !!</div>"),
            "this is a multi line\ntext\noh, even a 3-line !!");
  EXPECT_EQ(html_to_text("<div>a</div><div>b</div>"), "a\nb");
  EXPECT_EQ(html_to_text("a <p class=\"x\">b</p>c"), "a\nb\nc");
  EXPECT_EQ(html_to_text("a<divx>c<span>d"), "acd");  // not blocks
  EXPECT_EQ(html_to_text("a<br style=\"font-size: 16px;\">b<br\tclass=x/>c"), "a\nb\nc");
  EXPECT_EQ(io::html_line_font_styles("a<div><b>b</b></div>", 0), (std::vector<int>{0, 1}));
}

TEST(Drawio, FillsPlaceholdersFromTheContainersWhenAskedTo) {
  // draw.io fills a `placeholders="1"` cell's %name% from its own attributes, then its containers'.
  const std::string xml = drawio_page(
      R"(<object label="DOING" status="In progress" id="col"><mxCell style="swimlane;startSize=1;" vertex="1" parent="1">)"
      R"(<mxGeometry x="0" y="34" width="180" height="300" as="geometry"/></mxCell></object>)"
      R"(<object label="Task 4&lt;br&gt;%status%" placeholders="1" id="card"><mxCell style="html=1;" vertex="1" parent="col">)"
      R"(<mxGeometry x="20" y="20" width="140" height="80" as="geometry"/></mxCell></object>)"
      R"(<object label="%status% %owner%" owner="Ann" id="own"><mxCell style="html=1;" vertex="1" parent="col">)"
      R"(<mxGeometry x="20" y="120" width="140" height="80" as="geometry"/></mxCell></object>)");
  ImportResult r = import_drawio(xml);
  ASSERT_TRUE(cell(r.model, "card"));
  EXPECT_EQ(cell(r.model, "card")->name, "Task 4\nIn progress");
  // Without placeholders="1" only the cell's own attributes fill it, as before.
  ASSERT_TRUE(cell(r.model, "own"));
  EXPECT_EQ(cell(r.model, "own")->name, "%status% Ann");
}

TEST(Drawio, ReadsASwimlaneColourAsTheColourOfItsSwimlane) {
  const std::string xml = drawio_page(
      vertex("lane", "DONE", "swimlane;startSize=1;fillColor=#1BA1E2;strokeColor=none;verticalAlign=bottom;", 0, 0, 180,
             300) +
      vertex("card", "Task 7", "rounded=1;fillColor=swimlane;strokeColor=swimlane;fontColor=#FFFFFF;", 20, 20, 140, 80,
             "lane") +
      vertex("loose", "x", "fillColor=swimlane;fontColor=swimlane;", 300, 0, 80, 40));
  ImportResult r = import_drawio(xml);
  const Element* card = cell(r.model, "card");
  ASSERT_TRUE(card && card->style);
  EXPECT_EQ(*card->style->find("fill"), "#1BA1E2");
  // The swimlane's own `none` is its stroke.
  EXPECT_EQ(*card->style->find("stroke"), "none");
  // Outside any swimlane: white for a fill, black for a text colour.
  const Element* loose = cell(r.model, "loose");
  ASSERT_TRUE(loose && loose->style);
  EXPECT_EQ(*loose->style->find("fill"), "#ffffff");
  EXPECT_EQ(*loose->style->find("fontColor"), "#000000");
  // The swimlane fills its header alone, startSize deep, with a bold label (draw.io's stylesheet).
  const Element* lane = cell(r.model, "lane");
  ASSERT_TRUE(lane && lane->style);
  EXPECT_EQ(*lane->style->find("size"), "1");
  EXPECT_EQ(*lane->style->find("bodyFill"), "none");  // draw.io's unfilled body, said outright
  EXPECT_EQ(*lane->style->find("fontStyle"), "1");
}

TEST(Drawio, KeepsASwimlanesBodyFillAndAFontFamily) {
  const std::string xml = drawio_page(
      vertex("a", "A", "swimlane;swimlaneFillColor=#eeeeee;fontStyle=2;fontFamily=Permanent Marker;", 0, 0, 180, 300) +
      vertex("b", "B", "shape=swimlane;swimlaneFillColor=default;", 200, 0, 180, 300) +
      vertex("c", "C", "swimlane;startSize=abc;", 400, 0, 180, 300));
  ImportResult r = import_drawio(xml);
  const Element* a = cell(r.model, "a");
  ASSERT_TRUE(a && a->style);
  EXPECT_EQ(*a->style->find("size"), "23");  // draw.io's stylesheet
  EXPECT_EQ(*a->style->find("bodyFill"), "#eeeeee");
  EXPECT_EQ(*a->style->find("fontStyle"), "2");
  EXPECT_EQ(*a->style->find("fontFamily"), "Permanent Marker");
  const Element* b = cell(r.model, "b");
  ASSERT_TRUE(b && b->style);
  EXPECT_EQ(*b->style->find("size"), "40");  // mxGraph's own default, without the named style
  EXPECT_EQ(*b->style->find("bodyFill"), "#ffffff");
  const Element* c = cell(r.model, "c");
  ASSERT_TRUE(c && c->style);
  EXPECT_EQ(*c->style->find("size"), "23");
}

TEST(Drawio, LetsInlineCssWinOverTheElementItSitsOn) {
  // A browser draws `<b style="font-weight: normal">` plain: inline CSS wins over <b>.
  EXPECT_EQ(io::html_line_font_styles("<b style=\"font-weight: normal\">a</b><br><b>b</b>", 0), (std::vector<int>{0, 1}));
  // An element's own underline is undone by its CSS; an outer one's is not, CSS draws it through.
  EXPECT_EQ(io::html_line_font_styles("<u style=\"text-decoration: none\">a</u><br><u>b</u>", 0),
            (std::vector<int>{0, 4}));
  EXPECT_EQ(io::html_font_runs("<u>a<span style=\"text-decoration: none\">b</span></u>", 0),
            (std::vector<io::FontRun>{{2, 4}}));
  EXPECT_EQ(io::html_line_font_styles("<u>a<span style=\"text-decoration: none\">b</span></u><br>c", 0),
            (std::vector<int>{4, 0}));
  // A closed block lends its bits no further.
  EXPECT_EQ(io::html_line_font_styles("<div style=\"font-weight: bold\">a</div><div>b <i>c</i></div>", 0),
            (std::vector<int>{1, 0}));
  // Inline CSS alone is read, with no <b> or <i> in the label.
  const std::string xml = drawio_page(vertex(
      "a", "A&lt;br&gt;&lt;span style=&quot;font-weight: bold&quot;&gt;x&lt;/span&gt;", "html=1;", 0, 0, 80, 40));
  ImportResult r = import_drawio(xml);
  const Element* a = cell(r.model, "a");
  ASSERT_TRUE(a && a->style);
  ASSERT_TRUE(a->style->find("lineFontStyles"));
  EXPECT_EQ(*a->style->find("lineFontStyles"), "0,1");
  // Nesting past what the reading follows gives up on the styles, not on the label.
  std::string deep;
  for (int i = 0; i < 300; ++i) deep += "<span>";
  EXPECT_TRUE(io::html_line_font_styles("<b>x</b>" + deep + "y", 0).empty());
}

TEST(Drawio, TakesTheNearestSwimlanesColourAndSurvivesACycleOfParents) {
  const std::string xml = drawio_page(
      vertex("outer", "Board", "swimlane;fillColor=#f5f5f5;", 0, 0, 400, 400) +
      vertex("col", "Col", "swimlane;fillColor=#006600;", 10, 30, 180, 300, "outer") +
      vertex("card", "Card", "fillColor=swimlane;", 20, 20, 140, 80, "col") +
      R"(<object label="%x%" placeholders="1" id="p"><mxCell style="html=1;" vertex="1" parent="q">)"
      R"(<mxGeometry x="0" y="0" width="40" height="20" as="geometry"/></mxCell></object>)"
      R"(<object label="Q" id="q"><mxCell style="html=1;" vertex="1" parent="p">)"
      R"(<mxGeometry x="0" y="0" width="40" height="20" as="geometry"/></mxCell></object>)");
  ImportResult r = import_drawio(xml);
  const Element* card = cell(r.model, "card");
  ASSERT_TRUE(card && card->style);
  EXPECT_EQ(*card->style->find("fill"), "#006600");
  // The search up the cycle stops where it started: nothing fills %x%.
  ASSERT_TRUE(cell(r.model, "p"));
  EXPECT_EQ(cell(r.model, "p")->name, "%x%");
}

TEST(Drawio, ExportsASwimlanesHeaderBodyAndFontFamilyAndReadsThemBack) {
  auto doc = dsl::parse(R"(model {
  lane = process "Lane"
}
view v {
  include lane
}
style lane { shape swimlane fill "#ff0000" size 50 bodyFill "#00ff00" fontFamily "Courier New" }
)");
  ASSERT_TRUE(doc.diagnostics.empty()) << doc.diagnostics.front().message;
  auto v2 = dd::test::ok(resolve_view(doc.model, "v"));
  auto g2 = dd::test::ok(layout(v2, create_measure()));
  const std::string drawio = export_drawio(doc.model, {DrawioPage{"v", g2.nodes, g2.edges}});
  EXPECT_NE(drawio.find("startSize=50;"), std::string::npos) << drawio;
  EXPECT_NE(drawio.find("swimlaneFillColor=#00ff00;"), std::string::npos) << drawio;
  EXPECT_NE(drawio.find("fontFamily=Courier New;"), std::string::npos) << drawio;
  EXPECT_EQ(drawio.find(";size=50"), std::string::npos) << drawio;
  ImportResult again = import_drawio(drawio);
  const Element* lane = nullptr;
  for (const auto& e : again.model.elements)
    if (e.name == "Lane") lane = &e;
  ASSERT_TRUE(lane && lane->style) << drawio;
  EXPECT_EQ(*lane->style->find("size"), "50");
  EXPECT_EQ(*lane->style->find("bodyFill"), "#00ff00");
  EXPECT_EQ(*lane->style->find("fontFamily"), "Courier New");
  // Without a bodyFill the body takes the fill, in draw.io too; a line's font goes with it.
  auto plain = dsl::parse(R"(model {
  lane = process "Lane"
  other = process "Other"
  ab = lane -> other "x"
}
view v {
  include *
}
style lane { shape swimlane fill "#ff0000" size 50 }
style ab { fontFamily "Courier New" }
)");
  ASSERT_TRUE(plain.diagnostics.empty()) << plain.diagnostics.front().message;
  auto v3 = dd::test::ok(resolve_view(plain.model, "v"));
  auto g3 = dd::test::ok(layout(v3, create_measure()));
  const std::string out = export_drawio(plain.model, {DrawioPage{"v", g3.nodes, g3.edges}});
  EXPECT_NE(out.find("swimlaneFillColor=#ff0000;"), std::string::npos) << out;
  EXPECT_NE(out.find("edgeStyle"), std::string::npos) << out;
  ImportResult back = import_drawio(out);
  const Relationship* line = nullptr;
  for (const auto& r : back.model.relationships) line = &r;
  ASSERT_TRUE(line && line->style) << out;
  ASSERT_TRUE(line->style->find("fontFamily")) << out;
  EXPECT_EQ(*line->style->find("fontFamily"), "Courier New");
}

TEST(Cost, StyledHtmlLabelsAreReadInLinearTime) {
  // draw.io writes each line of a label as a <div>; with a <b> in it the label's styles are read.
  auto html = [](int n) {
    std::string h = "<b>x</b>";
    for (int i = 0; i < n; ++i) h += "<div>a <span>b</span></div>";
    return h;
  };
  const std::string s = html(2000), l = html(16000);
  const double small = test::fastest_seconds([&] { EXPECT_FALSE(io::html_line_font_styles(s, 0).empty()); });
  const double large = test::fastest_seconds([&] { EXPECT_FALSE(io::html_line_font_styles(l, 0).empty()); });
  // Linear is 8x; an open-element stack that grows a line at a time was 30x and more.
  EXPECT_LT(large, 14 * small + 0.002) << small << " s for 2000 lines, " << large << " s for 16000";
}

namespace {

/// A UML message from `source` to `target` (either may be empty: a found or lost message) whose
/// one waypoint, and its loose end, are at `y`.
std::string sequence_message(const std::string& id, const std::string& value, const std::string& style,
                             const std::string& source, const std::string& target, double y) {
  return "<mxCell id=\"" + id + "\" value=\"" + value + "\" style=\"edgeStyle=sequenceEdgeStyle;" + style +
         "\" edge=\"1\" parent=\"1\"" + (source.empty() ? "" : " source=\"" + source + "\"") +
         (target.empty() ? "" : " target=\"" + target + "\"") + "><mxGeometry relative=\"1\" as=\"geometry\"><mxPoint x=\"0\" y=\"" +
         js_number_string(y) + "\" as=\"" + (source.empty() ? "sourcePoint" : "targetPoint") +
         "\"/><Array as=\"points\"><mxPoint x=\"0\" y=\"" + js_number_string(y) + "\"/></Array></mxGeometry></mxCell>";
}

const std::string kLifeline = "shape=umlLifeline;perimeter=lifelinePerimeter;container=1;";
const std::string kBar = "html=1;perimeter=orthogonalPerimeter;targetShapes=umlLifeline;";

/// The steps of a scenario as text, one per step.
std::vector<std::string> step_texts(const Scenario& scenario) {
  std::vector<std::string> out;
  for (const auto& step : scenario.steps) {
    if (const auto* m = std::get_if<SequenceMessage>(&step)) {
      std::string arrow = m->style == MessageStyle::Reply ? "-->" : m->style == MessageStyle::Async ? "->>" : "->";
      std::string from = m->from_end == dd::MessageEnd::Found ? "found" : m->from;
      std::string to = m->to_end == dd::MessageEnd::Lost ? "lost" : m->to;
      out.push_back(from + " " + arrow + (m->create ? " new " : " ") + to + " " + m->label.value_or(""));
    } else if (const auto* a = std::get_if<SequenceActivation>(&step)) {
      out.push_back((a->activate ? "activate " : "deactivate ") + a->element);
    } else if (const auto* d = std::get_if<SequenceDestroy>(&step)) {
      out.push_back("destroy " + d->element);
    } else {
      out.push_back("?");
    }
  }
  return out;
}

}  // namespace

TEST(Drawio, ReadsAPageOfOnlyASequenceDiagramAsAScenario) {
  // Lifelines with an activation bar, messages between them (a call into the bar's top, a
  // return out of its foot, asynchronous ones, one with its label on a cell of its own, a found
  // and a lost one), a lifeline created by a message into its head and one destroyed at the end.
  const std::string xml = drawio_page(
      // Written out of their order across the page, which the participants take.
      vertex("b", ":Server", kLifeline, 200, 0, 100, 400) +
      vertex("a", "", kLifeline + "participant=umlActor;", 0, 0, 100, 400) +
      vertex("c", ":Session", kLifeline, 400, 140, 100, 200) + vertex("bar", "", kBar, 45, 60, 10, 200, "b") +
      vertex("x", "", "shape=umlDestroy;", 35, 180, 30, 30, "c") +
      sequence_message("m1", "login", "endArrow=block;entryX=0;entryY=0;entryDy=5;", "a", "bar", 0) +
      sequence_message("m2", "", "endArrow=open;", "bar", "c", 160) + edge_label("m2l", "m2", "open", 0.2) +
      sequence_message("m3", "ping", "endArrow=open;", "bar", "c", 250) +
      sequence_message("m4", "ok", "dashed=1;endArrow=open;exitX=0;exitY=1;exitDy=-5;", "bar", "a", 0) +
      sequence_message("m5", "tick", "endArrow=block;", "", "b", 30) +
      sequence_message("m6", "bye", "endArrow=block;", "a", "", 380));
  ImportResult r = import_drawio(xml);
  const Scenario* scenario = r.model.scenarios.find("Main");
  ASSERT_NE(scenario, nullptr);
  // The participants, as the PlantUML importer writes them.
  const Element* actor = r.model.elements.find("lifeline");
  const Element* server = r.model.elements.find("Server");
  const Element* session = r.model.elements.find("Session");
  ASSERT_TRUE(actor && server && session);
  EXPECT_EQ(actor->kind, "person");
  EXPECT_EQ(actor->shape, std::optional<std::string>("actor"));
  EXPECT_EQ(server->kind, "component");
  EXPECT_EQ(server->shape, std::optional<std::string>("rect"));
  EXPECT_EQ(server->name, ":Server");
  EXPECT_TRUE(r.model.relationships.empty());
  const View& view = *r.model.views.find("Main");
  EXPECT_EQ(view.scenario, std::optional<ElementId>("Main"));
  EXPECT_EQ(view.layout.algorithm, "sequence");
  // The view draws every participant, in the order across the page, which is not the order the
  // steps first name them (the found message is to the server).
  EXPECT_TRUE(view.include.empty());
  EXPECT_EQ(view.hints, (std::vector<LayoutHint>{OrderHint{{"lifeline", "Server", "Session"}}}));
  EXPECT_EQ(step_texts(*scenario), (std::vector<std::string>{
                                       "found -> Server tick",
                                       "lifeline -> Server login",
                                       "activate Server",
                                       "Server ->> new Session open",
                                       "Server ->> Session ping",
                                       "Server --> lifeline ok",
                                       "deactivate Server",
                                       "destroy Session",
                                       "lifeline -> lost bye",
                                   }));
  // Printed and read again, it is the same scenario.
  auto again = dsl::parse(dsl::print(r.model));
  ASSERT_TRUE(again.diagnostics.empty()) << again.diagnostics.front().message;
  ASSERT_TRUE(again.model.scenarios.find("Main"));
  EXPECT_EQ(again.model.scenarios.find("Main")->steps, scenario->steps);
  dd::test::ok(resolve_view(again.model, "Main"));
}

TEST(Drawio, ReadsASequenceDiagramScenarioOnlyWhenItIsAllItHolds) {
  // Lifelines that start together, or a hand's slip apart: a message at their heads' foot
  // creates neither.
  for (double b_top : {0.0, 2.0}) {
    ImportResult together = import_drawio(drawio_page(vertex("a", "A", kLifeline, 0, 0, 100, 300) +
                                                      vertex("b", "B", kLifeline, 200, b_top, 100, 300) +
                                                      sequence_message("m", "first", "", "a", "b", 10)));
    ASSERT_TRUE(together.model.scenarios.find("Main"));
    EXPECT_EQ(step_texts(*together.model.scenarios.find("Main")), (std::vector<std::string>{"A -> B first"})) << b_top;
    // The report says the page was read as a scenario.
    EXPECT_TRUE(std::ranges::any_of(together.report.notes, [](const std::string& n) {
      return n.find("1 pages that draw only a sequence diagram were read as scenarios, with 1 messages") != std::string::npos;
    }));
  }

  // A destruction drawn inside its bar ends the bar; a coloured bar is noted as a look not kept.
  ImportResult inside = import_drawio(drawio_page(
      vertex("a", "A", kLifeline, 0, 0, 100, 300) + vertex("b", "B", kLifeline, 200, 0, 100, 300) +
      vertex("bar", "", kBar + "fillColor=#f8cecc;", 45, 80, 10, 120, "b") +
      vertex("x", "", "shape=umlDestroy;whiteSpace=wrap;html=1;strokeWidth=3;targetShapes=umlLifeline;", 35, 180, 30, 30, "b") +
      sequence_message("m", "go", "entryX=0;entryY=0;entryDy=5;", "a", "bar", 0)));
  ASSERT_TRUE(inside.model.scenarios.find("Main"));
  EXPECT_EQ(step_texts(*inside.model.scenarios.find("Main")),
            (std::vector<std::string>{"A -> B go", "activate B", "deactivate B", "destroy B"}));
  EXPECT_TRUE(inside.report.dropped.empty());
  EXPECT_TRUE(std::ranges::any_of(inside.report.notes, [](const std::string& n) {
    return n.find("colours, fonts, widths and end marks") != std::string::npos;
  }));

  // draw.io's own destruction, on a page with no colours, is no look lost.
  ImportResult stock = import_drawio(drawio_page(
      vertex("a", "A", kLifeline, 0, 0, 100, 300) + vertex("b", "B", kLifeline, 200, 0, 100, 300) +
      vertex("x", "", "shape=umlDestroy;whiteSpace=wrap;html=1;strokeWidth=3;targetShapes=umlLifeline;", 35, 250, 30, 30, "b") +
      sequence_message("m", "go", "endArrow=block;", "a", "b", 100)));
  ASSERT_TRUE(stock.model.scenarios.find("Main"));
  EXPECT_FALSE(std::ranges::any_of(stock.report.notes, [](const std::string& n) {
    return n.find("are not kept") != std::string::npos;
  }));

  // A bar of negative height is read safely.
  ImportResult negative = import_drawio(drawio_page(vertex("a", "A", kLifeline, 0, 0, 100, 300) +
                                                    vertex("b", "B", kLifeline, 200, 0, 100, 300) +
                                                    vertex("bar", "", kBar, 45, 80, 10, -100, "b") +
                                                    sequence_message("m", "go", "", "a", "bar", 100)));
  ASSERT_TRUE(negative.model.scenarios.find("Main"));
  EXPECT_EQ(step_texts(*negative.model.scenarios.find("Main")),
            (std::vector<std::string>{"A -> B go", "activate B", "deactivate B"}));

  // A destruction with steps after it on its lifeline cannot be written, and the report says so.
  ImportResult early = import_drawio(drawio_page(vertex("a", "A", kLifeline, 0, 0, 100, 300) +
                                                 vertex("b", "B", kLifeline, 200, 0, 100, 300) +
                                                 vertex("x", "", "shape=umlDestroy;", 35, 60, 30, 30, "b") +
                                                 sequence_message("m", "late", "", "a", "b", 200)));
  ASSERT_TRUE(early.model.scenarios.find("Main"));
  EXPECT_EQ(step_texts(*early.model.scenarios.find("Main")), (std::vector<std::string>{"A -> B late"}));
  EXPECT_FALSE(early.report.dropped.empty());

  // Anything a scenario has no place for keeps the page as drawn: its lifelines stay pinned
  // boxes and its messages lines.
  auto kept = [](const std::string& extra, const std::string& message_style = "") {
    ImportResult r = import_drawio(drawio_page(vertex("a", "A", kLifeline, 0, 0, 100, 300) +
                                               vertex("b", "B", kLifeline, 200, 0, 100, 300) + extra +
                                               sequence_message("m", "call", message_style, "a", "b", 100)));
    const Element* a = r.model.elements.find("A");
    return r.model.scenarios.empty() && a && a->shape == std::optional<std::string>("lifeline") &&
           r.model.relationships.find("A->B");
  };
  EXPECT_TRUE(kept(vertex("n", "Note", "shape=note;", 400, 0, 80, 40))) << "a note";
  EXPECT_TRUE(kept(vertex("o", "", "ellipse;", 45, 50, 10, 10, "b"))) << "a marker on a lifeline";
  EXPECT_TRUE(kept(vertex("l", "busy", kBar, 45, 50, 10, 100, "b"))) << "a bar with a label";
  EXPECT_TRUE(kept("<mxCell id=\"bad\" value=\"\" style=\"" + kBar +
                   "\" vertex=\"1\" parent=\"b\"><mxGeometry x=\"45\" y=\"abc\" width=\"10\" height=\"100\" "
                   "as=\"geometry\"/></mxCell>"))
      << "a bar at no y";
  EXPECT_TRUE(kept(vertex("b", "B", kLifeline, 400, 0, 100, 300))) << "a repeated id";
  EXPECT_TRUE(kept(edge_label("end", "m", "1..*", -1))) << "a label at a message's end";
  EXPECT_TRUE(kept(sequence_message("m", "again", "", "a", "b", 200))) << "a repeated message id";
  EXPECT_TRUE(kept("<UserObject label=\"call\" tooltip=\"why\" id=\"u\"><mxCell style=\"edgeStyle=sequenceEdgeStyle;\" "
                   "edge=\"1\" parent=\"1\" source=\"a\" target=\"b\"><mxGeometry relative=\"1\" as=\"geometry\"/>"
                   "</mxCell></UserObject>"))
      << "a message with custom data";
}

TEST(Drawio, KeepsTheSpotOfALabelCellOnALine) {
  // A label dragged off the middle of a line is a cell of its own on the line (edgeLabel), with
  // its spot in its geometry: along the line, off it, and an offset.
  const std::string xml = drawio_page(
      vertex("a", "", "rounded=1;", 100, 150, 120, 60) + vertex("b", "", "rounded=1;", 400, 220, 120, 60) +
      R"(<mxCell id="e" edge="1" parent="1" source="a" target="b" style="edgeStyle=orthogonalEdgeStyle;entryX=0;entryY=0.5;">)"
      R"(<mxGeometry relative="1" as="geometry"/></mxCell>)"
      R"(<mxCell id="l" value="moved" style="edgeLabel;html=1;" vertex="1" connectable="0" parent="e">)"
      R"(<mxGeometry x="0.0174" y="3" relative="1" as="geometry"><mxPoint x="27" y="53" as="offset"/></mxGeometry></mxCell>)");
  ImportResult r = import_drawio(xml);
  const Relationship* e = line(r.model, "e");
  ASSERT_TRUE(e && e->style);
  EXPECT_EQ(e->label, std::optional<std::string>("moved"));
  ASSERT_TRUE(e->style->find("labelAt"));
  EXPECT_EQ(*e->style->find("labelAt"), "0.0174,3");
  ASSERT_TRUE(e->style->find("labelOffset"));
  EXPECT_EQ(*e->style->find("labelOffset"), "27,53");
  // Two label cells make one label, which has no one spot: it goes in the middle as before.
  const std::string two = drawio_page(
      vertex("a", "", "rounded=1;", 100, 150, 120, 60) + vertex("b", "", "rounded=1;", 400, 220, 120, 60) +
      R"(<mxCell id="e" edge="1" parent="1" source="a" target="b" style=""><mxGeometry relative="1" as="geometry"/></mxCell>)"
      R"(<mxCell id="l1" value="one" style="edgeLabel;" vertex="1" parent="e"><mxGeometry x="0.5" relative="1" as="geometry"/></mxCell>)"
      R"(<mxCell id="l2" value="two" style="edgeLabel;" vertex="1" parent="e"><mxGeometry x="-0.5" relative="1" as="geometry"/></mxCell>)");
  ImportResult r2 = import_drawio(two);
  const Relationship* e2 = line(r2.model, "e");
  ASSERT_TRUE(e2);
  EXPECT_FALSE(e2->style && e2->style->find("labelAt"));
  // The edge's own text keeps the edge's spot, beside a cell.
  const std::string own = drawio_page(
      vertex("a", "", "rounded=1;", 100, 150, 120, 60) + vertex("b", "", "rounded=1;", 400, 220, 120, 60) +
      R"(<mxCell id="e" value="own" edge="1" parent="1" source="a" target="b" style="">)"
      R"(<mxGeometry x="0.25" relative="1" as="geometry"/></mxCell>)"
      R"(<mxCell id="l" value="cell" style="edgeLabel;" vertex="1" parent="e"><mxGeometry x="-0.5" relative="1" as="geometry"/></mxCell>)");
  ImportResult r3 = import_drawio(own);
  const Relationship* e3 = line(r3.model, "e");
  ASSERT_TRUE(e3 && e3->style && e3->style->find("labelAt"));
  EXPECT_EQ(*e3->style->find("labelAt"), "0.25");
  // A UML association whose own text is its source end's: the line's label is the cell, at its spot.
  const std::string uml = drawio_page(
      vertex("a", "", "rounded=0;", 100, 150, 120, 60) + vertex("b", "", "rounded=0;", 400, 150, 120, 60) +
      R"(<mxCell id="e" value="1" edge="1" parent="1" source="a" target="b" style="endArrow=none;html=1;">)"
      R"(<mxGeometry x="-1" relative="1" as="geometry"/></mxCell>)"
      R"(<mxCell id="l" value="owns" style="edgeLabel;" vertex="1" parent="e"><mxGeometry x="0.3" y="-10" relative="1" as="geometry"/></mxCell>)");
  ImportResult r4 = import_drawio(uml);
  const Relationship* e4 = line(r4.model, "e");
  ASSERT_TRUE(e4);
  EXPECT_EQ(e4->label, std::optional<std::string>("owns"));
  ASSERT_TRUE(e4->style && e4->style->find("labelAt"));
  EXPECT_EQ(*e4->style->find("labelAt"), "0.3,-10");
}

}  // namespace io_test
