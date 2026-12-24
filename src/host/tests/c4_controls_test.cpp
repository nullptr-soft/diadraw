// The editor controls for the c4 library, as every native shell uses them: the c4 kinds in Add,
// after the ER kinds and grouped by the manifest's categories, with the `use` line they need. An
// instance is added without `of`, which the library then asks for, and without a name of its own
// (the manifest's `hideName`), so it is drawn with the name of what it is `of` once that is
// written.

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "document_helpers.hpp"
#include "host/document.hpp"

namespace c4_controls_test {

using namespace dd;
using namespace dd::host;
using dd::host::test::add_group;
using dd::host::test::add_values;
using dd::host::test::applied;

TEST(C4Controls, AddOffersTheC4KindsByCategoryAfterTheEr)
{
    auto c4 = add_group("C4");
    ASSERT_FALSE(c4.entries.empty());
    EXPECT_TRUE(c4.together);
    EXPECT_EQ(c4.previous, "ER");
    EXPECT_EQ(add_values(c4),
        (std::vector<std::string> { "c4:browserapp", "c4:mobileapp", "c4:environment", "c4:node",
            "c4:infrastructure", "c4:instance" }));
    EXPECT_EQ(c4.sections, (std::vector<std::string> { "Containers", "Deployment" }));
    EXPECT_EQ(
        *c4.entries.front(), (AddChoice { "c4:browserapp", "Browser app", "C4", "Containers" }));
}

TEST(C4Controls, AddingAC4KindAddsTheUseLineOnce)
{
    const std::string source = "model {\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    std::string text = applied(doc, source, doc.add("c4:node", &created));
    EXPECT_EQ(created, "node1");
    const Element* node = doc.session().model().elements.find("node1");
    ASSERT_TRUE(node);
    EXPECT_EQ(node->kind, "c4:node");
    EXPECT_EQ(node->name, "New deployment node");
    text = applied(doc, text, doc.add("c4:browserapp", &created));
    EXPECT_EQ(created, "browserapp1");
    const auto use = text.find("use \"c4@^1\"\n");
    ASSERT_NE(use, std::string::npos) << text;
    EXPECT_EQ(use, text.rfind("use \"c4@")) << text;
}

TEST(C4Controls, AnInstanceIsAddedBesideTheSelectionWithoutANameAndDrawnAsWhatItIsOf)
{
    const std::string source
        = "model {\n  api = container \"API\"\n}\n\nview main {\n  include *\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    // With the container selected: not placed in it, and not taken as what it is of.
    std::string text = applied(doc, source, doc.add("c4:instance", &created, { { "api" }, { } }));
    EXPECT_EQ(created, "instance1");
    const Element* instance = doc.session().model().elements.find("instance1");
    ASSERT_TRUE(instance);
    EXPECT_FALSE(instance->parent);
    EXPECT_TRUE(instance->facts.empty());
    // Once it says what it is of, it is drawn with that name.
    const std::string_view written = "  instance1 = c4:instance\n";
    const auto at = text.find(written);
    ASSERT_NE(at, std::string::npos) << text;
    text.replace(at, written.size(), "  instance1 = c4:instance of api\n");
    doc.set_text(text);
    auto refreshed = doc.refresh();
    ASSERT_TRUE(refreshed.render) << text;
    const auto svg = doc.svg();
    ASSERT_TRUE(svg);
    EXPECT_EQ(svg->find(">instance1<"), std::string::npos) << *svg;
    const auto api = svg->find(">API<");
    ASSERT_NE(api, std::string::npos) << *svg;
    EXPECT_NE(svg->find(">API<", api + 1), std::string::npos) << *svg;
}

TEST(C4Controls, EveryC4KindButTheInstanceAddsWithoutAProblem)
{
    for (const auto& id : library::builtin_kind_ids("c4")) {
        const std::string source = "model {\n}\n";
        Document doc(source, "test.draw");
        doc.refresh();
        std::string created;
        std::string text = applied(doc, source, doc.add("c4:" + id, &created));
        EXPECT_FALSE(created.empty()) << id;
        const Model& model = doc.session().model();
        ASSERT_TRUE(model.libraries) << id;
        EXPECT_TRUE(doc.session().parsed().diagnostics.empty()) << id << "\n" << text;
        const auto set = library::resolve_uses(*model.libraries, { library::builtin_source() }).set;
        const auto problems = library::LibraryCheck(model, set).unknown_references();
        if (id != "instance") {
            EXPECT_TRUE(problems.empty()) << id << "\n" << text;
            continue;
        }
        // An instance of nothing yet: the one warning asks for `of`.
        ASSERT_EQ(problems.size(), 1u) << text;
        EXPECT_FALSE(problems[0].error);
        EXPECT_EQ(problems[0].element, created);
        EXPECT_NE(problems[0].message().find("write `of`"), std::string::npos)
            << problems[0].message();
    }
}

TEST(C4Controls, TheSessionWritesAnInstanceWithoutANameAsAddDoes)
{
    // The web's Add writes the `use` line first and then creates the element through the session.
    const std::string source = "use \"c4@^1\" as k\n\nmodel {\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    auto instance = doc.session().create("k:instance", std::nullopt);
    ASSERT_TRUE(instance) << instance.error().message;
    EXPECT_EQ(instance->first, "instance1");
    auto node = doc.session().create("k:node", std::nullopt);
    ASSERT_TRUE(node) << node.error().message;
    EXPECT_NE(doc.session().source().find("  instance1 = k:instance\n"), std::string::npos)
        << doc.session().source();
    EXPECT_NE(doc.session().source().find("  node1 = k:node \"New deployment node\"\n"),
        std::string::npos)
        << doc.session().source();
}

} // namespace c4_controls_test
