// Exporting a document (host/diagram.hpp) as `diadraw render`, the C ABI and the Python package do.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

#if !defined(_WIN32)
#include <unistd.h>
#endif

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/syntax.hpp"
#include "diadraw/export/export.hpp"
#include "diadraw/model/views.hpp"
#include "helpers.hpp"
#include "host/diagram.hpp"

namespace diagram_test {

using namespace dd;

namespace {

    const char* kSource = R"(model {
  a = system "A"
  b = system "B"
  a -> b "uses"
}

view first {
  include *
}

view second {
  include a
}
)";

    std::size_t count(std::string_view text, std::string_view what)
    {
        std::size_t n = 0;
        for (auto at = text.find(what); at != std::string_view::npos;
            at = text.find(what, at + 1)) {
            ++n;
        }
        return n;
    }

    Model model() { return with_default_view(dsl::parse(kSource).model); }

    std::string bytes(host::ExportFormat format, const host::ExportOptions& options = { })
    {
        auto result = host::export_diagram(model(), format, options, { });
        if (const auto* failure = std::get_if<host::ExportError>(&result)) {
            ADD_FAILURE() << failure->message;
            return { };
        }
        return std::get<host::Exported>(std::move(result)).bytes;
    }

} // namespace

TEST(ExportDiagram, EveryViewIsADrawioPage)
{
    EXPECT_EQ(count(bytes(host::ExportFormat::Drawio), "<diagram "), 2u);
}

TEST(ExportDiagram, AViewsNotesGoToDrawio)
{
    constexpr std::string_view kNoted = R"(model {
  api = container "API"
}
view main {
  include *
  note "Cached" right of api
}
)";
    auto result = host::export_diagram(
        dsl::parse(std::string(kNoted)).model, host::ExportFormat::Drawio, { }, { });
    auto* exported = std::get_if<host::Exported>(&result);
    ASSERT_NE(exported, nullptr);
    EXPECT_NE(exported->bytes.find("id=\"dd-decoration-0\" value=\"Cached\""), std::string::npos)
        << exported->bytes;
}

// The layouts and the drawing follow blocks as deep as the text can nest them.
TEST(RenderView, DrawsBlocksNestedToTheLimit)
{
    auto wrapped = [](std::string_view head, std::size_t blocks, std::string_view inside) {
        std::string out;
        for (std::size_t i = 0; i < blocks; ++i) {
            out.append(head).append(" {\n");
        }
        out += inside;
        for (std::size_t i = 0; i < blocks; ++i) {
            out += "}\n";
        }
        return out;
    };
    const std::string elements = "model {\n"
        + wrapped("e = system", dsl::kMaxNesting - 1, "inner = system \"Innermost\"\n")
        + "}\nview v {\n  include **\n}\n";
    const std::string groups = "model {\n"
        + wrapped("group \"G\"", dsl::kMaxNesting - 1, "inner = system \"Innermost\"\n")
        + "}\nview v {\n  include **\n}\n";
    const std::string frames = "model {\na = system\ns = scenario {\n"
        + wrapped("loop", dsl::kMaxNesting - 2, "a -> a \"Innermost\"\n")
        + "}\n}\nview v of s {\n}\n";
    for (const std::string* source : { &elements, &groups, &frames }) {
        const auto parsed = dsl::parse(*source);
        ASSERT_TRUE(parsed.diagnostics.empty()) << parsed.diagnostics[0].message;
        const auto drawn = host::render_view(parsed.model, "v", { });
        ASSERT_TRUE(drawn) << drawn.error().message;
        EXPECT_NE(drawn->svg.find("Innermost"), std::string::npos);
    }
}

TEST(ExportDiagram, OneNamedView)
{
    host::ExportOptions options;
    options.view = "second";
    auto xml = bytes(host::ExportFormat::Drawio, options);
    EXPECT_EQ(count(xml, "<diagram "), 1u);
    EXPECT_NE(xml.find("second"), std::string::npos);
}

TEST(ExportDiagram, AnUnknownViewListsTheViews)
{
    host::ExportOptions options;
    options.view = "nope";
    auto result = host::export_diagram(model(), host::ExportFormat::Svg, options, { });
    const auto* failure = std::get_if<host::ExportError>(&result);
    ASSERT_NE(failure, nullptr);
    EXPECT_EQ(failure->kind, host::ExportError::Kind::NotFound);
    EXPECT_EQ(failure->message, "no view \"nope\" (views: first, second)");
}

TEST(ExportDiagram, Bpmn)
{
    auto xml = bytes(host::ExportFormat::Bpmn);
    EXPECT_NE(xml.find("definitions"), std::string::npos);
    EXPECT_EQ(count(xml, "<bpmndi:BPMNDiagram"), 2u);
}

TEST(ExportDiagram, PngRefusesABadBackgroundBeforeDrawing)
{
    host::ExportOptions options;
    options.background = "white";
    auto result = host::export_diagram(model(), host::ExportFormat::Png, options, { });
    const auto* failure = std::get_if<host::ExportError>(&result);
    ASSERT_NE(failure, nullptr);
    EXPECT_EQ(failure->kind, host::ExportError::Kind::InvalidArgument);
    EXPECT_NE(failure->message.find("#rgb"), std::string::npos);
}

TEST(ExportDiagram, PngTakesABackground)
{
    host::ExportOptions options;
    options.scale = 1;
    options.background = "#ffffff";
    auto result = host::export_diagram(model(), host::ExportFormat::Png, options, { });
    if (const auto* failure = std::get_if<host::ExportError>(&result);
        failure && failure->kind == host::ExportError::Kind::Unsupported) {
        GTEST_SKIP() << "no PNG backend in this build";
    }
    ASSERT_TRUE(std::holds_alternative<host::Exported>(result));
    EXPECT_EQ(std::get<host::Exported>(result).bytes.substr(1, 3), "PNG");
}

TEST(ExportFormatNamed, KnowsTheFiveFormatsByTheirLowerCaseNames)
{
    EXPECT_EQ(host::export_format_named("svg"), host::ExportFormat::Svg);
    EXPECT_EQ(host::export_format_named("png"), host::ExportFormat::Png);
    EXPECT_EQ(host::export_format_named("pdf"), host::ExportFormat::Pdf);
    EXPECT_EQ(host::export_format_named("drawio"), host::ExportFormat::Drawio);
    EXPECT_EQ(host::export_format_named("bpmn"), host::ExportFormat::Bpmn);
    EXPECT_FALSE(host::export_format_named("SVG"));
    EXPECT_FALSE(host::export_format_named("jpeg"));
    EXPECT_FALSE(host::export_format_named(""));
}

TEST(CheckExportOptions, OnlyPngHasOptionsToRefuse)
{
    host::ExportOptions bad;
    bad.scale = 0;
    bad.background = "white";
    EXPECT_FALSE(host::check_export_options(host::ExportFormat::Svg, bad));
    EXPECT_FALSE(host::check_export_options(host::ExportFormat::Pdf, bad));
    EXPECT_FALSE(host::check_export_options(host::ExportFormat::Drawio, bad));
    EXPECT_FALSE(host::check_export_options(host::ExportFormat::Bpmn, bad));
    for (double scale : { 0.0, -1.0, 8.5, std::numeric_limits<double>::quiet_NaN(),
             std::numeric_limits<double>::infinity() }) {
        host::ExportOptions options;
        options.scale = scale;
        auto refused = host::check_export_options(host::ExportFormat::Png, options);
        ASSERT_TRUE(refused) << scale;
        EXPECT_EQ(refused->kind, host::ExportError::Kind::InvalidArgument);
    }
    host::ExportOptions good;
    good.scale = 8;
    good.background = "#fff";
    EXPECT_FALSE(host::check_export_options(host::ExportFormat::Png, good));
}

TEST(ExportDiagram, ANotationThatDrawsOtherElementsIsExportedInTheLibrarysOwnDrawing)
{
    // Chen draws a relates line as a diamond and two lines; the draw.io file holds the model's
    // elements and lines, so the page is written in the er library's own drawing.
    const char* source = R"(import "er"
model {
  a = er:entity "A" {
    id = er:attribute "id" key true
  }
  b = er:entity "B"
  ab = a -[er:relates]-> b "has"
}
view chen {
  include *
  notation er:chen
}
)";
    const Model m = with_default_view(dsl::parse(source).model);
    const LibraryArt art = host::resolve_for_model(m, "x.draw").set.renderer();
    host::ExportOptions chen_only;
    chen_only.view = "chen";
    auto svg = host::export_diagram(m, host::ExportFormat::Svg, chen_only, art);
    ASSERT_TRUE(std::holds_alternative<host::Exported>(svg));
    EXPECT_NE(std::get<host::Exported>(svg).bytes.find("data-id=\"~ab\""), std::string::npos);
    auto drawio = host::export_diagram(m, host::ExportFormat::Drawio, { }, art);
    ASSERT_TRUE(std::holds_alternative<host::Exported>(drawio));
    const std::string& xml = std::get<host::Exported>(drawio).bytes;
    EXPECT_EQ(xml.find('~'), std::string::npos) << xml;
    // And the export says so.
    const auto& notes = std::get<host::Exported>(drawio).notes;
    ASSERT_EQ(notes.size(), 1u);
    EXPECT_NE(notes.front().find("notation er:chen"), std::string::npos) << notes.front();
    EXPECT_NE(xml.find("id=\"ab\""), std::string::npos) << xml;
}

TEST(LibraryWarnings, AModelGetsTheWarningsItsSourceWould)
{
    // c4 is built in, so it resolves offline; the warning is about the shape it does not have.
    const char* source
        = "import \"c4\" as c4\nstyle a { shape c4:nosuch }\nmodel {\n  a = system\n}\n";
    host::Analysis analysis = host::analyze(source, "x.draw");
    ASSERT_EQ(analysis.library_warnings.size(), 1u);
    EXPECT_NE(analysis.library_warnings.front().find("no shape \"c4:nosuch\""), std::string::npos);
    const Model& parsed = analysis.parse.model;
    EXPECT_EQ(host::library_warnings(parsed, host::resolve_for_model(parsed, "x.draw")),
        analysis.library_warnings);
}

TEST(LibraryWarnings, AKindDeclarationNamesItself)
{
    // A model without its source (from JSON) has its built-in library's kinds checked here.
    host::Analysis analysis
        = host::analyze("import \"c4\" as c4\nkind k = c4:nosuch {}\n", "x.draw");
    const Model& parsed = analysis.parse.model;
    EXPECT_EQ(host::library_warnings(parsed, host::resolve_for_model(parsed, "x.draw")),
        (std::vector<std::string> { "kind k: no kind \"c4:nosuch\" in its library" }));
}

TEST(LibraryWarnings, ABuiltInLibraryKindTheTextReportsIsSaidOnce)
{
    // The text reports a built-in library's kinds itself, at the kind, as every app's editor shows
    // them: not again among the library warnings, nor as a second diagnostic.
    host::Analysis analysis
        = host::analyze("import \"er\" as er\nimport \"bpmn\" as b\nkind k = er:nosuch {}\n"
                        "model {\n  a = er:attribute2 \"A\"\n  s = b:start_event \"S\"\n}\n",
            "x.draw");
    EXPECT_TRUE(analysis.library_warnings.empty())
        << testing::PrintToString(analysis.library_warnings);
    std::vector<std::string> said;
    for (const auto& d : analysis.parse.diagnostics) {
        said.push_back(host::format_diagnostic(d));
    }
    EXPECT_EQ(said,
        (std::vector<std::string> { "3:10: warning: No kind \"er:nosuch\" in its library",
            "5:7: warning: No kind \"er:attribute2\" in its library; did you mean "
            "er:attribute?",
            "6:7: error: \"b:start_event\" was renamed: write b:start" }));
    EXPECT_EQ(analysis.errors, 1);
}

TEST(LibraryWarnings, AnOldNameInAKindDeclarationIsAnErrorAtItsBaseOrShape)
{
    // bpmn renamed `user_task`: in a `kind` declaration it is an error, at the name, not dropped.
    host::Analysis analysis = host::analyze("import \"bpmn\" as b\nkind step = b:user_task "
                                            "{}\nkind other = process { shape b:user_task }\n"
                                            "kind late = process { shape b:start_event_timer }\n",
        "x.draw");
    std::vector<std::string> errors;
    for (const auto& d : analysis.parse.diagnostics) {
        if (d.severity == dsl::Severity::Error) {
            errors.push_back(std::to_string(d.line) + ": " + d.message);
        }
    }
    EXPECT_EQ(errors,
        (std::vector<std::string> { "2: \"b:user_task\" was renamed: write b:usertask",
            "3: \"b:user_task\" was renamed: write the kind as its base: kind other = b:usertask { "
            "… }",
            "4: \"b:start_event_timer\" was renamed: write the kind as its base: kind late = "
            "b:start { … }; a kind declaration takes no facts: its elements are now "
            "written b:start trigger timer" }));
}

TEST(LibraryWarnings, AnOldNameAsAStyleBlocksShapeIsAnErrorAtTheShapeKept)
{
    // With `shape` twice the last is kept, and so is the one the error is at, even where the first
    // is a `shape` lowering rejected and still an entry.
    const std::string styled
        = "import \"bpmn\" as b\nstyle process {\n  shape 3\n  shape b:user_task\n}\n";
    host::Analysis in_style = host::analyze(styled, "x.draw");
    std::vector<std::string> at;
    for (const auto& d : in_style.parse.diagnostics) {
        if (d.message.find("b:user_task") != std::string::npos) {
            at.push_back(styled.substr(d.span.from, d.span.to - d.span.from));
        }
    }
    EXPECT_EQ(at, std::vector<std::string> { "shape b:user_task" });
}

TEST(LibraryWarnings, ARuleForAKindTheLibraryLacksWarnsInTheDocumentAndItsThemes)
{
    host::Analysis analysis
        = host::analyze("import \"c4\" as c4\nstyle c4:nod { fill \"#ffffff\" }\ntheme t {\n  "
                        "style c4:infrastructur { fill \"#ffffff\" }\n}\n",
            "x.draw");
    EXPECT_EQ(analysis.library_warnings,
        (std::vector<std::string> {
            "style c4:nod: no kind \"c4:nod\" in its library; did you mean c4:node?",
            "theme t, style c4:infrastructur: no kind \"c4:infrastructur\" in its library; did you "
            "mean c4:infrastructure?" }));
}

TEST(LibraryWarnings, AViewsNotationTheLibraryLacksNamesTheView)
{
    host::Analysis analysis = host::analyze("import \"c4\" as c4\nmodel {\n  a = system\n}\nview v "
                                            "{\n  include *\n  notation c4:chen\n}\n",
        "x.draw");
    ASSERT_EQ(analysis.library_warnings.size(), 1u);
    EXPECT_EQ(analysis.library_warnings.front().rfind(
                  "view v: no notation \"c4:chen\" in its library", 0),
        0u)
        << analysis.library_warnings.front();
    const Model& parsed = analysis.parse.model;
    EXPECT_EQ(host::library_warnings(parsed, host::resolve_for_model(parsed, "x.draw")),
        analysis.library_warnings);
}

namespace {

    // Art with one library kind, `acme:thing`, drawn as a box by default and as an ellipse in the
    // notation `acme:round`.
    LibraryArt notation_test_art()
    {
        LibraryArt art;
        art.kinds = [](const std::string& ref) -> std::optional<KindArt> {
            if (ref != "acme:thing") {
                return std::nullopt;
            }
            KindArt k;
            k.shape = "rect";
            k.label = "Thing";
            return k;
        };
        art.notations = [kinds = art.kinds](const std::string& ref) -> std::optional<NotationArt> {
            if (ref != "acme:round") {
                return std::nullopt;
            }
            NotationArt n;
            n.kinds = [kinds](const std::string& kind) -> std::optional<KindArt> {
                auto k = kinds(kind);
                if (k) {
                    k->shape = "ellipse";
                }
                return k;
            };
            return n;
        };
        return art;
    }

    const char* kNotationSource = R"(model {
  t = acme:thing "T"
}

view own {
  include *
}

view round {
  include *
  notation acme:round
}
)";

} // namespace

TEST(ExportDiagram, EachViewIsDrawnInItsNotation)
{
    const Model m = with_default_view(dsl::parse(kNotationSource).model);
    const LibraryArt art = notation_test_art();
    auto svg_of = [&](const char* view) {
        host::ExportOptions options;
        options.view = view;
        auto result = host::export_diagram(m, host::ExportFormat::Svg, options, art);
        if (const auto* failure = std::get_if<host::ExportError>(&result)) {
            ADD_FAILURE() << failure->message;
            return std::string();
        }
        return std::get<host::Exported>(std::move(result)).bytes;
    };
    EXPECT_EQ(count(svg_of("own"), "<ellipse"), 0u);
    EXPECT_EQ(count(svg_of("round"), "<ellipse"), 1u);
    auto rendered = host::render_view(m, "round", art);
    ASSERT_TRUE(rendered.ok());
    EXPECT_EQ(count(rendered->svg, "<ellipse"), 1u);

    // draw.io writes a page per view, each in its own view's notation.
    auto drawio = host::export_diagram(m, host::ExportFormat::Drawio, { }, art);
    ASSERT_TRUE(std::holds_alternative<host::Exported>(drawio));
    EXPECT_EQ(count(std::get<host::Exported>(drawio).bytes, "ellipse"), 1u);
}

#if !defined(_WIN32)
namespace {
    /// `source` analysed with one library on disk, `name` 1.0.0 with the manifest fields `fields`,
    /// in a cache of its own that DIADRAW_CACHE points to while it runs.
    host::Analysis analyze_with_library(
        const std::string& name, const std::string& fields, std::string_view source)
    {
        struct Cache {
            std::filesystem::path path;
            std::optional<std::string> was;
            ~Cache()
            {
                if (was) {
                    setenv("DIADRAW_CACHE", was->c_str(), 1);
                } else {
                    unsetenv("DIADRAW_CACHE");
                }
                std::filesystem::remove_all(path);
            }
        } cache { std::filesystem::temp_directory_path()
                / ("diadraw-diagram-test-cache-" + std::to_string(::getpid())),
            std::nullopt };
        if (const char* was = std::getenv("DIADRAW_CACHE")) {
            cache.was = was;
        }
        std::filesystem::create_directories(cache.path / name);
        std::ofstream(cache.path / name / "1.0.0.json")
            << R"({"format":"diadraw-library","formatVersion":1,"name":")" << name
            << R"(","version":"1.0.0","license":"MIT",)" << fields << "}";
        setenv("DIADRAW_CACHE", cache.path.c_str(), 1);
        return host::analyze(source, (cache.path / "x.draw").string());
    }
} // namespace

TEST(LibraryWarnings, TheBareSpellingOfALinesRuleIsAnErrorForALibraryOnDisk)
{
    host::Analysis analysis = analyze_with_library("acme",
        R"("shapes":{"box":{"base":"rect"}},"relationships":{"flow":{"label":"Flow"}})",
        "import \"acme@^1\"\n\nstyle acme:flow { dashed true }\nstyle relationship acme:flw "
        "{}\nstyle "
        "relationship nope {}\n");
    EXPECT_EQ(analysis.errors, 1);
    // In order of position, before the core's own warning further down.
    ASSERT_EQ(analysis.parse.diagnostics.size(), 2u);
    EXPECT_EQ(host::format_diagnostic(analysis.parse.diagnostics.front()),
        "3:7: error: A rule for a relationship kind starts with `relationship`: write `style "
        "relationship acme:flow { "
        "… }`");
    EXPECT_EQ(analysis.library_warnings,
        (std::vector<std::string> {
            "style relationship acme:flw: no relationship kind \"acme:flw\" in its library; "
            "did you mean acme:flow?" }));
    // A model without its source gets the error as a warning too.
    const auto model_warnings = host::library_warnings(analysis.parse.model, analysis.libraries);
    ASSERT_EQ(model_warnings.size(), 2u);
    EXPECT_EQ(model_warnings[0],
        "style acme:flow: a rule for a relationship kind starts with `relationship`: write `style "
        "relationship "
        "acme:flow { … }`");
}

TEST(LibraryWarnings, ALineInACompartmentALibraryKindOnDiskLacksIsAnError)
{
    host::Analysis analysis = analyze_with_library("reqs",
        R"("kinds":{"req":{"base":"rect","compartments":["risk","verify"]}})",
        "import \"reqs@^1\"\n\nmodel {\n  a = reqs:req \"A\" risk \"high\" tech \"Go\"\n}\n");
    EXPECT_EQ(analysis.errors, 1);
    ASSERT_EQ(analysis.parse.diagnostics.size(), 1u);
    // Lowering knows the library the host passes it: at the clause, as for a built-in library's
    // kind.
    EXPECT_EQ(host::format_diagnostic(analysis.parse.diagnostics.front()),
        "4:32: error: Unknown clause \"tech\"; did you mean classifier?");
    EXPECT_TRUE(analysis.library_warnings.empty());
}
#endif

TEST(HintWarning, IsWordedOnce)
{
    EXPECT_EQ(host::hint_warning("{\"type\":\"pin\"}"),
        "layout could not honour hint {\"type\":\"pin\"}");
}

TEST(ExportDiagram, WritesATurnedContainerUprightToDrawio)
{
    const std::string source = R"(model {
  a = system "A" {
    b = container "B"
  }
}
view v {
  include *
)";
    auto xml = [&](const std::string& turn) {
        auto result
            = host::export_diagram(with_default_view(dsl::parse(source + turn + "}\n").model),
                host::ExportFormat::Drawio, { }, { });
        const auto* exported = std::get_if<host::Exported>(&result);
        return exported ? exported->bytes : std::string();
    };
    EXPECT_FALSE(xml("").empty());
    EXPECT_EQ(xml("  rotate a 30\n"), xml(""));
}

} // namespace diagram_test
