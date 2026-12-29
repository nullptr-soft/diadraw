// Values a document controls (style keys, theme keys, library kind colours) end up in SVG
// attributes. Whatever they hold, the rendered SVG keeps them as attribute values: no markup, no
// event handler and no other attribute can come out of one. Hosts put the SVG into a page (the web
// canvas sets it as markup), so a value that broke out would run script there.

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/io/drawio_stencil.hpp"
#include "diadraw/io/xml.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace svg_escape_test {

using namespace dd;

namespace {

    /// Breaks out of a double-quoted attribute, adds a handler and opens a script element. No `;`,
    /// so it stays one value in an inline `style "k=v;k=v"`, and no `(`, so it stays a paint.
    const std::string kPayload = R"dd(#f00"/><script>alert`1`</script><g onload="alert`2`)dd";
    /// The payload as a DSL string literal.
    const std::string kQuoted = R"dd("#f00\"/><script>alert`1`</script><g onload=\"alert`2`")dd";

    using dd::test::contains;
    using dd::test::render;

    /// The model `text` declares. The payload is no colour, so a colour key that holds it warns
    /// (and an inline style keeps it all the same); any other diagnostic fails the test.
    Model parse_ok(const std::string& text)
    {
        auto r = dsl::parse(text);
        for (const auto& d : r.diagnostics) {
            if (d.severity != dsl::Severity::Warning || !d.message.starts_with("\"#f00\"")) {
                ADD_FAILURE() << d.line << ":" << d.column << " " << d.message;
            }
        }
        return r.model;
    }

    std::string replaced(std::string text, std::string_view mark, const std::string& with)
    {
        for (auto at = text.find(mark); at != std::string::npos;
            at = text.find(mark, at + with.size())) {
            text.replace(at, mark.size(), with);
        }
        return text;
    }

    /// Replaces every `$P` in a DSL template with the payload as a string literal, and every `$I`
    /// with it escaped for the inside of one (an inline `style "k=v"`).
    std::string with_payload(std::string text)
    {
        const std::string inner = kQuoted.substr(1, kQuoted.size() - 2);
        return replaced(replaced(std::move(text), "$P", kQuoted), "$I", inner);
    }

    /// Parses `svg` and checks that it holds nothing but the markup the renderer writes: no script
    /// element, no event handler attribute, and no value escaped twice (a value escaped once holds
    /// no entity once parsed). Returns how many attribute values hold the payload, which shows the
    /// values arrived intact, escaped rather than dropped.
    int checked_payload_attributes(const std::string& svg)
    {
        EXPECT_FALSE(contains(svg, "<script")) << svg;
        EXPECT_FALSE(contains(svg, "onload=\"")) << svg;
        auto doc = io::parse_xml(svg);
        int intact = 0;
        io::walk_xml(*doc, [&](const io::XmlNode& node) {
            EXPECT_NE(node.name, "script");
            for (const auto& [name, value] : node.attrs) {
                EXPECT_FALSE(name.starts_with("on")) << name << " on <" << node.name << ">";
                for (const char* entity : { "&amp;", "&lt;", "&gt;", "&quot;" }) {
                    EXPECT_FALSE(contains(value, entity))
                        << name << "=\"" << value << "\" is escaped twice";
                }
                if (contains(value, kPayload)) {
                    ++intact;
                }
            }
        });
        return intact;
    }

} // namespace

TEST(SvgEscaping, InlineElementStyles)
{
    // Base shapes, a person, a styled container and a sideways swimlane all draw from Paint.
    auto model = parse_ok(with_payload(R"dd(theme drawio
model {
  a = system "A" prop "drawio.id" "d1"
  p = person "P" prop "drawio.id" "d2"
  c = container "C" prop "drawio.id" "d3" {
    inner = component "Inner" prop "drawio.id" "d4"
  }
  pool = process "Pool" prop "drawio.id" "d5" {
    step = process "Step"
  }
}
view all { include * }
style a { fill "$I" stroke "$I" fontColor "$I" dashed true dashPattern "$I" }
style p { fill "$I" stroke "$I" fontColor "$I" }
style c { fill "$I" stroke "$I" fontColor "$I" shape swimlane }
style c.inner { fill "$I" fontColor "$I" shape cylinder }
style pool { shape swimlane horizontal false fill "$I" stroke "$I" fontColor "$I" })dd"));
    EXPECT_GE(checked_payload_attributes(render(model, "all")), 10);
}

TEST(SvgEscaping, RelationshipStylesAndTheirEnds)
{
    auto model = parse_ok(with_payload(R"dd(theme drawio
model {
  a = system "A"
  b = system "B"
  c = system "C"
  a_b = a -> b "calls" prop "drawio.id" "d6"
  b_c = b -> c "next" prop "drawio.id" "d7"
}
view all { include * }
style a_b { stroke "$I" fontColor "$I" dashed true dashPattern "$I" startArrow diamond endArrow oval double true }
style b_c { stroke "$I" endArrow ERzeroToMany startArrow circlePlus startFill false })dd"));
    std::string svg = render(model, "all");
    EXPECT_GE(checked_payload_attributes(svg), 6);
    // Every end a line points at is a marker the SVG defines.
    int ends = 0;
    const std::string ref = "marker-end=\"url(#";
    for (auto at = svg.find(ref); at != std::string::npos; at = svg.find(ref, at + 1)) {
        const auto from = at + ref.size();
        const std::string id = svg.substr(from, svg.find(')', from) - from);
        EXPECT_TRUE(contains(svg, "<marker id=\"" + id + "\"")) << id;
        ++ends;
    }
    EXPECT_GE(ends, 2);
}

TEST(SvgEscaping, StyleBlocks)
{
    auto model = parse_ok(with_payload(R"dd(style * { fill $P stroke $P fontColor $P }
style container { fill $P stroke $P fontColor $P strokeWidth 2 }
style relationship { stroke $P fontColor $P }
model {
  s = system "S" {
    web = container "Web"
    api = container "API"
  }
  s.web -> s.api "uses"
  group "Group" { x = component "X" }
}
view all { include * })dd"));
    EXPECT_GE(checked_payload_attributes(render(model, "all")), 6);
}

TEST(SvgEscaping, DeclaredThemes)
{
    auto model = parse_ok(with_payload(R"dd(theme evil extends drawio {
  background $P
  fontFamily $P
  boundary $P
  boundaryText $P
  surface $P
  dividerFill $P
  labelText $P
  style * { fill $P stroke $P fontColor $P }
  style person { fill $P stroke $P fontColor $P }
  style note { fill $P stroke $P fontColor $P }
  style tag "external" { fill $P }
  style relationship { stroke $P fontColor $P }
}
theme evil
model {
  user = person "User"
  s = system "S" {
    web = container "Web"
    api = container "API"
  }
  ext = system "Ext" tag "external"
  user_web = user -> s.web "visits" prop "drawio.id" "d8"
  s.web -> s.api "calls"
  s.api -> ext "pays"
  login = scenario {
    user -> s.web "Log in"
    activate s.web
    alt "valid" {
      s.web --> user "Welcome"
      note "token issued" over s.web s.api
    }
    deactivate s.web
    divider "Later"
    delay "5 minutes"
    ref "Logout" over user s.web
  }
}
view all {
  include *
  note n "A note" below user
  box b "A box" around s.web s.api
  text "A caption"
}
view seq of login {
  include user s.web s.api
  layout sequence
}
style user_web { endArrow block endFill false })dd"));
    EXPECT_GE(checked_payload_attributes(render(model, "all")), 10);
    EXPECT_GE(checked_payload_attributes(render(model, "seq")), 8);
}

TEST(SvgEscaping, OrdinaryValuesAreEscapedOnce)
{
    auto model = parse_ok(R"dd(theme brand {
  fontFamily "Ann & \"Bob\" Sans"
}
theme brand
style a { fill "#123456" stroke "#abcdef" }
model { a = system "A" }
view all { include * })dd");
    std::string svg = render(model, "all");
    EXPECT_TRUE(contains(svg, "font-family=\"Ann &amp; &quot;Bob&quot; Sans\"")) << svg;
    EXPECT_TRUE(contains(svg, "fill=\"#123456\" stroke=\"#abcdef\"")) << svg;
    EXPECT_EQ(checked_payload_attributes(svg), 0);
}

TEST(SvgEscaping, Decorations)
{
    auto model = parse_ok(with_payload(R"dd(model { a = system "A" }
view all {
  include *
  note n "Note" below a { fill $P stroke $P fontColor $P dashed true dashPattern $P }
  text "Text" { fill $P stroke $P fontColor $P }
  box b "Box" around a { fill $P stroke $P fontColor $P dashPattern $P }
})dd"));
    EXPECT_GE(checked_payload_attributes(render(model, "all")), 8);
}

TEST(SvgEscaping, HostThemesAndLibraryKinds)
{
    // A host's own theme (a settings panel, a library theme) and library kinds' colours.
    Theme theme = default_theme();
    theme.background = kPayload;
    theme.edge = kPayload;
    theme.font_family = kPayload;
    theme.rules.push_back({ StyleTarget::Elements, std::nullopt, std::nullopt,
        Style { { "fill", kPayload }, { "stroke", kPayload }, { "fontColor", kPayload } } });
    finish_theme(theme);
    RenderOptions options;
    options.theme = &theme;
    options.kinds = [](const std::string& kind) -> std::optional<KindArt> {
        if (kind != "acme:box") {
            return std::nullopt;
        }
        KindArt art;
        art.fill = kPayload;
        art.stroke = kPayload;
        art.text = kPayload;
        art.stereotype = kPayload;
        return art;
    };
    // The document has no `use` for the library: the parser warns, and the host resolves the kind.
    auto model = dsl::parse(R"dd(model {
  a = acme:box "A"
  b = system "B"
  a -> b "uses"
}
view all { include * })dd")
                     .model;
    EXPECT_GE(checked_payload_attributes(render(model, "all", options)), 6);
    options.theme = nullptr;
    EXPECT_GE(checked_payload_attributes(render(model, "all", options)), 3);
}

TEST(SvgEscaping, LineSamples)
{
    Style style;
    style.set("stroke", kPayload);
    style.set("dashed", "1");
    style.set("dashPattern", kPayload);
    style.set("endArrow", "diamond");
    Theme theme = default_theme();
    theme.background = kPayload;
    theme.surface = kPayload;
    std::string svg = line_sample_svg(style, 60, 20, theme);
    EXPECT_GE(checked_payload_attributes(svg), 3);
}

TEST(SvgEscaping, DrawioStencils)
{
    // A stencil library's colours, dash pattern, line join and cap become attributes of the shape's
    // drawing.
    auto set = io::convert_stencil_set(R"dd(<shapes name="mxgraph.Evil">
    <shape name="Box" w="20" h="10"><foreground>
      <fillcolor color="#f00&quot;/&gt;&lt;script&gt;alert`1`&lt;/script&gt;&lt;g onload=&quot;alert`2`"/>
      <strokecolor color="#f00&quot;/&gt;&lt;script&gt;alert`1`&lt;/script&gt;&lt;g onload=&quot;alert`2`"/>
      <dashed dashed="1"/>
      <dashpattern pattern="#f00&quot;/&gt;&lt;script&gt;alert`1`&lt;/script&gt;&lt;g onload=&quot;alert`2`"/>
      <linejoin join="#f00&quot;/&gt;&lt;script&gt;alert`1`&lt;/script&gt;&lt;g onload=&quot;alert`2`"/>
      <linecap cap="#f00&quot;/&gt;&lt;script&gt;alert`1`&lt;/script&gt;&lt;g onload=&quot;alert`2`"/>
      <rect x="0" y="0" w="20" h="10"/><fillstroke/>
    </foreground></shape>
  </shapes>)dd",
        "evil.xml");
    ASSERT_EQ(set.shapes.size(), 1u);
    EXPECT_EQ(checked_payload_attributes("<svg>" + set.shapes[0].body + "</svg>"), 5);
}

// A paint may name a picture to fetch (`url(…)`): the page that shows the SVG would ask for it.
TEST(SvgPaints, NothingIsFetchedForAStyle)
{
    for (const char* paint : { "url(https://x.test/a.svg#p)", "URL('https://x.test/a')",
             "light-dark(#fff, url(//x.test/a))", "image-set(url(//x.test/a) 1x)",
             "u\\\\72l(//x.test/a)" }) {
        const std::string text = R"dd(theme evil extends drawio {
  background "$U"
  boundary "$U"
  labelText "$U"
  style * { fill "$U" stroke "$U" fontColor "$U" }
}
theme evil
model {
  a = system "A" prop "drawio.id" "d1"
  c = system "C" { inner = container "Inner" }
  a -> c.inner "uses"
}
view all {
  include *
  legend
  note n "Note" below a { fill "$U" stroke "$U" fontColor "$U" }
}
style a { fill "$U" stroke "$U" fontColor "$U" iconBackground "$U" }
style c { shape swimlane bodyFill "$U" }
style relationship { stroke "$U" fontColor "$U" })dd";
        const std::string svg = render(dsl::parse(replaced(text, "$U", paint)).model, "all");
        EXPECT_TRUE(contains(svg, "Inner") && contains(svg, "dd-legend")) << svg;
        EXPECT_FALSE(contains(svg, "x.test")) << svg;
    }
}

TEST(SvgPaints, NothingIsFetchedForALibrarysDrawing)
{
    RenderOptions options;
    options.shapes = [](const std::string&) -> std::optional<ShapeArt> {
        ShapeArt art;
        art.body = R"(<rect width="9" height="9" fill="#111" stroke="#222"/>)";
        art.fill_colors = { "#111" };
        art.stroke_colors = { "#222" };
        return art;
    };
    // An imported element's own style colours the drawing.
    auto drawn = [&](const std::string& fill) {
        Model model = parse_ok("model { a = system \"A\" }\nview all { include * }");
        Style style;
        style.set("fill", fill);
        style.set("stroke", "light-dark(#fff, url(//x.test/a))");
        Element box = *model.elements.find("a");
        box.shape = "x:box";
        box.style = std::move(style);
        model.elements.set("a", std::move(box));
        return render(model, "all", options);
    };
    EXPECT_TRUE(contains(drawn("#abcdef"), "fill=\"#abcdef\" stroke=\"#222\"")) << drawn("#abcdef");
    EXPECT_FALSE(contains(drawn("rgb(1) url(//x.test/a)"), "x.test"));
}

TEST(SvgPaints, NothingIsFetchedForAHostsThemeOrAStencil)
{
    const std::string paint = "url(https://x.test/a)";
    Theme theme = default_theme();
    theme.background = paint;
    theme.base.fill = paint;
    theme.note.text = paint;
    Style style;
    style.set("stroke", paint);
    const std::string line = line_sample_svg(style, 60, 20, theme);
    EXPECT_FALSE(contains(line, "x.test")) << line;
    RenderOptions options;
    options.theme = &theme;
    const auto model = parse_ok("model { a = system \"A\" }\nview all { include * }");
    const std::string svg = render(model, "all", options);
    EXPECT_FALSE(contains(svg, "x.test")) << svg;
    EXPECT_TRUE(contains(svg, "fill=\"" + default_theme().background + "\"")) << svg;

    const auto set = io::convert_stencil_set(R"dd(<shapes name="mxgraph.Evil">
    <shape name="Box" w="20" h="10"><foreground>
      <fillcolor color="url(https://x.test/a)"/><strokecolor color="url(https://x.test/a)"/>
      <rect x="0" y="0" w="20" h="10"/><fillstroke/>
    </foreground></shape>
  </shapes>)dd",
        "evil.xml");
    ASSERT_EQ(set.shapes.size(), 1u);
    EXPECT_FALSE(contains(set.shapes[0].body, "x.test")) << set.shapes[0].body;
}

} // namespace svg_escape_test
