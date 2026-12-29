// The examples (host/examples.hpp) are corpus/*.draw, and every one opens cleanly: no parse errors
// or warnings, and every view lays out and renders with every hint honoured.

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include "diadraw/model/views.hpp"
#include "host/diagram.hpp"
#include "host/examples.hpp"
#include "host/files.hpp"

namespace examples_test {

using namespace dd;
using namespace dd::host;

TEST(Examples, AreTheCorpusFilesSortedByName)
{
    std::vector<std::string> files;
    for (const auto& entry : std::filesystem::directory_iterator(DIADRAW_CORPUS_DIR)) {
        if (entry.path().extension() == ".draw") {
            files.push_back(entry.path().stem().string());
        }
    }
    std::sort(files.begin(), files.end());
    std::vector<std::string> names;
    for (const auto& e : examples()) {
        names.emplace_back(e.name);
    }
    EXPECT_EQ(names, files);
}

TEST(Examples, CarryEachFileVerbatim)
{
    for (const auto& e : examples()) {
        auto text = read_file(
            (std::filesystem::path(DIADRAW_CORPUS_DIR) / (std::string(e.name) + ".draw")).string());
        ASSERT_TRUE(text) << e.name;
        std::string expected = *text;
        std::erase(expected, '\r'); // as the generator does
        EXPECT_EQ(e.source, expected) << e.name;
    }
}

TEST(Examples, AreFoundByName)
{
    ASSERT_FALSE(examples().empty());
    const Example& first = examples().front();
    const Example* found = find_example(first.name);
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->source, first.source);
    EXPECT_EQ(find_example("no-such-example"), nullptr);
}

TEST(Examples, ParseAndRenderEveryView)
{
    for (const auto& e : examples()) {
        SCOPED_TRACE(std::string(e.name));
        Analysis analysis = analyze(e.source);
        for (const auto& d : analysis.parse.diagnostics) {
            ADD_FAILURE() << "line " << d.line << ": " << d.message;
        }
        for (const auto& warning : analysis.library_warnings) {
            ADD_FAILURE() << warning;
        }
        const Model model = with_default_view(analysis.parse.model);
        const LibraryArt art = analysis.libraries.set.renderer();
        ASSERT_FALSE(model.views.keys().empty());
        for (const auto& view : model.views.keys()) {
            SCOPED_TRACE(view);
            auto rendered = render_view(model, view, art);
            ASSERT_TRUE(rendered) << rendered.error().message;
            EXPECT_EQ(rendered->svg.rfind("<svg", 0), 0u);
            EXPECT_TRUE(rendered->ignored_hints.empty());
        }
    }
}

} // namespace examples_test
