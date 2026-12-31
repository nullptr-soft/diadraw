// Canvas edits of `style` blocks and themes (op::AddStyleRule, UpdateStyleRule, RemoveStyleRule,
// SetTheme, AddTheme, UpdateTheme, RemoveTheme, RenameTheme): the model operations and the text
// they write. Each becomes the smallest edit of the statement or entry it touches, so comments,
// alignment and the order entries were written in stay as they were.

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <random>
#include <sstream>
#include <string>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace style_update_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    const std::string kSource = R"(// Shop, container level
theme brand extends dark {
  background "#101418"
  style relationship { stroke "#9aa5b1" }   // lines
  style person { fill "#08427b" stroke "#052e56" }
}

theme brand

style container {
  fill "#438dd5"   // blue
  stroke "#3c7fc0"
}

style tag "external" { fill "#999999" dashed true }

model {
  shop = system "Shop" {
    web = container "Web app"
  }
}

view checkout of shop {
  include *
}
)";

    const std::string kPlain = R"(// Shop
model {
  web = container "Web app"
}

view main {
  include *
}
)";

    SourceUpdate update(const Operation& op, const std::string& source = kSource)
    {
        auto r = update_source(source, op);
        EXPECT_TRUE(r.ok()) << (r.ok() ? "" : r.error().message);
        if (!r.ok()) {
            return { };
        }
        for (const auto& d : r->result.diagnostics) {
            EXPECT_NE(d.severity, Severity::Error) << d.message;
        }
        EXPECT_EQ(print(r->result.model), print(r->model));
        EXPECT_TRUE(r->minimal) << r->source;
        return std::move(*r);
    }

    StyleRule rule(const std::string& source, std::size_t index)
    {
        return parse(source).model.styles[index];
    }
    ThemeDef theme(const std::string& source, std::size_t index)
    {
        return parse(source).model.themes[index];
    }

} // namespace

TEST(StyleBlocks, ChangingAValueRewritesOnlyThatEntry)
{
    StyleRule r = rule(kSource, 0);
    r.style.set("fill", "#1168bd");
    auto u = update(op::UpdateStyleRule { 0, r });
    ASSERT_EQ(u.edits.size(), 1u);
    EXPECT_EQ(u.edits[0].insert, "fill \"#1168bd\"");
    EXPECT_NE(u.source.find("  fill \"#1168bd\"   // blue\n"), std::string::npos);
}

TEST(StyleBlocks, NewKeysGoAtTheEndAndDroppedOnesLeaveWithTheirLine)
{
    StyleRule r = rule(kSource, 0);
    r.style = Style { { "fill", "#438dd5" }, { "fontColor", "#ffffff" } };
    auto u = update(op::UpdateStyleRule { 0, r });
    EXPECT_NE(u.source.find(
                  "style container {\n  fill \"#438dd5\"   // blue\n  fontColor \"#ffffff\"\n}"),
        std::string::npos)
        << u.source;
}

TEST(StyleBlocks, OneLineBlocksStayOnOneLine)
{
    StyleRule r = rule(kSource, 1);
    r.style = Style { { "fill", "#999999" }, { "dashed", "1" }, { "opacity", "60" } };
    auto u = update(op::UpdateStyleRule { 1, r });
    EXPECT_NE(u.source.find("style tag \"external\" { fill \"#999999\" dashed true opacity 60 }"),
        std::string::npos)
        << u.source;
    r.style = Style { { "dashed", "1" } };
    u = update(op::UpdateStyleRule { 1, r });
    EXPECT_NE(u.source.find("style tag \"external\" { dashed true }"), std::string::npos)
        << u.source;
}

TEST(StyleBlocks, KeysAddedToAnEmptyBlockGoOnePerLine)
{
    // An empty `{}` keeps no layout of its own: the block is written as the printer writes one.
    const std::string source = "style database {}\n\ntheme night extends dark {}\n\n" + kPlain;
    StyleRule r = rule(source, 0);
    r.style = Style { { "fill", "#ffe6cc" }, { "stroke", "#6c8ebf" } };
    auto u = update(op::UpdateStyleRule { 0, r }, source);
    EXPECT_TRUE(u.source.starts_with(
        "style database {\n  fill \"#ffe6cc\"\n  stroke \"#6c8ebf\"\n}\n\ntheme"))
        << u.source;
    ThemeDef t = theme(source, 0);
    t.values.set("background", "#101418");
    u = update(op::UpdateTheme { t }, source);
    EXPECT_NE(u.source.find("theme night extends dark {\n  background \"#101418\"\n}\n"),
        std::string::npos)
        << u.source;
    // A rule's empty block inside a theme takes the theme's indent.
    const std::string nested = "theme night extends dark {\n  style person {}\n}\n\n" + kPlain;
    t = theme(nested, 0);
    t.rules[0].style.set("fill", "#08427b");
    u = update(op::UpdateTheme { t }, nested);
    EXPECT_NE(u.source.find(
                  "theme night extends dark {\n  style person {\n    fill \"#08427b\"\n  }\n}\n"),
        std::string::npos)
        << u.source;
}

TEST(StyleBlocks, AnEmptyBlockInsideAOneLineThemeStaysOnItsLine)
{
    const std::string source = "theme night extends dark { style person {} }\n\n" + kPlain;
    ThemeDef t = theme(source, 0);
    t.rules[0].style.set("fill", "#08427b");
    auto u = update(op::UpdateTheme { t }, source);
    EXPECT_TRUE(
        u.source.starts_with("theme night extends dark { style person { fill \"#08427b\" } }\n"))
        << u.source;
}

TEST(StyleBlocks, KeysAddedToABlockWrittenWithoutBracesKeepWhatWasWritten)
{
    // The parser keeps a block whose `{` or `}` is missing: adding a key must neither throw nor
    // take it for an empty `{}`, and every word written stays.
    const std::string model = "model {\n  a = process\n}\n";
    for (const std::string& source : { "style database\n" + model, model + "style database",
             model + "style a { x", model + "style a { stroke" }) {
        const ParseResult parsed = parse(source);
        ASSERT_FALSE(parsed.model.styles.empty()) << source;
        StyleRule r = parsed.model.styles[0];
        r.style.set("fill", "#ffe6cc");
        std::optional<Result<SourceUpdate>> u;
        ASSERT_NO_THROW(u.emplace(update_source(source, op::UpdateStyleRule { 0, r }))) << source;
        // A text the patcher cannot read well enough is printed again instead (not minimal).
        if (!u->ok() || !(*u)->minimal) {
            continue;
        }
        const std::string& written = (*u)->source;
        std::istringstream words(source.substr(source.find("style")));
        for (std::string word; words >> word;) {
            EXPECT_NE(written.find(word), std::string::npos) << written;
        }
        EXPECT_NE(written.find("fill \"#ffe6cc\""), std::string::npos) << written;
    }
}

TEST(StyleBlocks, AnAddedOrChangedOnOffKeyIsWrittenTrueOrFalse)
{
    StyleRule r = rule(kSource, 1);
    r.style = Style { { "fill", "#999999" }, { "dashed", "0" }, { "bold", "1" } };
    auto u = update(op::UpdateStyleRule { 1, r });
    EXPECT_NE(u.source.find("style tag \"external\" { fill \"#999999\" dashed false bold true }"),
        std::string::npos)
        << u.source;
}

TEST(StyleBlocks, ChangingTheSelectorKeepsTheBody)
{
    StyleRule r = rule(kSource, 1);
    r.kind = "container";
    auto u = update(op::UpdateStyleRule { 1, r });
    ASSERT_EQ(u.edits.size(), 1u);
    EXPECT_NE(u.source.find("style container tag \"external\" { fill \"#999999\" dashed true }"),
        std::string::npos);
}

TEST(StyleBlocks, AddedBlocksJoinTheOthers)
{
    StyleRule r;
    r.target = StyleTarget::Relationships;
    r.tag = "async";
    r.style = Style { { "dashed", "1" } };
    auto u = update(op::AddStyleRule { r, std::nullopt });
    EXPECT_NE(u.source.find("{ fill \"#999999\" dashed true }\n\nstyle relationship tag \"async\" "
                            "{\n  dashed true\n}\n\nmodel"),
        std::string::npos)
        << u.source;
    u = update(op::AddStyleRule { r, 0 });
    EXPECT_NE(u.source.find("theme brand\n\nstyle relationship tag \"async\" {\n  dashed "
                            "true\n}\n\nstyle container {"),
        std::string::npos)
        << u.source;
}

TEST(StyleBlocks, TheFirstBlockGoesAboveTheModelAndItsComment)
{
    StyleRule r;
    r.kind = "container";
    r.style = Style { { "fill", "#438dd5" } };
    auto u = update(op::AddStyleRule { r, std::nullopt }, kPlain);
    EXPECT_EQ(u.source.substr(0, u.source.find("model")),
        "style container {\n  fill \"#438dd5\"\n}\n\n// Shop\n");
}

TEST(StyleBlocks, RemovingABlockTakesItsLinesAndOneBlankLine)
{
    auto u = update(op::RemoveStyleRule { 0 });
    EXPECT_NE(u.source.find("theme brand\n\nstyle tag \"external\""), std::string::npos)
        << u.source;
    u = update(op::RemoveStyleRule { 1 });
    EXPECT_NE(u.source.find("  stroke \"#3c7fc0\"\n}\n\nmodel {"), std::string::npos) << u.source;
}

TEST(StyleBlocks, TheOperationsEditThem)
{
    Model model = parse(kSource).model;
    StyleRule r = rule(kSource, 0);
    r.style.set("fill", "#000000");
    const auto& was = model.styles;
    ASSERT_EQ(was.size(), 2u);
    using Rules = std::vector<StyleRule>;
    EXPECT_EQ(test::apply_ok(model, op::UpdateStyleRule { 0, r }).styles, (Rules { r, was[1] }));
    EXPECT_EQ(test::apply_ok(model, op::RemoveStyleRule { 1 }).styles, (Rules { was[0] }));
    EXPECT_EQ(
        test::apply_ok(model, op::AddStyleRule { r, 1 }).styles, (Rules { was[0], r, was[1] }));
}

TEST(StyleBlocks, RefusesWhatCannotBeWritten)
{
    Model model = parse(kSource).model;
    StyleRule r;
    r.kind = "my kind";
    EXPECT_FALSE(apply_operation(model, op::AddStyleRule { r, std::nullopt }).ok());
    r.kind = "relationship";
    EXPECT_FALSE(apply_operation(model, op::AddStyleRule { r, std::nullopt }).ok());
    r.kind.reset();
    r.style = Style { { "fill color", "red" } };
    EXPECT_FALSE(apply_operation(model, op::AddStyleRule { r, std::nullopt }).ok());
    r.style = Style { };
    r.target = StyleTarget::Relationships;
    r.kind = "my kind";
    EXPECT_FALSE(apply_operation(model, op::AddStyleRule { r, std::nullopt }).ok());
    r.kind = "uml:inherits"; // a relationship rule may name a relationship kind
    EXPECT_TRUE(apply_operation(model, op::AddStyleRule { r, std::nullopt }).ok());
    EXPECT_FALSE(apply_operation(model, op::RemoveStyleRule { 7 }).ok());
}

TEST(Themes, PickingAThemeRewritesTheStatement)
{
    auto u = update(op::SetTheme { std::nullopt, "mono" });
    ASSERT_EQ(u.edits.size(), 1u);
    EXPECT_EQ(u.edits[0].insert, "theme mono");
    u = update(op::SetTheme { std::nullopt, std::nullopt });
    EXPECT_NE(u.source.find("}\n\nstyle container {"), std::string::npos) << u.source;
    EXPECT_EQ(u.source.find("theme brand\n"), std::string::npos);
}

TEST(Themes, TheFirstThemeStatementGoesAboveTheModel)
{
    auto u = update(op::SetTheme { std::nullopt, "dark" }, kPlain);
    EXPECT_EQ(u.source.substr(0, 20), "theme dark\n\n// Shop\n");
}

TEST(Themes, AViewPicksItsOwnTheme)
{
    auto u = update(op::SetTheme { "checkout", "default" });
    EXPECT_NE(u.source.find("view checkout of shop {\n  include *\n  theme default\n}"),
        std::string::npos)
        << u.source;
    auto back = update(op::SetTheme { "checkout", std::nullopt }, u.source);
    EXPECT_EQ(back.source, kSource);
}

TEST(Themes, UpdatingADeclarationTouchesOnlyWhatChanged)
{
    ThemeDef t = theme(kSource, 0);
    t.base = "mono";
    t.rules[0].style.set("stroke", "#cccccc");
    t.values.set("fontFamily", "IBM Plex Sans, sans-serif");
    t.rules[1].style.set("fontColor", "#ffffff");
    auto u = update(op::UpdateTheme { t });
    EXPECT_NE(u.source.find(R"(theme brand extends mono {
  background "#101418"
  style relationship { stroke "#cccccc" }   // lines
  style person { fill "#08427b" stroke "#052e56" fontColor "#ffffff" }
  fontFamily "IBM Plex Sans, sans-serif"
})"),
        std::string::npos)
        << u.source;
}

TEST(Themes, RulesComeAndGo)
{
    ThemeDef t = theme(kSource, 0);
    t.rules.pop_back();
    t.rules.push_back({ StyleTarget::Elements, std::string("container"), std::nullopt,
        Style { { "fill", "#1168bd" } } });
    t.base.reset();
    auto u = update(op::UpdateTheme { t });
    EXPECT_NE(u.source.find(R"(theme brand {
  background "#101418"
  style relationship { stroke "#9aa5b1" }   // lines
  style container { fill "#1168bd" }
})"),
        std::string::npos)
        << u.source;
}

TEST(Themes, DeclaringAndRemovingAThemeMovesWholeStatements)
{
    ThemeDef t;
    t.name = "print";
    t.base = "mono";
    t.values.set("background", "#ffffff");
    auto u = update(
        op::Batch { { op::AddTheme { t, std::nullopt }, op::SetTheme { std::nullopt, "print" } } },
        kPlain);
    EXPECT_EQ(u.source.substr(0, u.source.find("model")),
        "theme print extends mono {\n  background \"#ffffff\"\n}\n\ntheme print\n\n// Shop\n");
    auto removed = update(op::RemoveTheme { "brand" });
    EXPECT_EQ(removed.source.substr(0, 39), "// Shop, container level\n\ntheme dark\n\ns");
}

namespace {

    /// A theme that everything can name: the document, two views and another theme.
    const std::string kUsed = R"(// The house style
theme brand extends dark { // for print too
  background "#101418"
  style person { fill "#08427b" } // blue
}

theme night extends brand /* darker */ {
  background "#000000"
}

theme   brand // the document's

model {
  a = person
}

view one {
  theme brand // the same
  include *
}

view two {
  theme night
}
)";

    /// `text` with every `from` in it replaced by `to`.
    std::string replaced(std::string text, std::string_view from, std::string_view to)
    {
        for (auto at = text.find(from); at != std::string::npos;
            at = text.find(from, at + to.size())) {
            text.replace(at, from.size(), to);
        }
        return text;
    }

} // namespace

TEST(Themes, RenamingAThemeChangesOnlyItsNameWhereverItStands)
{
    auto u = update(op::RenameTheme { "brand", "house" }, kUsed);
    EXPECT_TRUE(u.minimal);
    EXPECT_EQ(u.source, replaced(kUsed, "brand", "house"));
    // One that an error elsewhere in the text stands beside, and one that a later statement
    // overrides.
    const std::string twice
        = "theme brand {}\ntheme brand\ntheme dark\nmodel {\n  a = = person\n}\n";
    auto again = update_source(twice, op::RenameTheme { "brand", "house" });
    ASSERT_TRUE(again);
    EXPECT_EQ(again->source, replaced(twice, "brand", "house"));
    // A tag, an id and a library's theme with the same word are something else.
    const std::string others = "theme brand {}\nmodel {\n  brand = person tag \"brand\"\n}\n"
                               "view v {\n  theme brand\n  include brand\n}\n";
    EXPECT_EQ(update(op::RenameTheme { "brand", "house" }, others).source,
        "theme house {}\nmodel {\n  brand = person tag \"brand\"\n}\n"
        "view v {\n  theme house\n  include brand\n}\n");
}

TEST(Themes, RenamingAThemeNeedsAFreeName)
{
    for (const std::string to : { "night", "two words", "acme:brand", "", "dark" }) {
        EXPECT_FALSE(update_source(kUsed, op::RenameTheme { "brand", to })) << to;
    }
    EXPECT_FALSE(update_source(kUsed, op::RenameTheme { "nope", "house" }));
    EXPECT_EQ(update(op::RenameTheme { "brand", "brand" }, kUsed).source, kUsed);
    // One that a statement names already, though nothing declares it.
    const std::string named = kUsed + "\nview three {\n  theme dark // keep\n  theme house\n}\n";
    const auto taken = update_source(named, op::RenameTheme { "brand", "house" });
    ASSERT_FALSE(taken);
    EXPECT_EQ(taken.error().message,
        "Line 28 names a theme \"house\" already, which is not declared: give this one another "
        "name");
    EXPECT_FALSE(update_source(named, op::Batch { { op::RenameTheme { "brand", "house" } } }));
    // A built-in one is refused as such, and one that a step before frees is free.
    const auto built_in = update_source(kUsed, op::RenameTheme { "brand", "dark" });
    ASSERT_FALSE(built_in);
    EXPECT_NE(built_in.error().message.find("\"dark\" is a built-in theme"), std::string::npos)
        << built_in.error().message;
    const auto freed = update_source(kUsed,
        op::Batch { { op::RenameTheme { "night", "old" }, op::RenameTheme { "brand", "night" } } });
    ASSERT_TRUE(freed) << freed.error().message;
    EXPECT_EQ(freed->source, replaced(replaced(kUsed, "night", "old"), "brand", "night"));
}

TEST(Themes, RemovingAThemePutsTheOneItExtendsInItsPlace)
{
    auto u = update(op::RemoveTheme { "brand" }, kUsed);
    EXPECT_TRUE(u.minimal);
    EXPECT_EQ(u.source, R"(// The house style

theme night extends dark /* darker */ {
  background "#000000"
}

theme   dark // the document's

model {
  a = person
}

view one {
  theme dark // the same
  include *
}

view two {
  theme night
}
)");
}

TEST(Themes, RemovingAThemeThatExtendsNoneGoesBackToTheDefault)
{
    // Nothing names the default theme, but a view that would take the document's then.
    const std::string plain = "theme brand {}\n\ntheme night extends brand {}\n\ntheme brand\n\n"
                              "model {\n  a = person\n}\n\nview v {\n  theme brand\n}\n";
    EXPECT_EQ(update(op::RemoveTheme { "brand" }, plain).source,
        "theme night {}\n\nmodel {\n  a = person\n}\n\nview v {\n}\n");
    const std::string other = replaced(plain, "\n\ntheme brand\n", "\n\ntheme night\n");
    EXPECT_EQ(update(op::RemoveTheme { "brand" }, other).source,
        "theme night {}\n\ntheme night\n\nmodel {\n  a = person\n}\n\n"
        "view v {\n  theme default\n}\n");
}

TEST(Themes, RemovingAThemeTakesTheStatementsItOverrodeWhenNoThemeIsLeft)
{
    const std::string model = "// the shop\nmodel {\n  a   = person // buyer\n}\n";
    const auto removed = [&](const std::string& source) {
        auto u = update_source(source, op::RemoveTheme { "brand" });
        EXPECT_TRUE(u && u->minimal) << source;
        return u ? u->source : std::string();
    };
    // The earlier statement, or a later one that nothing declares, would count otherwise.
    EXPECT_EQ(
        removed("theme brand {}\n\ntheme dark // old\ntheme brand\ntheme nope\n\n" + model), model);
    EXPECT_EQ(removed("theme brand {}\n\n" + model
                  + "\nview v {\n  theme dark // old\n  theme brand\n  include * // all\n}\n"),
        model + "\nview v {\n  include * // all\n}\n");
    // A theme that extends one there is none of leaves its name, alone.
    EXPECT_EQ(removed("theme brand extends nope {}\n\ntheme dark\ntheme brand // now\n\n" + model),
        "theme nope // now\n\n" + model);
    // One with a known theme in its place stays as it is.
    EXPECT_EQ(removed("theme brand extends mono {}\n\ntheme dark // old\ntheme brand\n\n" + model),
        "theme dark // old\ntheme mono\n\n" + model);
    // One that another statement overrides goes alone.
    EXPECT_EQ(removed("theme brand {}\n\ntheme brand\ntheme dark // now\n\n" + model),
        "theme dark // now\n\n" + model);
    // The document's `theme default` is no theme that a view would take.
    EXPECT_EQ(removed("theme brand {}\n\ntheme default\n\n" + model
                  + "\nview v {\n  theme brand\n  include *\n}\n"),
        "theme default\n\n" + model + "\nview v {\n  include *\n}\n");
}

TEST(Themes, RefusesToRemoveAThemeWithAnErrorInTheWay)
{
    const std::string open = "theme brand {\n  background \"#101418\"\n\nfoo bar\nqux = 1\n";
    EXPECT_FALSE(update_source(open, op::RemoveTheme { "brand" }));
    // Two that extend each other are an error to mend first.
    EXPECT_FALSE(
        update_source("theme a extends b {}\ntheme b extends a {}\n", op::RemoveTheme { "a" }));
}

TEST(Themes, RefusesBadNamesAndDuplicates)
{
    Model model = parse(kSource).model;
    ThemeDef t;
    t.name = "brand";
    EXPECT_FALSE(apply_operation(model, op::AddTheme { t, std::nullopt }).ok());
    t.name = "two words";
    EXPECT_FALSE(apply_operation(model, op::AddTheme { t, std::nullopt }).ok());
    t.name = "nope";
    EXPECT_FALSE(apply_operation(model, op::UpdateTheme { t }).ok());
    EXPECT_FALSE(apply_operation(model, op::SetTheme { "missing", "dark" }).ok());
    EXPECT_FALSE(apply_operation(model, op::SetTheme { std::nullopt, "not a name" }).ok());
}

TEST(Themes, OperationsRoundTripThroughJson)
{
    ThemeDef t = theme(kSource, 0);
    StyleRule r = rule(kSource, 1);
    for (const Operation& op : std::vector<Operation> { op::AddStyleRule { r, 2 },
             op::RemoveStyleRule { 1 }, op::UpdateStyleRule { 0, r },
             op::SetTheme { "checkout", "dark" }, op::SetTheme { std::nullopt, std::nullopt },
             op::AddTheme { t, 0 }, op::RemoveTheme { "brand" },
             op::RenameTheme { "brand", "house" }, op::UpdateTheme { t } }) {
        auto back = operation_from_json(Json::parse(to_json(op).dump()).value());
        ASSERT_TRUE(back.ok()) << to_json(op).dump();
        EXPECT_EQ(*back, op) << to_json(op).dump();
    }
}

// ── Random edits over the sample documents ───────────────────────────────────────────────────

namespace {

    std::vector<std::string> corpus()
    {
        std::vector<std::filesystem::path> files;
        for (const auto& entry : std::filesystem::directory_iterator(DIADRAW_CORPUS_DIR)) {
            if (entry.path().extension() == ".draw") {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());
        std::vector<std::string> out;
        for (const auto& f : files) {
            std::ifstream in(f, std::ios::binary);
            std::ostringstream text;
            text << in.rdbuf();
            out.push_back(text.str());
        }
        return out;
    }

    /// A random style or theme edit, as the inspector makes them.
    std::optional<Operation> random_style_operation(const Model& model, std::mt19937& rng, int n)
    {
        auto pick = [&](std::size_t size) {
            return static_cast<std::size_t>(rng() % std::max<std::size_t>(size, 1));
        };
        auto chance = [&](int percent) { return static_cast<int>(rng() % 100) < percent; };
        std::string tag = std::to_string(n);
        static const std::vector<std::string> kinds { "container", "person", "database",
            "process" };
        auto random_style = [&](Style style) {
            for (const auto& [k, v] : Style(style)) {
                if (chance(30)) {
                    style.set(k, "#" + tag + "a0a0a");
                }
            }
            if (chance(50)) {
                style.set(chance(50) ? "fill" : "fontColor", "#0" + tag + "0000");
            }
            if (chance(20)) {
                style.set("dashed", "1");
            }
            Style kept;
            for (const auto& [k, v] : style) {
                if (!chance(20)) {
                    kept.set(k, v);
                }
            }
            return kept;
        };
        switch (rng() % 7) {
        case 0: {
            StyleRule r;
            if (chance(30)) {
                r.target = StyleTarget::Relationships;
            } else if (chance(70)) {
                r.kind = kinds[pick(kinds.size())];
            }
            if (chance(40) || (r.target == StyleTarget::Elements && !r.kind)) {
                r.tag = "t" + tag;
            }
            r.style = random_style({ });
            return op::AddStyleRule { r,
                chance(50) ? std::optional(pick(model.styles.size() + 1)) : std::nullopt };
        }
        case 1:
            if (model.styles.empty()) {
                return std::nullopt;
            }
            return op::RemoveStyleRule { pick(model.styles.size()) };
        case 2: {
            if (model.styles.empty()) {
                return std::nullopt;
            }
            std::size_t i = pick(model.styles.size());
            StyleRule r = model.styles[i];
            r.style = random_style(r.style);
            if (chance(15) && r.target == StyleTarget::Elements) {
                r.kind = kinds[pick(kinds.size())];
            }
            return op::UpdateStyleRule { i, r };
        }
        case 3: {
            std::vector<std::string> themes { "dark", "mono", "default" };
            for (const ThemeDef& t : model.themes) {
                themes.push_back(t.name);
            }
            std::optional<std::string> theme;
            if (!chance(25)) {
                theme = themes[pick(themes.size())];
            }
            std::optional<ViewId> view;
            if (chance(40) && !model.views.keys().empty()) {
                view = model.views.keys()[pick(model.views.size())];
            }
            return op::SetTheme { view, theme };
        }
        case 4: {
            ThemeDef t;
            t.name = "theme" + tag + "x" + std::to_string(model.themes.size());
            if (chance(60)) {
                t.base = !model.themes.empty() && chance(50)
                    ? model.themes[pick(model.themes.size())].name
                    : std::string("dark");
            }
            if (chance(70)) {
                t.values.set("background", "#10" + tag + "418");
            }
            if (chance(50)) {
                t.rules.push_back({ StyleTarget::Elements, kinds[pick(kinds.size())], std::nullopt,
                    Style { { "fill", "#1168bd" } } });
            }
            return op::AddTheme { t,
                chance(50) ? std::optional(pick(model.themes.size() + 1)) : std::nullopt };
        }
        case 5:
            if (model.themes.empty()) {
                return std::nullopt;
            }
            if (chance(50)) {
                return op::RenameTheme { model.themes[pick(model.themes.size())].name,
                    "renamed" + tag };
            }
            return op::RemoveTheme { model.themes[pick(model.themes.size())].name };
        default: {
            if (model.themes.empty()) {
                return std::nullopt;
            }
            ThemeDef t = model.themes[pick(model.themes.size())];
            if (chance(30)) {
                t.base = chance(30) ? std::nullopt : std::optional<std::string>("mono");
            }
            t.values = random_style(t.values);
            for (auto& rule : t.rules) {
                rule.style = random_style(rule.style);
            }
            if (chance(30) && !t.rules.empty()) {
                t.rules.erase(t.rules.begin() + static_cast<std::ptrdiff_t>(pick(t.rules.size())));
            }
            if (chance(40)) {
                t.rules.push_back({ chance(30) ? StyleTarget::Relationships : StyleTarget::Elements,
                    std::nullopt, "t" + tag, Style { { "stroke", "#222222" } } });
            }
            return op::UpdateTheme { t };
        }
        }
    }

} // namespace

TEST(StyleEditsProperty, RandomEditsParseBackToTheExpectedModel)
{
    const auto files = corpus();
    ASSERT_FALSE(files.empty());
    std::mt19937 rng(7);
    int total = 0, minimal = 0;
    for (int run = 0; run < 200; ++run) {
        std::string source = files[rng() % files.size()];
        for (int step = 0; step < 6; ++step) {
            auto parsed = parse(source);
            auto op = random_style_operation(parsed.model, rng, step);
            if (!op) {
                continue;
            }
            auto result = update_source(source, *op, &parsed);
            if (!result) {
                continue;
            }
            std::size_t errors_before = 0, errors_after = 0;
            for (const auto& d : parsed.diagnostics) {
                errors_before += d.severity == Severity::Error;
            }
            for (const auto& d : result->result.diagnostics) {
                errors_after += d.severity == Severity::Error;
            }
            ASSERT_LE(errors_after, errors_before) << "run " << run << " step " << step << "\n"
                                                   << result->source;
            ASSERT_EQ(print(result->result.model), print(result->model))
                << "run " << run << " step " << step;
            ++total;
            if (result->minimal) {
                ++minimal;
            } else {
                ADD_FAILURE() << "reprinted: run " << run << " step " << step << " "
                              << to_json(*op).dump() << "\n"
                              << source;
            }
            source = result->source;
        }
    }
    EXPECT_GT(total, 600);
    EXPECT_GT(static_cast<double>(minimal) / total, 0.95);
}

TEST(StyleBlocks, TheFirstBlockGoesAfterTheKindsItMayName)
{
    const std::string source = "theme dark\n\nkind phase = process {}\n\nmodel {\n  a = phase\n}\n";
    StyleRule r;
    r.kind = "phase";
    r.style = Style { { "fill", "#438dd5" } };
    auto u = update(op::AddStyleRule { r, std::nullopt }, source);
    EXPECT_EQ(u.source,
        "theme dark\n\nkind phase = process {}\n\nstyle phase {\n  fill \"#438dd5\"\n}\n\nmodel "
        "{\n  a = phase\n}\n");
}

} // namespace style_update_test
