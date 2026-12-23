// Every element a built-in library offers can be added to a diagram, as every app adds it: each
// entry of the native apps' Add panel (Document::add), and each shape, composite, kind and
// fragment of the web app's library palette (a shape's or a composite's element is created with
// `shape alias:id`, a kind's as `alias:id`, a fragment's text is put in the model). Each one is
// added to an empty diagram that uses its library; the edits the app applies give the session's
// text, and that text has no errors, names no kind or shape its library lacks, and lays out.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/model.hpp"
#include "document_helpers.hpp"
#include "helpers.hpp"
#include "host/diagram.hpp"
#include "host/document.hpp"

using namespace dd;
using namespace dd::host;
using dd::host::test::applied;

namespace {

constexpr std::string_view kView = "\nview main {\n  include *\n}\n";

/// What the apps show for `doc`'s text that adding a library's item should never cause: any
/// diagnostic, any library warning (an unresolved `use`, a kind, shape, theme or notation its
/// libraries lack), and a view that does not lay out.
std::vector<std::string> problems(Document& doc)
{
    Analysis analysis = analyze(doc.text(), "test.draw");
    std::vector<std::string> out;
    for (const auto& d : analysis.parse.diagnostics) {
        out.push_back(std::to_string(d.line) + ": " + d.message);
    }
    std::ranges::move(analysis.library_warnings, std::back_inserter(out));
    const auto refreshed = doc.refresh();
    if (refreshed.error || !refreshed.render) {
        out.push_back("does not lay out: " + refreshed.status);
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

} // namespace

TEST(LibraryItems, EveryAddPanelEntryAddsAnElement)
{
    const std::string source = "model {\n}\n" + std::string(kView);
    ASSERT_EQ(dd::test::errors(dsl::parse(source)), std::vector<std::string> { });
    for (const auto& choice : add_choices()) {
        SCOPED_TRACE(choice.value);
        Document doc(source, "test.draw");
        doc.refresh();
        std::string created;
        applied(doc, source, doc.add(choice.value, &created));
        EXPECT_TRUE(doc.session().model().elements.contains(created)) << doc.text();
        const Element* e = doc.session().model().elements.find(created);
        const std::string kind = e ? e->kind : std::string();
        EXPECT_EQ(unasked(problems(doc), kind), asks_for(kind)) << doc.text();
    }
}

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
    {
        Document empty(source, "test.draw");
        ASSERT_EQ(problems(empty), std::vector<std::string> { }) << source;
    }
    for (const auto& item : items) {
        SCOPED_TRACE(item.ref + " (" + item.type + ")");
        Document doc(source, "test.draw");
        if (item.type == "fragment") {
            auto text = set.expand(item.alias, item.id);
            ASSERT_TRUE(text);
            doc.set_text(head + "model {\n" + indented(*text) + "}\n" + std::string(kView));
            EXPECT_FALSE(doc.session().model().elements.empty()) << doc.text();
            EXPECT_EQ(problems(doc), std::vector<std::string> { }) << doc.text();
        } else {
            // As the web app inserts it (the WASM session's create): a kind as the kind, a shape or
            // a composite as the look of an element of the kind it draws (a component when it says
            // none), named after its label, where an empty name is no name.
            const bool kind = item.type == "kind";
            auto created = doc.session().create(kind ? item.ref : item.kind.value_or("component"),
                std::nullopt, kind || item.label.empty() ? std::nullopt : std::optional(item.label),
                kind ? std::nullopt : std::optional(item.ref));
            ASSERT_TRUE(created) << created.error().message;
            EXPECT_TRUE(doc.session().model().elements.contains(created->first));
            // The web app applies the update's edits to its text.
            const auto& update = created->second;
            EXPECT_FALSE(update.edits.empty());
            EXPECT_EQ(dsl::apply_edits(source, update.edits), doc.text());
            const std::string written = kind ? item.ref : item.kind.value_or("component");
            EXPECT_EQ(unasked(problems(doc), written), asks_for(written)) << doc.text();
        }
    }
}

INSTANTIATE_TEST_SUITE_P(BuiltIn, LibraryPalette, testing::ValuesIn(builtin_library_names()),
    [](const testing::TestParamInfo<std::string>& p) {
        std::string name = p.param; // `plantuml-aws`: a test's name holds no dash
        std::ranges::replace(name, '-', '_');
        return name;
    });

// The libraries Add offers, and bpmn (whose kinds only the palette offers), have items to add.
TEST(LibraryItems, TheAddLibrariesAndBpmnHavePaletteItems)
{
    std::set<std::string> names { "bpmn" };
    for (const auto& choice : add_choices()) {
        if (const auto colon = choice.value.find(':'); colon != std::string::npos) {
            names.insert(choice.value.substr(0, colon));
        }
    }
    EXPECT_GE(names.size(), 7U);
    for (const auto& name : names) {
        const LibraryUse use = library::new_library_use(Model { }, name);
        EXPECT_FALSE(library::LibrarySet({ { use, library::builtin_bundle_shared(name) } })
                .palette()
                .empty())
            << name;
    }
}
