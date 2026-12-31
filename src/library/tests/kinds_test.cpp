// Element kinds that libraries add (`kinds` in a manifest, `x = alias:kind` in a document): from
// the manifest through parsing, rendering, the editor and the language server.

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>

#include "diadraw/dsl/highlight.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/lsp/server.hpp"
#include "helpers.hpp"

namespace kinds_test {

using namespace dd;
using namespace dd::library;

namespace {

    const char* const kBundle
        = R"({"format":"diadraw-library","formatVersion":1,"name":"acme","version":"1.0.0",
  "license":"MIT",
  "shapes":{
    "gear":{"svg":"<circle cx=\"5\" cy=\"5\" r=\"4\"/>","viewBox":"0 0 10 10","label":"Gear","kind":"service"},
    "box":{"base":"rect","kind":"component"}},
  "kinds":{
    "service":{"label":"Service","shape":"gear","description":"A deployable service","keywords":["svc"]},
    "queue":{"base":"hexagon","fill":"#fde68a","stroke":"#b45309","fontColor":"#451a03","stereotype":"queue"},
    "plain":{}},
  "relationships":{"flow":{"label":"Flow","style":{"dashed":"1"}}}})";

    std::shared_ptr<const Json> acme()
    {
        return std::make_shared<const Json>(*parse_bundle(kBundle));
    }

    LibrarySet acme_set(const std::string& alias = "acme")
    {
        auto r = resolve_uses({ { "acme", "^1", alias } }, { memory_source({ acme() }) });
        EXPECT_TRUE(r.unresolved.empty());
        return r.set;
    }

    const char* const kDoc = R"(import "acme@^1"

model {
  api = acme:service "Orders API"
  jobs = acme:queue "Jobs" {
    worker = component "Worker"
  }
  q = acme:queue "Events"
  odd = acme:nope
  api -> q
}
)";

    using test::issue_lines;

} // namespace

TEST(LibraryKinds, ManifestsAreChecked)
{
    auto m = Json::parse(
        R"({"name":"k","version":"1.0.0","license":"MIT","shapes":{"a":{"base":"rect"}},
    "kinds":{"ok":{"shape":"a"},"9x":{"base":"rect"},"lost":{"shape":"missing"},"far":{"shape":"other:thing"},
             "bare":{},"num":{"base":"rect","fill":3},"str":"no"}})");
    EXPECT_EQ(issue_lines(validate_manifest(*m)),
        (std::vector<std::string> {
            "E kinds.9x: Kind name \"9x\" is not an identifier",
            "E kinds.lost.shape: Shape \"missing\" is not a shape or composite of this library",
            "W kinds.far.shape: Shape \"other:thing\" refers to a library that is not a dependency",
            "W kinds.bare: Kind has neither shape nor base; its elements draw as boxes",
            "E kinds.num.fill: fill must be a string",
            "E kinds.str: A kind is an object",
        }));
    // A dependency's shape in the old dotted spelling names the colon.
    auto dotted = Json::parse(
        R"({"name":"k","version":"1.0.0","license":"MIT","kinds":{"db":{"shape":"c4.database"}}})");
    EXPECT_EQ(issue_lines(validate_manifest(*dotted)),
        (std::vector<std::string> {
            "E kinds.db.shape: Shape \"c4.database\" is not a shape or composite of this "
            "library; a dependency's is written c4:database" }));
}

TEST(LibraryKinds, ALibraryDoesNotHideTheKindsText)
{
    auto m = Json::parse(
        R"({"name":"k","version":"1.0.0","license":"MIT","kinds":{"a":{"kind":"component","label":"A","style":{"kindText":"0"}}},"relationships":{"wire":{"style":{"kindText":"0"}}},"themes":{"t":{"rules":[{"style":{"kindText":"0"}}]}}})");
    const auto lines = issue_lines(validate_manifest(*m));
    const std::string message
        = "A library does not hide the kind's text: kindText is the document's, in its style "
          "blocks";
    EXPECT_NE(std::ranges::find(lines,
                  "W kinds.a.style.kindText: " + message
                      + "; a kind says whether it draws its label with kindLabel"),
        lines.end())
        << testing::PrintToString(lines);
    EXPECT_NE(
        std::ranges::find(lines, "W relationships.wire.style.kindText: " + message), lines.end())
        << testing::PrintToString(lines);
    EXPECT_NE(
        std::ranges::find(lines, "W themes.t.rules.0.style.kindText: " + message), lines.end())
        << testing::PrintToString(lines);
}

TEST(LibraryKinds, ALibraryDoesNotPlaceLabels)
{
    auto m = Json::parse(
        R"({"name":"k","version":"1.0.0","license":"MIT","kinds":{"plug":{"base":"port","style":{"labelAt":"inside"}}},"relationships":{"wire":{"style":{"labelAt":"end","align":"left"},"facts":{"hot":{"type":"bool"}},"factStyles":{"hot":{"align":"left"}}}}})");
    const auto lines = issue_lines(validate_manifest(*m));
    const std::string message = "A library does not place labels: where a line's label or a "
                                "port's name goes is the document's labelAt, in its style blocks "
                                "or its kinds of port";
    EXPECT_NE(std::ranges::find(lines, "W kinds.plug.style.labelAt: " + message), lines.end())
        << testing::PrintToString(lines);
    EXPECT_NE(
        std::ranges::find(lines, "W relationships.wire.style.labelAt: " + message), lines.end())
        << testing::PrintToString(lines);
    for (const std::string at : { "style.align: ", "factStyles.hot.align: " }) {
        EXPECT_NE(std::ranges::find(lines,
                      "W relationships.wire." + at
                          + "A library does not place labels: where a line's label or a port's "
                            "name goes is the document's align, in its style blocks"),
            lines.end())
            << testing::PrintToString(lines);
    }
}

TEST(LibraryKinds, DrawingsAndTheKindsTheyAreBuiltOnAreChecked)
{
    auto m = Json::parse(R"({"name":"k","version":"1.0.0","license":"MIT",
    "parts":{"ring":{"svg":"<circle r=\"1\"/>"},"mark_a":{"svg":"<path/>"}},
    "kinds":{
      "a":{"base":"ellipse","kind":"b"},"b":{"base":"ellipse","kind":"a"},
      "self":{"base":"ellipse","kind":"self"},
      "flag":{"base":"ellipse","abstract":"yes","on":1},
      "ev":{"base":"ellipse","facts":{"mark":{"values":["a"]}},"drawing":{"width":10,"height":10,"layers":[
        {"part":"ring"},{"part":"nope"},{"part":"mark_{mark}"},{"part":"mark_{nofact}"},{"part":"mark_{}"},
        {"part":"ring","if":{"color":"red"}},{"part":"ring","unlessStyle":{"colour":"red","dashed":true,"rounded":"false"}}]}},
      "flat":{"base":"ellipse","drawing":{"width":0,"height":10,"layers":"no"}}
    },
    "renamed":{"kinds":{"old":3}}})");
    EXPECT_EQ(issue_lines(validate_manifest(*m)),
        (std::vector<std::string> {
            "E kinds.a.kind: Kind \"a\" is built on itself through \"b\"",
            "E kinds.b.kind: Kind \"b\" is built on itself through \"a\"",
            "E kinds.self.kind: A kind cannot be built on itself",
            "E kinds.flag.abstract: abstract must be true or false",
            "E kinds.flag.on: on must be true or false: whether its elements sit on another "
            "element",
            "E kinds.ev.drawing.layers.1.part: Part \"nope\" is not a part of this library",
            "E kinds.ev.drawing.layers.3.part: \"nofact\" is not a fact of this kind or of the "
            "kinds it is built on",
            "E kinds.ev.drawing.layers.4.part: A part's name holds one {fact}: "
            "\"marker_{trigger}\"",
            "E kinds.ev.drawing.layers.5.if.color: \"color\" is not a fact of this kind or of the "
            "kinds it is built on",
            "E kinds.ev.drawing.layers.6.unlessStyle.colour: Unknown element style key \"colour\"",
            "E kinds.ev.drawing.layers.6.unlessStyle.dashed: A style value is a string",
            "E kinds.ev.drawing.layers.6.unlessStyle.rounded: \"rounded\" is on or off: write "
            "\"1\" or \"0\", as in a kind's style",
            "E kinds.flat.drawing.width: A drawing's width is a positive number",
            "E kinds.flat.drawing.layers: A drawing's layers are an array of parts",
            "E renamed.kinds.old: What a renamed kind is now written as is a string",
        }));
}

TEST(LibraryKinds, ATwoWayClauseIsAFactOfTheRelationshipKind)
{
    auto m = Json::parse(R"({"name":"k","version":"1.0.0","license":"MIT",
    "relationships":{
      "assoc":{"facts":{"towards":{"values":["target","both"]}},"twoWay":"towards both"},
      "nofact":{"twoWay":"towards both"},
      "novalue":{"facts":{"towards":{"values":["target"]}},"twoWay":"towards both"},
      "notstring":{"twoWay":3}
    }})");
    auto got = issue_lines(validate_manifest(*m));
    EXPECT_EQ(got.size(), 3u) << testing::PrintToString(got);
    for (const char* id : { "nofact", "novalue", "notstring" }) {
        EXPECT_TRUE(std::ranges::any_of(got,
            [&](const std::string& s) {
                return s.starts_with(std::string("E relationships.") + id + ".twoWay");
            }))
            << id << ": " << testing::PrintToString(got);
    }
}

TEST(LibraryKinds, ResolveToAShapeAndColours)
{
    auto set = acme_set("a");
    auto service = set.kind("a:service");
    ASSERT_TRUE(service);
    EXPECT_EQ(service->shape, std::optional<std::string>("a:gear"));
    EXPECT_EQ(service->label, "Service");
    auto queue = set.kind("a:queue");
    ASSERT_TRUE(queue);
    EXPECT_EQ(queue->shape, std::optional<std::string>("hexagon"));
    EXPECT_EQ(queue->fill, std::optional<std::string>("#fde68a"));
    EXPECT_EQ(queue->text, std::optional<std::string>("#451a03"));
    EXPECT_EQ(set.kind("a:plain")->label, "Plain");
    EXPECT_FALSE(set.kind("a:nope"));
    EXPECT_FALSE(set.kind("service"));
    EXPECT_FALSE(set.kind("b.service"));
    // A shape's `kind` names the library's kind when it has one, else a built-in kind.
    EXPECT_EQ(set.art("a:gear")->kind, std::optional<std::string>("a:service"));
    EXPECT_EQ(set.art("a:box")->kind, std::optional<std::string>("component"));
}

TEST(LibraryKinds, ShowInThePalette)
{
    auto palette = acme_set().palette();
    std::vector<std::string> kinds;
    for (const auto& p : palette) {
        if (p.type == "kind") {
            kinds.push_back(p.ref + " " + p.label + " " + p.category + " " + p.kind.value_or("-"));
        }
    }
    EXPECT_EQ(kinds,
        (std::vector<std::string> { "acme:service Service Kinds acme:service",
            "acme:queue Queue Kinds acme:queue", "acme:plain Plain Kinds acme:plain" }));
    auto service = std::find_if(palette.begin(), palette.end(),
        [](const PaletteItem& p) { return p.ref == "acme:service"; });
    ASSERT_TRUE(service->art && service->art->shape.body);
    EXPECT_EQ(to_json(*service).get("type")->as_string(), "kind");
}

TEST(LibraryKinds, ShapesThatNameAKindAreKindsOnceEach)
{
    auto bundle = Json::parse(
        R"({"format":"diadraw-library","formatVersion":1,"name":"lib","version":"1.0.0",
    "license":"MIT","shapes":{
      "x":{"base":"rect","kind":"task"},
      "y":{"base":"rect","kind":"task"},
      "plain":{"base":"rect"}},
    "kinds":{"x":{"base":"hexagon"}}})");
    ASSERT_TRUE(bundle);
    LibrarySet set({ { { "lib", "^1", "lib" }, std::make_shared<const Json>(*bundle) } });
    std::vector<std::string> refs;
    for (const auto& p : LibrarySet::kind_items(set.palette())) {
        refs.push_back(p.type + " " + p.ref);
    }
    std::sort(refs.begin(), refs.end());
    // `lib:x` once, as the kind; `lib:y` as the shape that names a kind; `lib:plain` not at all.
    EXPECT_EQ(refs, (std::vector<std::string> { "kind lib:x", "shape lib:y" }));
    // The completions take that list (as the host's pickers do).
    std::vector<std::string> completed;
    lsp::LibraryContext context { set, { } };
    const std::string text = "import \"lib@^1\"\nmodel {\n  a = lib:";
    auto r = dsl::parse(text);
    for (const auto& c : lsp::completions(text, text.size(), r, &context)) {
        completed.push_back(c.label);
    }
    EXPECT_EQ(std::count(completed.begin(), completed.end(), "lib:x"), 1);
    EXPECT_EQ(std::count(completed.begin(), completed.end(), "lib:y"), 1);
}

TEST(LibraryKinds, ParseAsQualifiedKindsAndRoundTrip)
{
    auto r = dsl::parse(kDoc);
    EXPECT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    EXPECT_EQ(r.model.elements.find("api")->kind, "acme:service");
    auto& src = r.source_map.elements.at("api");
    EXPECT_EQ(std::string(kDoc).substr(src.kind.from, src.kind.to - src.kind.from), "acme:service");
    std::string printed = dsl::print(r.model);
    EXPECT_NE(printed.find("api = acme:service \"Orders API\""), std::string::npos);
    EXPECT_TRUE(dsl::parse(printed).model == r.model);

    auto missing = dsl::parse("model {\n  a = acme:service\n  b = acme.\n}\n");
    ASSERT_GE(missing.diagnostics.size(), 2u);
    EXPECT_EQ(missing.diagnostics[0].message,
        "No library is imported as \"acme\"; write import \"…\" as acme");
    EXPECT_EQ(missing.diagnostics.back().severity, dsl::Severity::Error); // `acme.` is incomplete
}

TEST(LibraryKinds, UnknownKindsOfAUsedLibraryAreReported)
{
    auto r = dsl::parse(kDoc);
    auto unknown = LibraryCheck(r.model, acme_set()).unknown_references();
    ASSERT_EQ(unknown.size(), 1u);
    EXPECT_EQ(unknown[0].element, "odd");
    EXPECT_EQ(unknown[0].message(), "No kind \"acme:nope\" in its library");
    // A library the set does not have is reported through its `import`, not per element.
    EXPECT_TRUE(LibraryCheck(r.model, LibrarySet { }).unknown_references().empty());
}

TEST(LibraryKinds, AStyleRuleForALibraryOnDiskIsCheckedAgainstIt)
{
    auto r = dsl::parse("import \"acme@^1\"\nkind mine = acme:flow {}\nstyle acme:flow { stroke "
                        "\"#f00\" }\nstyle mine { stroke \"#f00\" }\n"
                        "style relationship acme:flw { stroke \"#f00\" }\nstyle relationship "
                        "acme:service { stroke \"#f00\" }\n"
                        "style relationship acme:flow { stroke \"#f00\" }\nstyle acme:service { "
                        "stroke \"#f00\" }\nmodel {\n  a = "
                        "acme:service\n}\n");
    std::vector<std::string> got;
    for (const auto& u : LibraryCheck(r.model, acme_set()).unknown_references()) {
        got.push_back(u.owner() + ": " + u.message());
    }
    EXPECT_EQ(got,
        (std::vector<std::string> { "style acme:flow: A rule for a relationship kind starts with "
                                    "`relationship`: write `style "
                                    "relationship acme:flow { … }`",
            "style mine: A rule for a relationship kind starts with `relationship`: write `style "
            "relationship "
            "mine { … }`",
            "style relationship acme:flw: No relationship kind \"acme:flw\" in its library; did "
            "you mean "
            "acme:flow?",
            "style relationship acme:service: \"acme:service\" is an element kind, not a "
            "relationship kind" }));
    // The bare spelling is an error, as for a built-in library; a base the library lacks is
    // reported once, at the declaration.
    auto u = LibraryCheck(r.model, acme_set()).unknown_references();
    ASSERT_EQ(u.size(), 4u);
    EXPECT_TRUE(u[0].error && u[1].error && !u[2].error && !u[3].error);
    auto ghost = dsl::parse("import \"acme@^1\"\nkind ghost = acme:nope {}\nstyle relationship "
                            "ghost { dashed true }\n");
    std::vector<std::string> once;
    for (const auto& g : LibraryCheck(ghost.model, acme_set()).unknown_references()) {
        once.push_back(g.owner() + ": " + g.message());
    }
    EXPECT_EQ(
        once, (std::vector<std::string> { "kind ghost: No kind \"acme:nope\" in its library" }));
}

TEST(LibraryKinds, DrawWithTheirShapeColoursAndStereotype)
{
    auto set = acme_set();
    auto art = set.renderer();
    auto r = dsl::parse(kDoc);
    Model model = with_default_view(r.model);
    auto view = test::ok(resolve_view(model, model.views.keys().front()));
    auto geometry = test::ok(layout(view, create_measure(default_theme(), art.shapes, art.kinds)));
    RenderOptions options;
    options.shapes = art.shapes;
    options.kinds = art.kinds;
    std::string svg = render_svg(view, geometry, options);
    auto node = [&](const std::string& id) { return test::item_svg(svg, "dd-node", id); };
    EXPECT_NE(node("api").find("<circle"), std::string::npos); // the kind's library drawing
    EXPECT_NE(node("q").find("<polygon"), std::string::npos); // its base shape, a hexagon
    EXPECT_NE(node("q").find("fill=\"#fde68a\""), std::string::npos);
    EXPECT_NE(node("q").find("#451a03"), std::string::npos);
    EXPECT_NE(node("jobs").find("[queue]"), std::string::npos); // a boundary with the stereotype
    EXPECT_EQ(node("odd").find("#fde68a"), std::string::npos);
    // Without the kinds, the same document still renders, as boxes.
    std::string plain = render_svg(view, test::ok(layout(view, create_measure())));
    EXPECT_EQ(plain.find("#fde68a"), std::string::npos);
}

TEST(LibraryKinds, AnElementWithItsOwnShapeKeepsIt)
{
    auto art = acme_set().renderer();
    Element e;
    e.id = "x";
    e.kind = "acme:queue";
    EXPECT_EQ(with_kind(e, art.kinds).shape, std::optional<std::string>("hexagon"));
    e.shape = "cylinder";
    EXPECT_EQ(with_kind(e, art.kinds).shape, std::optional<std::string>("cylinder"));
}

TEST(LibraryKinds, TheEditorCreatesThemAndRendersThem)
{
    auto bundle = acme();
    editor::Session session(
        "import \"acme@^1\"\nmodel {\n}\n", [bundle](const Model& model) -> LibraryArt {
            return resolve_uses(model.libraries.value_or(std::vector<LibraryUse> { }),
                { memory_source({ bundle }) })
                .set.renderer();
        });
    auto [id, update] = test::ok(session.create("acme:queue"));
    EXPECT_EQ(id, "queue1");
    EXPECT_NE(session.source().find("queue1 = acme:queue \"New queue\""), std::string::npos)
        << session.source();
    auto rendered = test::ok(session.render(session.model().views.keys().front()));
    EXPECT_NE(rendered.scene.content.find("#fde68a"), std::string::npos);
}

TEST(LibraryKinds, HighlightAsOneKindName)
{
    std::vector<std::string> out;
    std::string_view text = "a = acme:service \"A\"";
    for (const auto& t : dsl::highlight(text)) {
        out.push_back(std::string(text.substr(t.from, t.to - t.from)) + ":"
            + std::string(dsl::token_kind_name(t.kind)));
    }
    EXPECT_EQ(out,
        (std::vector<std::string> {
            "a:definition", "=:operator", "acme:service:typeName", "\"A\":string" }));
}

TEST(LibraryKinds, CompleteAfterEqualsAndAlias)
{
    lsp::LibraryContext context { acme_set(), { } };
    auto labels = [&](std::string_view text) {
        auto r = dsl::parse(text);
        std::vector<std::string> out;
        for (const auto& c : lsp::completions(text, text.size(), r, &context)) {
            out.push_back(c.label + ":" + c.kind);
        }
        return out;
    };
    auto after_equals = labels("import \"acme@^1\"\nmodel {\n  a = ");
    EXPECT_NE(
        std::find(after_equals.begin(), after_equals.end(), "container:kind"), after_equals.end());
    EXPECT_NE(std::find(after_equals.begin(), after_equals.end(), "acme:service:kind"),
        after_equals.end());
    EXPECT_EQ(labels("import \"acme@^1\"\nmodel {\n  a = acme:"),
        // Its shapes that name a kind are kinds too.
        (std::vector<std::string> { "acme:gear:kind", "acme:box:kind", "acme:service:kind",
            "acme:queue:kind", "acme:plain:kind" }));
    // Kinds are not shapes.
    auto shapes = labels("import \"acme@^1\"\nmodel {\n  a = component shape acme:");
    EXPECT_EQ(std::count(shapes.begin(), shapes.end(), "acme:service:value"), 0);
}

TEST(LibraryKinds, TheLanguageServerWarnsAtTheKind)
{
    std::vector<Json> sent;
    auto bundle = acme();
    lsp::Server server([&](const Json& m) { sent.push_back(m); },
        lsp::memory_resolver({ memory_source({ bundle }) }));
    Json open = Json::object();
    open.set("jsonrpc", Json("2.0"));
    open.set("method", Json("textDocument/didOpen"));
    Json doc = Json::object();
    doc.set("uri", Json("untitled:k"));
    doc.set("version", Json(1.0));
    doc.set("text", Json(std::string(kDoc)));
    Json params = Json::object();
    params.set("textDocument", doc);
    open.set("params", params);
    server.handle(open);
    const auto& diagnostics = sent.back().get("params")->get("diagnostics")->as_array();
    ASSERT_EQ(diagnostics.size(), 1u);
    EXPECT_EQ(diagnostics[0].get("message")->as_string(), "No kind \"acme:nope\" in its library");
    EXPECT_EQ(diagnostics[0].get("range")->get("start")->get("line")->as_number(), 8);
    EXPECT_EQ(diagnostics[0].get("range")->get("start")->get("character")->as_number(), 8);
}

TEST(LibraryKinds, AKindIsBuiltOnAKnownKind)
{
    auto m = Json::parse(R"({"name":"x","version":"1.0.0","license":"MIT",
    "kinds":{"good":{"base":"rect","kind":"process"},"mine":{"kind":"good"},
             "self":{"base":"rect","kind":"self"},"lost":{"base":"rect","kind":"nowhere"},"bad":{"base":"rect","kind":3},
             "ping":{"base":"rect","kind":"pong"},"pong":{"base":"rect","kind":"ping"}}})");
    ASSERT_TRUE(m);
    std::vector<std::string> errors, warnings;
    for (const auto& i : validate_manifest(*m)) {
        (i.error ? errors : warnings).push_back(i.path.value_or("") + ": " + i.message);
    }
    std::ranges::sort(errors);
    EXPECT_EQ(errors,
        (std::vector<std::string> { "kinds.bad.kind: kind must be a string",
            "kinds.lost.kind: Kind \"nowhere\" is neither a built-in kind nor a kind of this "
            "library",
            "kinds.ping.kind: Kind \"ping\" is built on itself through \"pong\"",
            "kinds.pong.kind: Kind \"pong\" is built on itself through \"ping\"",
            "kinds.self.kind: A kind cannot be built on itself" }))
        << testing::PrintToString(errors);
    // A kind with only `kind` draws the outline of the kind it is built on: no warning.
    EXPECT_TRUE(warnings.empty()) << testing::PrintToString(warnings);
}

TEST(LibraryKinds, AKindBuiltOnAnotherDrawsTheNearestOutlineUpItsKinds)
{
    auto m = Json::parse(R"({"name":"x","version":"1.0.0","license":"MIT",
    "kinds":{"op":{"kind":"decision"},"step":{"kind":"op"},"own":{"kind":"op","base":"hexagon"},
             "ping":{"kind":"pong"},"pong":{"kind":"ping"}}})");
    ASSERT_TRUE(m);
    LibrarySet set({ { { "x", "^1", "x" }, std::make_shared<const Json>(*m) } });
    auto step = set.kind("x:step");
    ASSERT_TRUE(step);
    EXPECT_EQ(step->base, std::optional<std::string>("x:op"));
    EXPECT_EQ(step->outline, std::optional<std::string>("rhombus"));
    EXPECT_EQ(set.kind("x:own")->outline, std::optional<std::string>("hexagon"));
    EXPECT_EQ(set.kind("x:op")->base, std::optional<std::string>("decision"));
    // A cycle, which validation rejects but a hand-built manifest can still hold, ends the walk.
    auto ping = set.kind("x:ping");
    ASSERT_TRUE(ping);
    EXPECT_EQ(ping->outline, std::nullopt);
}

TEST(LibraryKinds, AKindBuiltOnAKindDrawnByAShapeDrawsThatShape)
{
    auto m = Json::parse(R"({"name":"t","version":"1.0.0","license":"MIT",
    "shapes":{"icon":{"svg":"<circle cx=\"5\" cy=\"5\" r=\"4\"/>","viewBox":"0 0 10 10"}},
    "kinds":{"a":{"shape":"icon","kind":"decision"},"b":{"kind":"a"},"c":{"kind":"b"}}})");
    ASSERT_TRUE(m);
    EXPECT_TRUE(validate_manifest(*m).empty());
    LibrarySet set({ { { "t", "^1", "t" }, std::make_shared<const Json>(*m) } });
    for (const char* id : { "t:b", "t:c" }) {
        auto k = set.kind(id);
        ASSERT_TRUE(k) << id;
        EXPECT_EQ(k->shape, std::optional<std::string>("t:icon")) << id;
        // The outline layout and the exports use still comes from further up: a's decision.
        EXPECT_EQ(k->outline, std::optional<std::string>("rhombus")) << id;
    }
    EXPECT_EQ(set.kind("t:c")->base, std::optional<std::string>("t:b"));
}

TEST(LibraryKinds, AKindBuiltOnAnotherTakesItsCompartmentsAndSize)
{
    auto m = Json::parse(R"({"name":"r","version":"1.0.0","license":"MIT",
    "kinds":{"entity":{"base":"rect","compartments":["key","field"],"width":200,"height":90,"hideName":true},
             "table":{"kind":"entity","compartments":["index"]},
             "view":{"kind":"table","width":150,"height":60,"hideName":false}}})");
    ASSERT_TRUE(m);
    EXPECT_TRUE(validate_manifest(*m).empty());
    LibrarySet set({ { { "r", "^1", "r" }, std::make_shared<const Json>(*m) } });
    auto names = [](const KindArt& k) {
        std::vector<std::string> out;
        for (const auto& c : k.compartments) {
            out.push_back(c.name);
        }
        return out;
    };
    auto table = set.kind("r:table");
    ASSERT_TRUE(table);
    // The base's first, then its own.
    EXPECT_EQ(names(*table), (std::vector<std::string> { "key", "field", "index" }));
    EXPECT_TRUE(table->hide_name); // from entity
    EXPECT_EQ(table->width, std::optional<double>(200));
    EXPECT_EQ(table->height, std::optional<double>(90));
    auto view = set.kind("r:view");
    ASSERT_TRUE(view);
    EXPECT_EQ(names(*view), (std::vector<std::string> { "key", "field", "index" }));
    EXPECT_EQ(view->width, std::optional<double>(150));
    EXPECT_EQ(view->height, std::optional<double>(60));
    EXPECT_FALSE(view->hide_name); // its own
}

TEST(LibraryKinds, ACompartmentItsBaseDeclaresKeepsTheBasesPlace)
{
    auto m = Json::parse(R"({"name":"r","version":"1.0.0","license":"MIT",
    "kinds":{"entity":{"base":"rect","compartments":["field"]},
             "table":{"kind":"entity","compartments":["index","field"]},
             "view":{"kind":"table","compartments":["field"]}}})");
    ASSERT_TRUE(m);
    // As the lowering warns for a document's kind: once for each repeat, naming the direct base.
    EXPECT_EQ(issue_lines(validate_manifest(*m)),
        (std::vector<std::string> { "W kinds.table.compartments.1: Compartment \"field\" is "
                                    "already declared by \"entity\"; remove it here",
            "W kinds.view.compartments.0: Compartment \"field\" is already declared by \"table\"; "
            "remove it here" }));
    LibrarySet set({ { { "r", "^1", "r" }, std::make_shared<const Json>(*m) } });
    auto table = set.kind("r:table");
    ASSERT_TRUE(table);
    std::vector<std::string> names;
    for (const auto& c : table->compartments) {
        names.push_back(c.name);
    }
    EXPECT_EQ(names, (std::vector<std::string> { "field", "index" }));
}

// As a document's kind does (CompartmentOptions in src/dsl/tests/compartments_test.cpp).
TEST(LibraryKinds, AKindChangesTheOptionsOfACompartmentItInherits)
{
    auto m = Json::parse(R"({"name":"r","version":"1.0.0","license":"MIT",
    "kinds":{"entity":{"base":"rect","compartments":[
                 {"name":"field","title":"fields","keepEmpty":true},{"name":"key","title":"keys"},"note"]},
             "table":{"kind":"entity","compartments":["index",{"name":"field","title":"columns"},
                 {"name":"key","title":""},{"name":"note","placement":"corner"}]},
             "view":{"kind":"table","compartments":[{"name":"field","keepEmpty":false}]}},
    "shapes":{"sheet":{"svg":"<svg/>","kind":"view"}}})");
    ASSERT_TRUE(m);
    using Drawn = std::vector<KindCompartment>;
    const Drawn table { { "field", "columns", true, false }, { "key", std::nullopt, false, false },
        { "note", std::nullopt, false, true }, { "index", std::nullopt, false, false } };
    Drawn view = table;
    view[0].keep_empty = false;
    LibrarySet set({ { { "r", "^1", "r" }, std::make_shared<const Json>(*m) } });
    // The renderer's reading and the lowering's agree.
    for (const auto& [id, want] :
        std::map<std::string, Drawn> { { "table", table }, { "view", view }, { "sheet", view } }) {
        const auto kind = set.kind("r:" + id);
        ASSERT_TRUE(kind) << id;
        EXPECT_EQ(kind->compartments, want) << id;
        EXPECT_EQ(manifest_kind_compartments(*m, id), want) << id;
    }
    for (const auto& issue : issue_lines(validate_manifest(*m))) {
        EXPECT_EQ(issue.find("ompartment"), std::string::npos) << issue;
    }
}

TEST(LibraryKinds, TheCornerHoldsOneCompartmentAndShowsItsLinesAlone)
{
    auto m = Json::parse(R"({"name":"r","version":"1.0.0","license":"MIT",
    "kinds":{"a":{"base":"rect","compartments":[
                 {"name":"p","title":"P","keepEmpty":true,"placement":"corner"},
                 {"name":"q","title":"Q","keepEmpty":true}]},
             "b":{"kind":"a","compartments":[
                 {"name":"q","placement":"corner"},{"name":"p","placement":"corner"}]},
             "c":{"base":"rect","compartments":[{"name":"q","title":"Q","keepEmpty":true}]},
             "d":{"kind":"c","compartments":[{"name":"q","placement":"corner"}]},
             "e":{"kind":"c","compartments":[
                 {"name":"q","title":"","keepEmpty":false,"placement":"corner"}]},
             "f":{"kind":"e","compartments":[{"name":"q","title":"T"}]}}})");
    ASSERT_TRUE(m);
    const std::string alone = " is drawn in the corner, which shows its lines alone, without ";
    EXPECT_EQ(issue_lines(validate_manifest(*m)),
        (std::vector<std::string> { "W kinds.a.compartments.0: Compartment \"p\"" + alone
                + "a title or keepEmpty: remove title and remove keepEmpty",
            "E kinds.b.compartments.0.placement: Only one compartment goes in the corner, and "
            "\"p\" of a kind it is built on is there; remove the placement here",
            "W kinds.d.compartments.0: Compartment \"q\"" + alone
                + "a title or keepEmpty: set title to \"\" and set keepEmpty to false",
            "W kinds.f.compartments.0: Compartment \"q\"" + alone + "a title: remove title" }));
}

// Kinds on a cycle that leaves them out: going round it once for each kind of the manifest took
// more than a minute for 200 of them.
TEST(Cost, KindsBuiltOnACycleAreCheckedInLinearTime)
{
    auto manifest = [](int kinds) {
        std::string list;
        for (int i = 0; i < 40; ++i) {
            list += (i ? ",\"c" : "\"c") + std::to_string(i) + "\"";
        }
        std::string s = R"({"name":"r","version":"1.0.0","license":"MIT","kinds":{)";
        for (int i = 0; i < kinds; ++i) {
            s += "\"k" + std::to_string(i) + R"(":{"kind":"a","compartments":["own"]},)";
        }
        s += R"("a":{"kind":"b","compartments":[)" + list + R"(]},)";
        s += R"("b":{"kind":"a","compartments":[)" + list + "]}";
        return *Json::parse(s + "}}");
    };
    const Json small = manifest(100), large = manifest(400);
    const double less = test::fastest_seconds([&] { (void)validate_manifest(small); });
    const double more = test::fastest_seconds([&] { (void)validate_manifest(large); });
    EXPECT_LT(more, 9 * less + 0.01) << less << " s for 100, " << more << " s for 400";
    // Each kind on the cycle says so, and none that only leads there.
    EXPECT_EQ(std::ranges::count_if(issue_lines(validate_manifest(small)),
                  [](const std::string& line) {
                      return line.find("is built on itself through") != std::string::npos;
                  }),
        2);
}

TEST(LibraryKinds, AWalkUpTheKindsStopsAtAKindBuiltOnItsOwnName)
{
    auto m = Json::parse(R"({"name":"r","version":"1.0.0","license":"MIT",
    "kinds":{"table":{"kind":"table","compartments":["field"]},
             "view":{"kind":"table","compartments":["field"]},
             "a":{"base":"rect"},"b":{"base":"rect"},"c":{"base":"rect"}}})");
    ASSERT_TRUE(m);
    // The self-named kind is an error; view's repeat is warned about once, not once per kind.
    auto issues = issue_lines(validate_manifest(*m));
    EXPECT_EQ(std::ranges::count(issues,
                  std::string("W kinds.view.compartments.0: Compartment \"field\" is already "
                              "declared by \"table\"; remove it here")),
        1);
    LibrarySet set({ { { "r", "^1", "r" }, std::make_shared<const Json>(*m) } });
    auto view = set.kind("r:view");
    ASSERT_TRUE(view);
    std::vector<std::string> names;
    for (const auto& c : view->compartments) {
        names.push_back(c.name);
    }
    EXPECT_EQ(names, (std::vector<std::string> { "field" }));
}

} // namespace kinds_test
