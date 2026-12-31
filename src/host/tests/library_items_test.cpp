// Every element a built-in library offers can be added to a diagram, as the apps add it: each
// shape, composite, kind and fragment of the library palette (a shape's or a composite's element is
// created with `shape alias:id`, a kind's as `alias:id`, a fragment's text is put in the model).
// Each one is added to an empty diagram that uses its library; the edits the app applies give the
// session's text, and that text has no errors, names no kind or shape its library lacks, and lays
// out.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/model/views.hpp"
#include "helpers.hpp"
#include "host/diagram.hpp"
#include "session_helpers.hpp"

using namespace dd;
using namespace dd::host;
using dd::host::test::session_for;

namespace {

constexpr std::string_view kView = "\nview main {\n  include *\n}\n";

/// What the apps show for `text` that adding a library's item should never cause: any diagnostic,
/// any library warning (an unresolved `import`, a kind, shape, theme or notation its libraries
/// lack), and a view that does not lay out.
std::vector<std::string> problems(const std::string& text)
{
    Analysis analysis = analyze(text, "test.draw");
    std::vector<std::string> out;
    for (const auto& d : analysis.parse.diagnostics) {
        out.push_back(std::to_string(d.line) + ": " + d.message);
    }
    std::ranges::move(analysis.library_warnings, std::back_inserter(out));
    const Model model = with_default_view(analysis.parse.model);
    if (auto laid = layout_view(model, "main", analysis.libraries.set.renderer()); !laid) {
        out.push_back("does not lay out: " + laid.error().message);
    }
    return out;
}

/// What the library asks of a new element of `kind` (`alias:id`) that only its user can fill in, so
/// adding one warns: an instance's `of`, a boundary event's `on`, the lines an ER category set or
/// exclusive arc is drawn across. Every other kind adds an element that is complete.
std::vector<std::string> asks_for(std::string_view kind)
{
    // Without the element's id, which the ER ones name.
    static constexpr std::pair<std::string_view, std::string_view> kAsks[] = {
        { "c4:instance", "write `of`" },
        { "bpmn:boundary", "write `on`" },
        { "cmmn:entrycriterion", "write `on`" },
        { "cmmn:exitcriterion", "write `on`" },
        { "er:category", "is drawn alone: write `in " },
        { "er:arc", "drawn across two lines or more: write `in " },
    };
    for (const auto& [k, ask] : kAsks) {
        if (k == kind) {
            return { std::string(ask) };
        }
    }
    return { };
}

/// `problems`, with each one a kind asks for (asks_for) cut to that ask, to compare with it.
std::vector<std::string> unasked(std::vector<std::string> found, std::string_view kind)
{
    for (const auto& ask : asks_for(kind)) {
        for (auto& p : found) {
            if (p.find(ask) != std::string::npos) {
                p = ask;
            }
        }
    }
    return found;
}

/// The built-in libraries by name. Parses none, so registering the suite costs the other tests'
/// processes nothing.
std::vector<std::string> builtin_library_names()
{
    std::vector<std::string> out;
    for (const auto& info : library::builtin_libraries()) {
        out.emplace_back(info.name);
    }
    return out;
}

/// `text` indented into a model block line by line, as the web app's palette puts a fragment.
std::string indented(const std::string& text)
{
    std::string out;
    for (std::size_t at = 0; at <= text.size();) {
        const std::size_t end = std::min(text.find('\n', at), text.size());
        if (end > at) {
            out += "  " + text.substr(at, end - at);
        }
        out += '\n';
        at = end + 1;
    }
    return out;
}

TEST(LibraryItems, ACategorySetIsOfferedToTurn)
{
    // It holds lines, not boxes, and is a shape of its own.
    editor::Session session = session_for(R"(import "er"

model {
  p = er:entity "Person"
  s = er:entity "Student"
  kinds = er:category "kinds"
  s -[er:subtype]-> p in kinds
}

view v {
  include *
  rotate kinds 90
}
)");
    const auto r = dd::test::ok(session.render("v"));
    EXPECT_TRUE(r.geometry.rotations.contains("kinds"));
    EXPECT_TRUE(r.geometry.ignored_hints.empty());
    EXPECT_TRUE(editor::unturnable(r).empty());
}

} // namespace

class LibraryPalette : public testing::TestWithParam<std::string> { };

TEST_P(LibraryPalette, EveryItemAddsAnElement)
{
    const LibraryUse use = library::new_library_use(Model { }, GetParam());
    const auto bundle = library::builtin_bundle_shared(GetParam());
    ASSERT_TRUE(bundle);
    const library::LibrarySet set({ { use, bundle } });
    const auto items = set.palette();
    if (items.empty()) {
        GTEST_SKIP() << "A PlantUML set: maps names only, nothing to add";
    }
    const std::string head = dsl::print_use(use) + "\n\n";
    const std::string source = head + "model {\n}\n" + std::string(kView);
    ASSERT_EQ(problems(source), std::vector<std::string> { }) << source;
    // A kind of port (a UML pin) goes on an element, as Add puts it on the selected one.
    const std::string owned
        = head + "model {\n  owner = process \"Owner\"\n}\n" + std::string(kView);
    const auto bases = library::builtin_kind_bases(std::vector<LibraryUse> { use });
    for (const auto& item : items) {
        SCOPED_TRACE(item.ref + " (" + item.type + ")");
        if (item.type == "fragment") {
            auto text = set.expand(item.alias, item.id);
            ASSERT_TRUE(text);
            const std::string filled
                = head + "model {\n" + indented(*text) + "}\n" + std::string(kView);
            EXPECT_FALSE(session_for(filled).model().elements.empty()) << filled;
            EXPECT_EQ(problems(filled), std::vector<std::string> { }) << filled;
        } else {
            const bool port = item.type == "kind" && is_port_kind({ }, item.ref, bases);
            const std::string& before = port ? owned : source;
            editor::Session session = session_for(before);
            // As the web app inserts it (the WASM session's create): a kind as the kind, a shape or
            // a composite as the look of an element of the kind it draws (a component when it says
            // none), named after its label, where an empty name is no name.
            const bool kind = item.type == "kind";
            auto created = session.create(kind ? item.ref : item.kind.value_or("component"),
                port ? std::optional<ElementId>("owner") : std::nullopt,
                kind || item.label.empty() ? std::nullopt : std::optional(item.label),
                kind ? std::nullopt : std::optional(item.ref));
            ASSERT_TRUE(created) << created.error().message;
            EXPECT_TRUE(session.model().elements.contains(created->first));
            // The web app applies the update's edits to its text.
            const auto& update = created->second;
            EXPECT_FALSE(update.edits.empty());
            EXPECT_EQ(dsl::apply_edits(before, update.edits), session.source());
            const std::string written = kind ? item.ref : item.kind.value_or("component");
            EXPECT_EQ(unasked(problems(session.source()), written), asks_for(written))
                << session.source();
        }
    }
}

INSTANTIATE_TEST_SUITE_P(BuiltIn, LibraryPalette, testing::ValuesIn(builtin_library_names()),
    [](const testing::TestParamInfo<std::string>& p) {
        std::string name = p.param; // `plantuml-aws`: a test's name holds no dash
        std::ranges::replace(name, '-', '_');
        return name;
    });

// The libraries Add offers (ADD_LIBRARIES in src/apps/web/src/add-menu.ts), and bpmn (whose kinds
// only the palette offers), have items to add.
TEST(LibraryItems, TheAddLibrariesAndBpmnHavePaletteItems)
{
    for (const std::string_view name : { "flowchart", "uml", "er", "c4", "gcp", "aws", "bpmn" }) {
        const LibraryUse use = library::new_library_use(Model { }, name);
        EXPECT_FALSE(library::LibrarySet({ { use, library::builtin_bundle_shared(name) } })
                .palette()
                .empty())
            << name;
    }
}
