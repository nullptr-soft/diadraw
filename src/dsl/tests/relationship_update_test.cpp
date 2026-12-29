// Inspector edits of relationships (op::UpdateRelationship, op::RenameRelationships): the model
// operations and the text they write. Each changed property becomes the smallest edit of its own
// part of the line, and a new name moves the routes that point at the line along with it.

#include <gtest/gtest.h>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace relationship_update_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    const std::string kSource = R"(theme drawio
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db  = container "Orders DB"
    web -> db "writes" tag "sql" classifier "JDBC" prop "pool" "8"  // hot path
  }
  customer -> shop.web
  calls = customer -> shop.web "browses" prop "drawio.id" "7"
  pays = customer -> shop.web "pays"
}

view main {
  include *
  route pays via 10, 20
  route calls via 30, 40
}
style calls { stroke "#f00" }
)";

    Relationship relationship(const std::string& source, const std::string& id)
    {
        ParseResult parsed = parse(source);
        const Relationship* r = parsed.model.relationships.find(id);
        EXPECT_TRUE(r) << id;
        return r ? *r : Relationship { };
    }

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
        return std::move(*r);
    }

    std::string line_of(const std::string& text, const std::string& part)
    {
        auto at = text.find(part);
        if (at == std::string::npos) {
            return "";
        }
        auto start = text.rfind('\n', at);
        start = start == std::string::npos ? 0 : start + 1;
        return text.substr(start, text.find('\n', at) - start);
    }

    /// What the inspector does: the update for `after` (same id) with `name` as the line's name.
    SourceUpdate inspect(const Relationship& after, const std::optional<std::string>& name,
        const std::string& source = kSource, RelationshipId* renamed = nullptr)
    {
        auto op = editor::update_relationship_operation(parse(source).model, after, name, renamed);
        EXPECT_TRUE(op.ok()) << (op.ok() ? "" : op.error().message);
        if (!op.ok() || !*op) {
            return { };
        }
        return update(**op, source);
    }

} // namespace

TEST(UpdateRelationship, ChangesOnlyTheClausesThatChanged)
{
    Relationship r = relationship(kSource, "shop.web->shop.db");
    r.classifiers = { "R2DBC" };
    auto u = update(op::UpdateRelationship { r });
    EXPECT_TRUE(u.minimal);
    ASSERT_EQ(u.edits.size(), 1u);
    EXPECT_EQ(u.edits[0].insert, "classifier \"R2DBC\"");
    EXPECT_EQ(line_of(u.source, "web -> db"),
        R"(    web -> db "writes" tag "sql" classifier "R2DBC" prop "pool" "8"  // hot path)");
    EXPECT_EQ(*u.result.model.relationships.find(r.id), r);
}

TEST(UpdateRelationship, ChangesTheArrowWhereItIsWritten)
{
    Relationship r = relationship(kSource, "shop.web->shop.db");
    r.kind = "async";
    auto u = update(op::UpdateRelationship { r });
    EXPECT_TRUE(u.minimal);
    EXPECT_EQ(line_of(u.source, "web ->> db"),
        R"(    web ->> db "writes" tag "sql" classifier "JDBC" prop "pool" "8"  // hot path)");
    r.kind = "store";
    u = update(op::UpdateRelationship { r });
    EXPECT_TRUE(u.minimal);
    EXPECT_NE(u.source.find("    web -[store]-> db \"writes\""), std::string::npos);
    r.kind.reset();
    r.bidirectional = true;
    u = update(op::UpdateRelationship { r });
    EXPECT_TRUE(u.minimal);
    EXPECT_NE(u.source.find("    web <-> db \"writes\""), std::string::npos);
}

TEST(UpdateRelationship, AddsALabelAfterTheTargetAndNewClausesAtTheEnd)
{
    Relationship r = relationship(kSource, "customer->shop.web");
    r.label = "visits";
    r.classifiers = { "HTTPS" };
    r.tags = { "public" };
    auto u = update(op::UpdateRelationship { r });
    EXPECT_TRUE(u.minimal);
    EXPECT_EQ(line_of(u.source, "  customer -> shop.web"),
        R"(  customer -> shop.web "visits" classifier "HTTPS" tag "public")");

    // With clauses already there, the label still goes right after the target.
    Relationship db = relationship(kSource, "shop.web->shop.db");
    db.label.reset();
    u = update(op::UpdateRelationship { db });
    EXPECT_TRUE(u.minimal);
    EXPECT_EQ(line_of(u.source, "web -> db"),
        R"(    web -> db tag "sql" classifier "JDBC" prop "pool" "8"  // hot path)");
    db.label = "reads";
    u = update(op::UpdateRelationship { db }, u.source);
    EXPECT_TRUE(u.minimal);
    EXPECT_EQ(line_of(u.source, "web -> db"),
        R"(    web -> db "reads" tag "sql" classifier "JDBC" prop "pool" "8"  // hot path)");
}

TEST(UpdateRelationship, RemovesClausesAndRewritesProps)
{
    Relationship r = relationship(kSource, "calls");
    r.properties.set("retries", "3");
    auto u = update(op::UpdateRelationship { r });
    EXPECT_TRUE(u.minimal);
    EXPECT_EQ(line_of(u.source, "calls ="),
        R"(  calls = customer -> shop.web "browses" prop "drawio.id" "7" prop "retries" "3")");

    Relationship db = relationship(kSource, "shop.web->shop.db");
    db.tags.clear();
    db.properties.set("pool", "16");
    u = update(op::UpdateRelationship { db });
    EXPECT_TRUE(u.minimal);
    EXPECT_EQ(line_of(u.source, "web -> db"),
        R"(    web -> db "writes" classifier "JDBC" prop "pool" "16"  // hot path)");
}

TEST(UpdateRelationship, UndoesWithItsInverseAndRefusesToReconnect)
{
    Model model = parse(kSource).model;
    Relationship r = *model.relationships.find("calls");
    r.tags = { "a" };
    r.label.reset();
    auto applied = apply_operation(model, op::UpdateRelationship { r });
    ASSERT_TRUE(applied.ok());
    auto undone = apply_operation(applied->model, applied->inverse);
    ASSERT_TRUE(undone.ok());
    EXPECT_EQ(undone->model, model);

    Relationship moved = *model.relationships.find("calls");
    moved.target = { "shop.db" };
    EXPECT_FALSE(apply_operation(model, op::UpdateRelationship { moved }).ok());
    Relationship bad = *model.relationships.find("calls");
    bad.tags = { "" };
    EXPECT_FALSE(apply_operation(model, op::UpdateRelationship { bad }).ok());
    bad = *model.relationships.find("calls");
    bad.style = Style { { "a=b", "1" } };
    EXPECT_FALSE(apply_operation(model, op::UpdateRelationship { bad }).ok());
    bad.id = "nothing";
    EXPECT_FALSE(apply_operation(model, op::UpdateRelationship { bad }).ok());
}

TEST(RenameRelationships, RenamesAndMovesRoutesKeepingTheOrder)
{
    Model model = parse(kSource).model;
    auto applied = apply_operation(model, op::RenameRelationships { { { "calls", "browse" } } });
    ASSERT_TRUE(applied.ok());
    auto keys = applied->model.relationships.keys();
    EXPECT_EQ(keys,
        (std::vector<std::string> { "shop.web->shop.db", "customer->shop.web", "browse", "pays" }));
    const auto& hints = applied->model.views.find("main")->hints;
    EXPECT_EQ(std::get<RouteHint>(hints[1]).relationship, "browse");
    auto undone = apply_operation(applied->model, applied->inverse);
    ASSERT_TRUE(undone.ok());
    EXPECT_EQ(undone->model, model);
    EXPECT_EQ(undone->model.relationships.keys(), model.relationships.keys());

    // Swaps go together; collisions and unknown ids are refused.
    EXPECT_TRUE(apply_operation(model,
        op::RenameRelationships {
            { { "customer->shop.web", "pays" }, { "pays", "customer->shop.web" } } })
            .ok());
    EXPECT_FALSE(
        apply_operation(model, op::RenameRelationships { { { "calls", "customer->shop.web" } } })
            .ok());
    EXPECT_FALSE(apply_operation(model, op::RenameRelationships { { { "nothing", "x" } } }).ok());
    EXPECT_FALSE(apply_operation(model, op::RenameRelationships { { { "calls", "" } } }).ok());
}

TEST(RenameRelationships, RoundTripsThroughJson)
{
    for (Operation op :
        { Operation { op::RenameRelationships { { { "a", "b" }, { "c->d", "e" } } } },
            Operation { op::UpdateRelationship { relationship(kSource, "calls") } } }) {
        auto back = operation_from_json(to_json(op));
        ASSERT_TRUE(back.ok());
        EXPECT_EQ(*back, op);
    }
}

TEST(InspectRelationship, NamesALineAndItsRouteFollows)
{
    RelationshipId renamed;
    auto u = inspect(relationship(kSource, "pays"), "payment", kSource, &renamed);
    EXPECT_EQ(renamed, "payment");
    EXPECT_TRUE(u.minimal);
    EXPECT_EQ(line_of(u.source, "\"pays\""), R"(  payment = customer -> shop.web "pays")");
    EXPECT_EQ(line_of(u.source, "via 10"), R"(  route payment via 10, 20)");
    EXPECT_TRUE(u.result.model.relationships.contains("customer->shop.web"));
}

TEST(InspectRelationship, NamesTheUnnamedOfParallelLines)
{
    auto u = inspect(relationship(kSource, "customer->shop.web"), "visits");
    EXPECT_TRUE(u.minimal);
    EXPECT_EQ(line_of(u.source, "visits"), R"(  visits = customer -> shop.web)");
    EXPECT_EQ(line_of(u.source, "via 10"), R"(  route pays via 10, 20)");
    EXPECT_TRUE(u.result.diagnostics.empty());
}

TEST(InspectRelationship, ClearingANameDerivesTheIdAgain)
{
    const std::string source = R"(model {
  a = process
  b = process
  writes = a -> b "writes"
}
view main {
  route writes via 30, 40
}
)";
    auto u = inspect(relationship(source, "writes"), std::nullopt, source);
    EXPECT_TRUE(u.minimal);
    EXPECT_EQ(line_of(u.source, "\"writes\""), R"(  a -> b "writes")");
    EXPECT_EQ(line_of(u.source, "via 30"), R"(  route a -> b via 30, 40)");
    EXPECT_TRUE(u.result.diagnostics.empty());
}

TEST(InspectRelationship, ARoutedLineAmongOthersKeepsItsName)
{
    // Without its name, `route calls` could only say `customer -> shop.web`, which three lines
    // join.
    Model model = parse(kSource).model;
    auto cleared = editor::update_relationship_operation(
        model, *model.relationships.find("calls"), std::nullopt);
    ASSERT_FALSE(cleared.ok());
    EXPECT_EQ(cleared.error().message,
        "View \"main\" routes or connects this line, and other lines join its ends, so it keeps a "
        "name");
}

TEST(InspectRelationship, RenamesAndEditsInOneGo)
{
    Relationship r = relationship(kSource, "calls");
    r.label = "shops";
    r.kind = "async";
    RelationshipId renamed;
    auto u = inspect(r, "shopping", kSource, &renamed);
    EXPECT_EQ(renamed, "shopping");
    EXPECT_TRUE(u.minimal);
    EXPECT_EQ(line_of(u.source, "shopping ="),
        R"(  shopping = customer ->> shop.web "shops" prop "drawio.id" "7")");
    // The block that names the line follows its name.
    EXPECT_TRUE(test::contains(u.source, "style shopping { stroke \"#f00\" }")) << u.source;
    EXPECT_EQ(line_of(u.source, "via 30"), R"(  route shopping via 30, 40)");
}

TEST(InspectRelationship, RefusesBadOrTakenNamesAndSkipsNoChange)
{
    Model model = parse(kSource).model;
    Relationship r = *model.relationships.find("customer->shop.web");
    EXPECT_FALSE(editor::update_relationship_operation(model, r, "2fast").ok());
    EXPECT_FALSE(editor::update_relationship_operation(model, r, "has space").ok());
    EXPECT_FALSE(editor::update_relationship_operation(model, r, "calls").ok());
    auto same = editor::update_relationship_operation(model, r, std::nullopt);
    ASSERT_TRUE(same.ok());
    EXPECT_FALSE(same->has_value());
    Relationship named = *model.relationships.find("calls");
    same = editor::update_relationship_operation(model, named, "calls");
    ASSERT_TRUE(same.ok());
    EXPECT_FALSE(same->has_value());
}

TEST(InspectRelationship, SessionWritesTheRenameAsTextEdits)
{
    editor::Session session(kSource);
    Relationship r = *session.model().relationships.find("customer->shop.web");
    RelationshipId renamed;
    auto changed = session.update_relationship(r, "visits", &renamed);
    ASSERT_TRUE(changed.ok());
    ASSERT_TRUE(changed->has_value());
    EXPECT_EQ(renamed, "visits");
    EXPECT_TRUE(session.model().relationships.contains("visits"));
    // The edits turn the old text into the new one, for a text view to apply as one undo step.
    std::string undone = apply_edits(kSource, (*changed)->edits);
    EXPECT_EQ(undone, session.source());
}

} // namespace relationship_update_test
