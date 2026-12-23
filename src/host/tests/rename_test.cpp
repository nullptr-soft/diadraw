// Renaming an element through a Document, as the shells' Rename Element… and inspectors do: the
// element a Rename acts on, the selection that follows it, and an inspector edit that renames
// and changes other fields at once.

#include <gtest/gtest.h>

#include "document_helpers.hpp"
#include "host/document.hpp"
#include "host/field_editors.hpp"

namespace rename_test {

using namespace dd;
using namespace dd::host;
using dd::host::test::applied;

namespace {

    const std::string kSource = R"(model {
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders"
  }
  user = person
  user -> shop.web
  shop.web -> shop.db
}
)";

    std::size_t at(const std::string& text, std::string_view what, std::size_t plus = 0)
    {
        return text.find(what) + plus;
    }

} // namespace

TEST(DocumentRename, RenamesTheElementTheTextOrTheSelectionNames)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    editor::Selection none;
    editor::Selection one { { "shop.db" }, { } };
    std::size_t web = at(kSource, "shop.web ->", 6); // on `web` in a reference
    // The text has the focus: its cursor wins over the selection.
    EXPECT_EQ(doc.element_to_rename(one, true, web), std::optional<std::string>("shop.web"));
    EXPECT_EQ(doc.element_to_rename(one, true, at(kSource, "system")), std::nullopt);
    // Otherwise the one selected element, or with none the one at the cursor.
    EXPECT_EQ(doc.element_to_rename(one, false, web), std::optional<std::string>("shop.db"));
    EXPECT_EQ(doc.element_to_rename(none, false, web), std::optional<std::string>("shop.web"));
    EXPECT_EQ(doc.element_to_rename(none, false, Document::kNoCaret), std::nullopt);
    // A declaration names its element too.
    EXPECT_EQ(doc.element_at(at(kSource, "shop =", 1)), std::optional<std::string>("shop"));
}

TEST(DocumentRename, TheSelectionFollowsTheRename)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    editor::Selection selection { { "shop", "shop.web", "user", "shopper" },
        { "user->shop.web", "shop.web->shop.db" } };
    std::string renamed;
    applied(doc, kSource, doc.rename_element("shop", " store ", &renamed));
    EXPECT_EQ(renamed, "store");
    auto after = doc.follow_rename(selection, "shop", renamed);
    // `shopper` only starts with the same letters: it stays.
    EXPECT_EQ(
        after.elements, (std::vector<std::string> { "store", "store.web", "user", "shopper" }));
    // The lines' ids were derived from their ends: they changed and leave the selection.
    EXPECT_TRUE(after.relationships.empty());
}

TEST(DocumentRename, AnInspectorEditRenamesAndUpdatesAsOneChange)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    auto fields = doc.fields("shop.web");
    ASSERT_TRUE(fields.has_value());
    fields->local_id = "store";
    fields->classifiers = "React";
    std::string renamed;
    auto change = doc.update(*fields, &renamed);
    ASSERT_TRUE(change.ok() && change->has_value());
    EXPECT_EQ(renamed, "shop.store");
    EXPECT_EQ((*change)->edits.size(), 1u); // one edit, so one undo step in a text view
    std::string text = applied(doc, kSource, change);
    EXPECT_NE(
        text.find("    store = container \"Web app\" classifier \"React\"\n"), std::string::npos);
    EXPECT_NE(text.find("  user -> shop.store\n  shop.store -> shop.db\n"), std::string::npos);
}

TEST(DocumentRename, ARenameStandsWhenTheOtherFieldsAreRefused)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    auto fields = doc.fields("shop.web");
    ASSERT_TRUE(fields.has_value());
    fields->local_id = "store";
    fields->kind = "not a kind";
    std::string renamed;
    auto change = doc.update(*fields, &renamed);
    ASSERT_TRUE(change.ok() && change->has_value());
    EXPECT_EQ(renamed, "shop.store");
    ASSERT_TRUE((*change)->note.has_value()); // says why the kind was not set
    std::string text = applied(doc, kSource, change);
    EXPECT_NE(text.find("    store = container \"Web app\"\n"), std::string::npos);
}

TEST(DocumentRename, ATakenNameChangesNothing)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    auto change = doc.rename_element("shop.web", "db");
    ASSERT_FALSE(change.ok());
    EXPECT_NE(change.error().message.find("already"), std::string::npos);
    EXPECT_EQ(doc.text(), kSource);
}

TEST(DocumentRename, ANameOnSeveralLinesReadsBack)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    std::string text = applied(doc, kSource, doc.rename("shop.db", "Orders\nand lines"));
    // One string with an escaped line break, which parses back to the same name.
    EXPECT_NE(text.find(R"(db = database "Orders\nand lines")"), std::string::npos) << text;
    EXPECT_EQ(doc.name_of("shop.db"), "Orders\nand lines");
}

// The Classifiers field shows the list joined with ", ": saving another field must not split a
// classifier that has a comma in it, nor rewrite its clauses.
TEST(DocumentFields, AClassifierWithACommaStaysWholeWhenAnotherFieldChanges)
{
    const std::string source = "model {\n  api = container \"API\" classifier \"Java, Spring MVC\" "
                               "classifier \"REST\"\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    auto fields = doc.fields("api");
    ASSERT_TRUE(fields.has_value());
    EXPECT_EQ(fields->classifiers, "Java, Spring MVC, REST");
    fields->name = "Orders API";
    std::string text = applied(doc, source, doc.update(*fields, nullptr));
    EXPECT_EQ(text,
        "model {\n  api = container \"Orders API\" classifier \"Java, Spring MVC\" classifier "
        "\"REST\"\n}\n");
    // Edited text is read as a list again.
    fields = doc.fields("api");
    ASSERT_TRUE(fields.has_value());
    fields->classifiers = "Java, REST";
    text = applied(doc, text, doc.update(*fields, nullptr));
    EXPECT_EQ(text,
        "model {\n  api = container \"Orders API\" classifier \"Java\" classifier \"REST\"\n}\n");
}

// A token field gives the list back trimmed and without repeats or empty entries: that is still
// the field left as it was, for an element and for a relationship.
TEST(DocumentFields, ATokenFieldsSpellingOfTheClassifiersChangesNothing)
{
    const std::string source
        = "model {\n  a = container \"A\" classifier \"Go\" classifier \"Go\" classifier \"\"\n"
          "  b = container \"B\"\n  a -> b \"calls\" classifier \" Java, Spring \"\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    auto fields = doc.fields("a");
    ASSERT_TRUE(fields.has_value());
    fields->classifiers = join_tags(split_tags(fields->classifiers));
    fields->name = "Alpha";
    std::string text = applied(doc, source, doc.update(*fields, nullptr));
    EXPECT_NE(
        text.find("a = container \"Alpha\" classifier \"Go\" classifier \"Go\" classifier \"\"\n"),
        std::string::npos)
        << text;
    auto rel = doc.relationship_fields("a->b");
    ASSERT_TRUE(rel.has_value());
    rel->classifiers = join_tags(split_tags(rel->classifiers));
    rel->label = "uses";
    text = applied(doc, text, doc.update(*rel));
    EXPECT_NE(text.find("a -> b \"uses\" classifier \" Java, Spring \"\n"), std::string::npos)
        << text;
}

TEST(DocumentReveal, RevealsTheOneElementElseTheOneGroupsHead)
{
    const std::string text = "model {\n  group \"Backend\"   {\n    api = container\n  }\n  group "
                             "\"Front\" {\n    web = container\n  }\n"
                             "  user = person\n}\n";
    Document doc(text, "test.draw");
    doc.refresh();
    editor::Selection group;
    group.groups = { "Backend" };
    auto head = doc.revealed(group);
    ASSERT_TRUE(head);
    EXPECT_EQ(text.substr(head->from, head->to - head->from), "group \"Backend\"");
    // An element wins over the group selected with it.
    editor::Selection both { { "user" }, { }, { "Backend" } };
    auto user = doc.revealed(both);
    ASSERT_TRUE(user);
    EXPECT_EQ(text.substr(user->from, user->to - user->from), "user");
    editor::Selection two;
    two.groups = { "Backend", "Front" };
    EXPECT_FALSE(doc.revealed(two));
    EXPECT_FALSE(doc.revealed({ }));
}

TEST(DocumentDecorations, ADraggedNoteIsPinnedWhereItLands)
{
    Document doc(
        "model {\n  api = container\n}\n\nview v {\n  include *\n  note \"Cached\" below api\n}\n",
        "test.draw");
    doc.choose_view("v");
    doc.refresh();
    auto change = doc.move_decoration(0, { 40.2, -10.6 });
    ASSERT_TRUE(change);
    ASSERT_TRUE(change->has_value());
    EXPECT_NE(doc.text().find("  note \"Cached\" at 40, -11\n"), std::string::npos) << doc.text();
    EXPECT_FALSE(doc.move_decoration(3, { 0, 0 }));
    editor::Selection note;
    note.decorations = { 0 };
    ASSERT_TRUE(doc.remove(note));
    EXPECT_EQ(doc.text().find("note"), std::string::npos) << doc.text();
}

TEST(DocumentReveal, RevealsTheOneDecorationsLine)
{
    const std::string text = "model {\n  api = container\n}\n\nview v {\n  include *\n  note "
                             "\"Cached\" below api { fill \"#fee\" }\n"
                             "  legend\n}\n";
    Document doc(text, "test.draw");
    doc.choose_view("v");
    doc.refresh();
    editor::Selection note;
    note.decorations = { 0 };
    auto line = doc.revealed(note);
    ASSERT_TRUE(line);
    EXPECT_EQ(text.substr(line->from, line->to - line->from),
        "note \"Cached\" below api { fill \"#fee\" }");
    note.decorations = { 0, 1 };
    EXPECT_FALSE(doc.revealed(note));
    note.decorations = { 5 };
    EXPECT_FALSE(doc.revealed(note));
    // An element wins.
    editor::Selection both { { "api" }, { } };
    both.decorations = { 1 };
    auto api = doc.revealed(both);
    ASSERT_TRUE(api);
    EXPECT_EQ(text.substr(api->from, api->to - api->from), "api");
}

} // namespace rename_test
