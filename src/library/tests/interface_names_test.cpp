// A component's written interface names and its lines in step: a name a line draws is not drawn
// again (draw_names_once), one no line joins is a warning, and both follow a rename.

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/library/line_rows.hpp"
#include "diadraw/model/operations.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace interface_names_test {

using namespace dd;

namespace {

    using Lines = std::vector<std::string>;

    std::string document(const std::string& body, const std::string& after = "")
    {
        return "import \"uml\"\n\nmodel {\n" + body + "}\n" + after;
    }

    const std::string kLists = "\nview v {\n  include *\n  notation uml:interfacelists\n}\n";
    const std::string kView = "\nview v {\n  include *\n}\n";
    const std::string kInterfaces
        = "  orders = uml:interface \"IOrders\"\n  payment = uml:interface \"IPayment\"\n";

    /// Element `id`'s compartment as view `v` draws it.
    Lines drawn(const std::string& source, std::string_view id, std::string_view compartment)
    {
        const Model model = test::parsed_model(source);
        const LibraryArt art = test::builtin_art(model);
        auto view = resolve_view(model, "v", kind_bases(art.kinds));
        EXPECT_TRUE(view.ok());
        draw_in_notation(*view, notation_art(art, view->view.notation));
        for (const Element& e : view->elements) {
            if (e.id == id) {
                return test::compartment_lines_of(e, compartment);
            }
        }
        ADD_FAILURE() << id << " is not drawn";
        return { };
    }

    editor::Session session_of(const std::string& source)
    {
        return editor::Session(source, [](const Model& m) { return test::builtin_art(m); });
    }

    /// `source` with interface `id` given `name`, as the inspector's Name field does.
    std::string renamed(const std::string& source, const std::string& id, const std::string& name)
    {
        editor::Session session = session_of(source);
        Element e = *session.model().elements.find(id);
        e.name = name;
        EXPECT_TRUE(session.update_element(e).ok());
        return session.source();
    }

} // namespace

TEST(InterfaceNames, ANameTheLineDrawsIsNotDrawnInTheBox)
{
    const std::string body
        = "  shop = uml:component \"Shop\" provided \"IOrders\" provided \"IAdmin\" required "
          "\"IPayment\"\n"
        + kInterfaces + "  shop -[uml:provides]-> orders\n  shop -[uml:requires]-> payment\n";
    EXPECT_EQ(drawn(document(body, kView), "shop", "provided"), (Lines { "IAdmin" }));
    EXPECT_EQ(drawn(document(body, kView), "shop", "required"), Lines { });
    // Drawn as lists, each is one row.
    EXPECT_EQ(drawn(document(body, kLists), "shop", "provided"), (Lines { "IOrders", "IAdmin" }));
    EXPECT_EQ(drawn(document(body, kLists), "shop", "required"), (Lines { "IPayment" }));
    // A view without the ball keeps the name.
    const std::string alone = document(body, "\nview v {\n  include shop\n}\n");
    EXPECT_EQ(drawn(alone, "shop", "provided"), (Lines { "IOrders", "IAdmin" }));
}

TEST(InterfaceNames, AnInterfaceThatKeepsItsBallHasNoRow)
{
    // Its tag keeps it drawn in the lists too.
    const std::string body = "  shop = uml:component \"Shop\" provided \"IOrders\"\n"
                             "  orders = uml:interface \"IOrders\" tag \"public\"\n"
                             "  shop -[uml:provides]-> orders\n";
    EXPECT_EQ(drawn(document(body, kLists), "shop", "provided"), Lines { });
}

TEST(InterfaceNames, OnlyALineOfThatSortDrawsTheName)
{
    const std::string shop = "  shop = uml:component \"Shop\" provided \"IOrders\" {\n"
                             "    web = port \"Web\"\n  }\n"
        + kInterfaces;
    const auto rows = [&](const std::string& line) {
        const dsl::ParseResult parsed = dsl::parse(document(shop + line, kView));
        EXPECT_TRUE(test::errors(parsed).empty());
        const LibraryArt art = test::builtin_art(parsed.model);
        auto view = resolve_view(parsed.model, "v", kind_bases(art.kinds));
        draw_in_notation(*view, art);
        return test::compartment_lines_of(view->elements[0], "provided");
    };
    EXPECT_EQ(rows("  shop -[uml:requires]-> orders\n"), (Lines { "IOrders" }));
    EXPECT_EQ(rows("  shop -> orders\n"), (Lines { "IOrders" }));
    EXPECT_EQ(rows("  shop -[uml:provides]-> payment\n"), (Lines { "IOrders" }));
    EXPECT_EQ(rows("  shop.web -[uml:provides]-> orders\n"), Lines { });
}

TEST(InterfaceNames, DrawioWritesANameOnce)
{
    const std::string source
        = document("  shop = uml:component \"Shop\" provided \"IOrders\" provided \"IAdmin\"\n"
                + kInterfaces + "  shop -[uml:provides]-> orders\n",
            kView);
    editor::Session session = session_of(source);
    auto render = session.render("v", false, false);
    ASSERT_TRUE(render.ok());
    io::DrawioPage page { "v", std::move(render->geometry.nodes),
        std::move(render->geometry.edges) };
    const std::string xml = io::export_drawio(session.model(), { page }, session.art());
    const auto first = xml.find("IOrders");
    ASSERT_NE(first, std::string::npos);
    EXPECT_EQ(xml.find("IOrders", first + 1), std::string::npos) << xml;
    EXPECT_TRUE(test::contains(xml, "IAdmin"));
}

TEST(InterfaceNames, ANameNoLineJoinsIsAWarning)
{
    const std::string shop
        = "  shop = uml:component \"Shop\" provided \"IOrders\" required \"IPayment\"\n";
    EXPECT_EQ(test::warnings(dsl::parse(document(shop + kInterfaces))),
        (Lines { "\"IOrders\" is an interface here, but Shop has no uml:provides line to it: "
                 "write shop -[uml:provides]-> orders",
            "\"IPayment\" is an interface here, but Shop has no uml:requires line to it: "
            "write shop -[uml:requires]-> payment" }));
    // The other sort of line is not it.
    EXPECT_EQ(test::warnings(dsl::parse(document(shop + kInterfaces
                                 + "  shop -[uml:requires]-> orders\n"
                                   "  shop -[uml:requires]-> payment\n")))
                  .size(),
        1U);
    const auto none = [](const std::string& body) {
        EXPECT_EQ(test::warnings(dsl::parse(document(body))), Lines { }) << body;
    };
    none(shop); // no interface has the names
    none(shop + "  orders = uml:class \"IOrders\"\n");
    none(
        shop + kInterfaces + "  shop -[uml:provides]-> orders\n  shop -[uml:requires]-> payment\n");
    // A port's line is its component's, and of two of a name, one is enough.
    none("  shop = uml:component \"Shop\" provided \"IOrders\" {\n    web = port \"Web\"\n  }\n"
         "  other = uml:interface \"IOrders\"\n"
        + kInterfaces + "  shop.web -[uml:provides]-> orders\n");
}

TEST(InterfaceNames, TheWarningIsAtTheNameAndInTheDocumentsWords)
{
    const std::string source = "import \"uml\" as u\n\nkind service = u:component {\n}\n\nmodel {\n"
                               "  shop = service \"Shop\" provided \"IOrders\" provided "
                               "\"IOrders\"\n  orders = u:interface \"IOrders\"\n}\n";
    const dsl::ParseResult parsed = dsl::parse(source);
    ASSERT_EQ(parsed.diagnostics.size(), 1U);
    EXPECT_TRUE(test::contains(parsed.diagnostics[0].message, "shop -[u:provides]-> orders"));
    EXPECT_EQ(parsed.diagnostics[0].span.from, source.find("\"IOrders\""));
}

TEST(InterfaceNames, ANameOnTwoLinesIsOne)
{
    const std::string shop = "  shop = uml:component \"Shop\\nservice\" provided \"I\\nOrders\"\n"
                             "  orders = uml:interface \"I\\nOrders\"\n";
    EXPECT_EQ(test::warnings(dsl::parse(document(shop))),
        (Lines { "\"I Orders\" is an interface here, but Shop service has no uml:provides line to "
                 "it: write shop -[uml:provides]-> orders" }));
    const std::string joined = document(shop + "  shop -[uml:provides]-> orders\n", kView);
    EXPECT_EQ(drawn(joined, "shop", "provided"), Lines { });
    EXPECT_EQ(
        drawn(document(shop + "  shop -[uml:provides]-> orders\n", kLists), "shop", "provided")
            .size(),
        1U);
    EXPECT_TRUE(test::contains(renamed(joined, "orders", "ISales"), "provided \"ISales\""));
}

TEST(InterfaceNames, AnEmptyNameNamesNothing)
{
    EXPECT_EQ(test::warnings(dsl::parse(document("  shop = uml:component \"Shop\" provided \"\"\n"
                                                 "  orders = uml:interface \"\"\n"))),
        Lines { });
}

TEST(InterfaceNames, AnImportedFilesListsAreItsOwn)
{
    const std::string source = "import \"shop.draw\"\n"
        + document("  orders = uml:interface \"IOrders\"\n  shop -[uml:provides]-> orders\n");
    dsl::ParseOptions options;
    options.file = "main.draw";
    options.imports = [](const std::string&) -> std::optional<std::string> {
        return document("  shop = uml:component \"Shop\" provided \"IOrders\" "
                        "provided \"IAdmin\"\n  admin = uml:interface \"IAdmin\"\n");
    };
    const dsl::ParseResult parsed = dsl::parse(source, options);
    EXPECT_TRUE(parsed.diagnostics.empty());
    ASSERT_TRUE(parsed.model.elements.contains("shop"));
    editor::Session session(source, [](const Model& m) { return test::builtin_art(m); });
    session.set_imports(options.file, options.imports);
    Element e = *session.model().elements.find("orders");
    e.name = "ISales";
    const auto update = session.update_element(e);
    ASSERT_TRUE(update.ok() && *update);
    EXPECT_TRUE((*update)->minimal);
    EXPECT_EQ(test::compartment_lines_of(*session.model().elements.find("shop"), "provided"),
        (Lines { "IOrders", "IAdmin" }));
}

TEST(InterfaceNames, AWrittenNameFollowsTheInterfacesName)
{
    const std::string lines
        = "  shop -[uml:provides]-> orders\n  crm.api -[uml:requires]-> orders\n";
    const auto body = [&](const std::string& name) {
        return document("  shop = uml:component \"Shop\" provided \"IAdmin\" provided \"" + name
            + "\"\n  crm = uml:component \"CRM\" required \"" + name
            + "\" {\n    api = port \"API\"\n  }\n"
              "  // not joined to it\n  old = uml:component \"Old\" required \"IOrders\"\n"
              "  orders = uml:interface \""
            + name + "\"\n" + lines);
    };
    EXPECT_EQ(renamed(body("IOrders"), "orders", "ISales"), body("ISales"));
}

TEST(InterfaceNames, ANameAlreadyThereIsNotWrittenTwice)
{
    const std::string source
        = document("  shop = uml:component \"Shop\" provided \"IOrders\" provided \"ISales\"\n"
            + kInterfaces + "  shop -[uml:provides]-> orders\n");
    const std::string now = renamed(source, "orders", "ISales");
    EXPECT_TRUE(test::contains(now, "\"Shop\" provided \"ISales\"\n")) << now;
}

TEST(InterfaceNames, ANameAnotherInterfaceStillHasStays)
{
    const std::string source = document("  shop = uml:component \"Shop\" provided \"IOrders\"\n"
                                        "  other = uml:interface \"IOrders\"\n"
        + kInterfaces + "  shop -[uml:provides]-> orders\n  shop -[uml:provides]-> other\n");
    EXPECT_TRUE(test::contains(renamed(source, "orders", "ISales"), "provided \"IOrders\""));
}

TEST(InterfaceNames, TwoInterfacesCanSwapNamesInOneEdit)
{
    const auto body = [](const std::string& a, const std::string& b) {
        return document("  shop = uml:component \"Shop\" provided \"" + a + "\" provided \"" + b
            + "\"\n  orders = uml:interface \"" + a + "\"\n  sales = uml:interface \"" + b
            + "\"\n  shop -[uml:provides]-> orders\n  shop -[uml:provides]-> sales\n");
    };
    editor::Session session = session_of(body("A", "B"));
    ASSERT_TRUE(session
            .apply(op::Batch {
                { op::RenameElement { "orders", "B" }, op::RenameElement { "sales", "A" } } })
            .ok());
    EXPECT_EQ(session.source(), body("B", "A"));
}

TEST(InterfaceNames, AnInterfaceWithoutALabelGoesByItsId)
{
    const auto body = [](const std::string& id) {
        return document("  shop = uml:component \"Shop\" provided \"" + id + "\"\n  " + id
            + " = uml:interface\n  shop -[uml:provides]-> " + id + "\n");
    };
    editor::Session session = session_of(body("IOrders"));
    const auto rename = session.rename_element("IOrders", "ISales");
    ASSERT_TRUE(rename.ok() && *rename);
    EXPECT_EQ(session.source(), body("ISales"));
    // With a label, its id is not in the text, and stays out of it.
    const std::string labelled = document("  shop = uml:component \"Shop\" provided \"IOrders\"\n"
        + kInterfaces + "  shop -[uml:provides]-> orders\n");
    editor::Session other = session_of(labelled);
    ASSERT_TRUE(other.rename_element("orders", "sales").ok());
    EXPECT_TRUE(test::contains(other.source(), "provided \"IOrders\"")) << other.source();
}

TEST(InterfaceNames, AJoinedInterfacesNameFollowsTheOneItJoins)
{
    editor::Session session = session_of(
        document("  shop = uml:component \"Shop\" required \"IPay\"\n"
                 "  bank = uml:component \"Bank\" provided \"IPayment\" required \"IPay\"\n"
                 "  pay = uml:interface \"IPay\"\n  payment = uml:interface \"IPayment\"\n"
                 "  shop -[uml:requires]-> pay\n  bank -[uml:provides]-> payment\n",
            kView));
    ASSERT_TRUE(session.join_interfaces("v", "pay", "payment").ok());
    EXPECT_TRUE(test::contains(session.source(), "\"Shop\" required \"IPayment\"\n"))
        << session.source();
    // What Bank wrote was no line of its.
    EXPECT_TRUE(test::contains(session.source(), "provided \"IPayment\" required \"IPay\"\n"))
        << session.source();
    EXPECT_TRUE(session.parsed().diagnostics.empty());
}

TEST(Cost, NamesAndLinesAreMatchedInLinearTime)
{
    const auto cost = [](int n) {
        std::string names, lines;
        for (int i = 0; i < n; ++i) {
            const std::string at = std::to_string(i);
            names += " provided \"I" + at + "\"";
            lines += "  i" + at + " = uml:interface \"I" + at + "\"\n  shop -[uml:provides]-> i"
                + at + "\n";
        }
        const Model model = test::parsed_model(
            document("  shop = uml:component \"Shop\"" + names + "\n" + lines, kView));
        const LibraryArt art = test::builtin_art(model);
        const auto view = resolve_view(model, "v", kind_bases(art.kinds));
        EXPECT_TRUE(view.ok());
        return test::fastest_seconds([&] {
            ResolvedView copy = *view;
            draw_in_notation(copy, art);
            EXPECT_TRUE(library::unjoined_names(
                model, library::known_manifests(model, { }), kind_bases(art.kinds))
                    .empty());
        });
    };
    EXPECT_LT(cost(4000), 10 * cost(1000) + 0.02);
}

TEST(Cost, ManyInterfacesOfOneNameAreMatchedInLinearTime)
{
    // `n` components that write the name, and `n` interfaces that have it, joined to none.
    const auto cost = [](int n) {
        std::string body;
        for (int i = 0; i < n; ++i) {
            const std::string at = std::to_string(i);
            body += "  c" + at + " = uml:component \"C\" provided \"I\"\n  i" + at
                + " = uml:interface \"I\"\n  c" + at + " -[uml:requires]-> i" + at + "\n";
        }
        const Model model = dsl::parse(document(body)).model; // with its warnings
        const KindBaseResolver bases = kind_bases(test::builtin_art(model).kinds);
        return test::fastest_seconds([&] {
            EXPECT_EQ(
                library::unjoined_names(model, library::known_manifests(model, { }), bases).size(),
                static_cast<std::size_t>(n));
        });
    };
    EXPECT_LT(cost(4000), 10 * cost(1000) + 0.02);
}

} // namespace interface_names_test
