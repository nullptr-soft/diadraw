// Making a `group` block of a selection, dissolving one and changing its name: the text each
// writes, the model, the ids that follow, and the hints that no longer hold.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace groups_test {

using namespace dd;
using dd::editor::Selection;
using dd::editor::Session;

namespace {

    /// `source` after `op`: the text reads back as the model the operation makes, only its own
    /// lines are written, and the operation goes through JSON.
    dsl::SourceUpdate written(const std::string& source, const Operation& op)
    {
        const dsl::ParseResult parsed = dsl::parse(source);
        auto update = test::ok(dsl::update_source(source, op, &parsed));
        EXPECT_TRUE(update.minimal) << update.source;
        EXPECT_EQ(dsl::apply_edits(source, update.edits), update.source);
        const Model& read = update.result.model;
        EXPECT_EQ(read.elements.keys(), update.model.elements.keys()) << update.source;
        EXPECT_EQ(read.relationships.keys(), update.model.relationships.keys()) << update.source;
        EXPECT_EQ(read.groups.keys(), update.model.groups.keys()) << update.source;
        EXPECT_EQ(to_json(read).dump(), to_json(update.model).dump()) << update.source;

        const auto back = test::ok(operation_from_json(to_json(op)));
        EXPECT_EQ(back, op) << to_json(op).dump();

        return update;
    }

    /// `source` with these elements and groups in a new group `name`.
    std::string grouped(const std::string& source, std::vector<ElementId> elements,
        std::vector<GroupId> groups = { }, std::string_view name = "Backend",
        std::string* id = nullptr)
    {
        const Selection selection { std::move(elements), { }, std::move(groups) };
        auto change = test::ok(editor::group_operation(dsl::parse(source), selection, name));
        const auto update = written(source, change.operation);
        const Group* made = update.result.model.groups.find(change.id);
        EXPECT_TRUE(made && made->name == name) << change.id;
        if (id) {
            *id = change.id;
        }
        return update.source;
    }

    /// `source` with these groups dissolved.
    std::string ungrouped(const std::string& source, std::vector<GroupId> groups)
    {
        const Selection selection { { }, { }, std::move(groups) };
        return written(source, test::ok(editor::ungroup_operation(dsl::parse(source), selection)))
            .source;
    }

    /// `source` with group `id` named `name`.
    std::string renamed(const std::string& source, const GroupId& id, std::string_view name)
    {
        auto change = test::ok(editor::rename_group_operation(dsl::parse(source), id, name));
        if (!change) {
            return source;
        }
        const auto update = written(source, change->operation);
        EXPECT_TRUE(update.result.model.groups.contains(change->id)) << change->id;
        return update.source;
    }

    /// Why grouping `selection` is refused.
    std::string refused(const std::string& source, const Selection& selection)
    {
        const auto change = editor::group_operation(dsl::parse(source), selection, "G");
        return change ? "nothing" : change.error().message;
    }

    std::vector<std::string> group_ids(const std::string& source)
    {
        return dsl::parse(source).model.groups.keys();
    }

} // namespace

TEST(Group, WrapsNeighboursWhereTheyStand)
{
    EXPECT_EQ(grouped(R"(// The shop.
model {
  // What people see.
  web = container "Web"   // the site

  // What answers.
  api = container "API" {
    orders = component "Orders"
  }
  db = database "Orders" // PostgreSQL
  web -> api "asks"
}

view main {
  include *
}
)",
                  { "api", "web" }),
        R"(// The shop.
model {
  group "Backend" {
    // What people see.
    web = container "Web"   // the site

    // What answers.
    api = container "API" {
      orders = component "Orders"
    }
  }
  db = database "Orders" // PostgreSQL
  web -> api "asks"
}

view main {
  include *
}
)");
}

TEST(Group, BringsTheOthersToTheFirst)
{
    EXPECT_EQ(grouped(R"(model {
  user = person "User"

  // What answers.
  api = container "API" {
    orders = component "Orders"
    orders -> db "writes"
  }
  web = container "Web"
  web -> api

  // Where it stays.
  // Backed up at night.
  db = database "Orders" // PostgreSQL

  mail = system "Mail"
}
)",
                  { "db", "api" }),
        R"(model {
  user = person "User"

  group "Backend" {
    // What answers.
    api = container "API" {
      orders = component "Orders"
      orders -> db "writes"
    }
    // Where it stays.
    // Backed up at night.
    db = database "Orders" // PostgreSQL
  }
  web = container "Web"
  web -> api

  mail = system "Mail"
}
)");
}

TEST(Group, LeavesNoBlankLineBeforeTheBraceWhenTheLastGoes)
{
    EXPECT_EQ(grouped("model {\n  a = process\n  b = process\n\n  c = process\n}\n", { "a", "c" }),
        "model {\n  group \"Backend\" {\n    a = process\n    c = process\n  }\n"
        "  b = process\n}\n");
}

TEST(Group, FollowsTheLinesThatMoveWithTheirElements)
{
    // The line in `c` comes before the one in `b`: `x->y` is another line then.
    const std::string after = grouped(R"(model {
  x = process
  y = process
  a = process
  b = process {
    x -> y "from b"
  }
  c = process {
    x -> y "from c"
  }
}
)",
        { "a", "c" });
    EXPECT_EQ(after, R"(model {
  x = process
  y = process
  group "Backend" {
    a = process
    c = process {
      x -> y "from c"
    }
  }
  b = process {
    x -> y "from b"
  }
}
)");
    EXPECT_EQ(*dsl::parse(after).model.relationships.find("x->y")->label, "from c");
}

TEST(Group, TakesOneElement)
{
    EXPECT_EQ(grouped("model {\n  a = process\n}\n", { "a" }),
        "model {\n  group \"Backend\" {\n    a = process\n  }\n}\n");
}

TEST(Group, GoesInTheBodyOfTheElementsItHolds)
{
    std::string id;
    EXPECT_EQ(grouped(R"(model {
  shop = system {
    web = container
    api = container
  }
}
)",
                  { "shop.web", "shop.api" }, { }, "Backend", &id),
        R"(model {
  shop = system {
    group "Backend" {
      web = container
      api = container
    }
  }
}
)");
    EXPECT_EQ(id, "shop/Backend");
}

TEST(Group, TakesAGroupInWithTheElements)
{
    std::string id;
    const std::string source = R"(model {
  group "Data" {
    db = database
    queue = queue
  }
  a = process
  b = process
}
)";
    const std::string after = grouped(source, { "b", "db" }, { "Data" }, "Backend", &id);
    EXPECT_EQ(after, R"(model {
  group "Backend" {
    group "Data" {
      db = database
      queue = queue
    }
    b = process
  }
  a = process
}
)");
    EXPECT_EQ(id, "Backend");
    EXPECT_EQ(group_ids(after), (std::vector<std::string> { "Backend", "Backend/Data" }));
    // What is in a selected group goes with it, and so does what is in a selected element.
    EXPECT_EQ(grouped(source, { "db", "queue" }, { "Data" }), R"(model {
  group "Backend" {
    group "Data" {
      db = database
      queue = queue
    }
  }
  a = process
  b = process
}
)");
}

TEST(Group, GoesInTheGroupItsElementsAreIn)
{
    std::string id;
    const std::string after = grouped(R"(model {
  group "Backend" {
    a = process
    b = process
  }
}
)",
        { "a", "b" }, { }, "Data", &id);
    EXPECT_EQ(after, R"(model {
  group "Backend" {
    group "Data" {
      a = process
      b = process
    }
  }
}
)");
    EXPECT_EQ(id, "Backend/Data");
}

TEST(Group, NumbersAGroupOfTheSameName)
{
    std::string id;
    const std::string source = R"(model {
  a = process
  group "Backend" {
    b = process
    group "Data" {
      c = process
    }
  }
  d = process
}
)";
    // In front of the one there is, which becomes the second.
    std::string after = grouped(source, { "a" }, { }, "Backend", &id);
    EXPECT_EQ(id, "Backend");
    EXPECT_EQ(
        group_ids(after), (std::vector<std::string> { "Backend", "Backend#2", "Backend#2/Data" }));
    after = grouped(source, { "d" }, { }, "Backend", &id);
    EXPECT_EQ(id, "Backend#2");
    EXPECT_EQ(
        group_ids(after), (std::vector<std::string> { "Backend", "Backend/Data", "Backend#2" }));
}

TEST(Group, KeepsTheIndentationOfTheText)
{
    EXPECT_EQ(grouped("model {\n    a = process\n    b = process\n}\n", { "a", "b" }),
        "model {\n    group \"Backend\" {\n        a = process\n        b = process\n    }\n}\n");
    EXPECT_EQ(grouped("model {\n\ta = process\n\tb = process\n}\n", { "a" }),
        "model {\n\tgroup \"Backend\" {\n\t\ta = process\n\t}\n\tb = process\n}\n");
    // Not indented at all, and at another place than the others.
    EXPECT_EQ(grouped("model {\na = process\nb = process\n}\n", { "b" }),
        "model {\na = process\ngroup \"Backend\" {\n  b = process\n}\n}\n");
    EXPECT_EQ(grouped("model {\n  s = system {\n      a = process\n      c = process\n"
                      "      b = process {\n        d = process\n      }\n  }\n}\n",
                  { "s.a", "s.b" }),
        "model {\n  s = system {\n      group \"Backend\" {\n          a = process\n"
        "          b = process {\n            d = process\n          }\n      }\n"
        "      c = process\n  }\n}\n");
    // Tabs and then spaces: the new ones come after them.
    const std::string mixed = "model {\n\ts = system {\n\t  a = process \"A\" {\n"
                              "\t    c = process\n\t  }\n\t  b = process\n\t}\n}\n";
    const std::string after = grouped(mixed, { "s.a", "s.b" });
    EXPECT_EQ(after,
        "model {\n\ts = system {\n\t  group \"Backend\" {\n\t    a = process \"A\" {\n"
        "\t      c = process\n\t    }\n\t    b = process\n\t  }\n\t}\n}\n");
    EXPECT_EQ(ungrouped(after, { "s/Backend" }), mixed);
}

TEST(Group, TakesTheCommentsBesideWhatItHolds)
{
    EXPECT_EQ(grouped("model {\n  a = process /* About a. */\n  x = process\n"
                      "  b = process /* About b. */ // Both.\n  /* Lead. */ c = process {\n"
                      "    d = process\n  } // Tail.\n  y = process\n}\n",
                  { "a", "b", "c" }),
        "model {\n  group \"Backend\" {\n    a = process /* About a. */\n"
        "    b = process /* About b. */ // Both.\n    /* Lead. */ c = process {\n"
        "      d = process\n    } // Tail.\n  }\n  x = process\n  y = process\n}\n");
}

TEST(Group, LeavesNoBlankLineInATextWithCarriageReturns)
{
    const std::string after = grouped(
        "model {\r\n  a = process\r\n  x = process\r\n\r\n  b = process\r\n}\r\n", { "a", "b" });
    EXPECT_TRUE(after.ends_with("  x = process\r\n}\r\n")) << after;
}

TEST(Group, StaysOnTheLineOfABodyOnOneLine)
{
    EXPECT_EQ(grouped("model { a = process }\n", { "a" }),
        "model { group \"Backend\" { a = process } }\n");
    EXPECT_EQ(grouped("model {\n  s = system { a = process } // small\n}\n", { "s.a" }),
        "model {\n  s = system { group \"Backend\" { a = process } } // small\n}\n");
    EXPECT_EQ(grouped("model { a = process {\n  b = process\n} }\n", { "a" }),
        "model {\n  group \"Backend\" {\n    a = process {\n      b = process\n    }\n  } }\n");
}

TEST(Group, StandsUnderACommentThatIsBeforeIt)
{
    // Deeper than `b`, it would go on with it.
    EXPECT_EQ(grouped("model {\n  b = process\n  /* On two\n  lines. */ a = process {\n"
                      "    c = process\n  }\n}\n",
                  { "a" }),
        "model {\n  b = process\n  /* On two\n  lines. */\n  group \"Backend\" {\n"
        "    a = process {\n      c = process\n    }\n  }\n}\n");
}

TEST(Group, GathersFromAnotherModelBlock)
{
    EXPECT_EQ(grouped("model {\n  a = process\n}\n\nmodel { b = process }\n", { "a", "b" }),
        "model {\n  group \"Backend\" {\n    a = process\n    b = process\n  }\n}\n\nmodel { }\n");
}

TEST(Group, KeepsTheTextOfABlockString)
{
    const std::string source = R"(model {
  a = process
  x = process
  b = process description """
Not indented.
  - A list.
"""
}
)";
    const std::string after = grouped(source, { "a", "b" });
    EXPECT_EQ(dsl::parse(after).model.elements.find("b")->description,
        dsl::parse(source).model.elements.find("b")->description);
    EXPECT_EQ(ungrouped(grouped(source, { "b" }), { "Backend" }), source);
}

TEST(Group, SaysWhyItCannotBeMade)
{
    const std::string source = R"(model {
  shop = system "Shop" {
    web = container "Web"
  }
  mail = system "Mail"
  group "Data" {
    db = database "Orders"
  }
}
)";
    EXPECT_EQ(refused(source, { }), "Select one or more elements to group them");
    EXPECT_EQ(refused(source, { { "nobody" }, { } }), "Select one or more elements to group them");
    EXPECT_EQ(refused(source, { { "shop.web", "mail" }, { } }),
        "\"Web\" and \"Mail\" are not in the same container: a group holds elements of one");
    EXPECT_EQ(refused(source, { { "mail", "db" }, { } }),
        "\"Mail\" and \"Orders\" are not in the same group: ungroup them first, or select elements "
        "of one group");
    // A child of a selected element goes with it.
    EXPECT_EQ(refused(source, { { "shop", "shop.web" }, { } }), "nothing");
    for (const std::string_view name : { "", " \t" }) {
        const auto change = editor::group_operation(dsl::parse(source), { { "mail" }, { } }, name);
        ASSERT_FALSE(change);
        EXPECT_EQ(change.error().message, "A group needs a title");
    }
}

TEST(Group, StandsBesideGroupsWithAnyTitle)
{
    // A title may be a line break, or two.
    const std::string source = R"(model {
  b = process
  group "\n" {
    a = process
  }
  group "\n\n" {
    c = process
  }
}
)";
    EXPECT_EQ(
        group_ids(grouped(source, { "b" })), (std::vector<GroupId> { "Backend", "\n", "\n\n" }));
    EXPECT_EQ(
        group_ids(grouped(source, { "a" })), (std::vector<GroupId> { "\n", "\n/Backend", "\n\n" }));
    EXPECT_EQ(group_ids(grouped(source, { "b" }, { "\n", "\n\n" })),
        (std::vector<GroupId> { "Backend", "Backend/\n", "Backend/\n\n" }));
}

TEST(Ungroup, LeavesWhatIsInItWhereItStands)
{
    EXPECT_EQ(ungrouped(R"(model {
  // The services.
  group "Backend" {   // ours
    // What answers.
    api = container "API" {
      orders = component "Orders"
    }

    api -> db "writes"
    db = database "Orders"
  } // Backend
  user = person "User"
}
)",
                  { "Backend" }),
        R"(model {
  // The services.
  // ours
  // What answers.
  api = container "API" {
    orders = component "Orders"
  }

  api -> db "writes"
  db = database "Orders"
  // Backend
  user = person "User"
}
)");
}

TEST(Ungroup, PutsWhatIsInItInTheGroupRoundIt)
{
    const std::string source = R"(model {
  group "Backend" {
    a = process
    group "Data" {
      b = process
      group "Archive" {
        c = process
      }
    }
  }
  group "Data" {
    d = process
  }
}
)";
    const std::string inner = ungrouped(source, { "Backend/Data" });
    EXPECT_EQ(inner, R"(model {
  group "Backend" {
    a = process
    b = process
    group "Archive" {
      c = process
    }
  }
  group "Data" {
    d = process
  }
}
)");
    EXPECT_EQ(
        group_ids(inner), (std::vector<std::string> { "Backend", "Backend/Archive", "Data" }));
    // The inner one is the first `Data` of the model then.
    EXPECT_EQ(group_ids(ungrouped(source, { "Backend" })),
        (std::vector<std::string> { "Data", "Data/Archive", "Data#2" }));
}

TEST(Ungroup, DissolvesSeveralAtOnce)
{
    const std::string source = R"(model {
  group "A" {
    a = process
    group "A" {
      b = process
    }
  }
  group "A" {
    c = process
  }
  group "A" {
    d = process
  }
}
)";
    EXPECT_EQ(ungrouped(source, { "A", "A/A", "A#3" }), R"(model {
  a = process
  b = process
  group "A" {
    c = process
  }
  d = process
}
)");
    EXPECT_EQ(ungrouped(source, { "A", "A/A", "A#2", "A#3" }),
        "model {\n  a = process\n  b = process\n  c = process\n  d = process\n}\n");
}

TEST(Ungroup, DissolvesOneInAnElementOfAnother)
{
    // They are no groups in one another, and one block is in the other all the same.
    EXPECT_EQ(ungrouped(R"(model {
  group "A" {
    s = system {
      // Inside.
      group "B" {
        a = process
      }
    }
  }
  group "C" {
    b = process
  }
}
)",
                  { "A", "s/B", "C" }),
        R"(model {
  s = system {
    // Inside.
    a = process
  }
  b = process
}
)");
}

TEST(Ungroup, ReadsABlockHoweverItIsWritten)
{
    EXPECT_EQ(
        ungrouped("model { group \"G\" { a = process } }\n", { "G" }), "model { a = process }\n");
    EXPECT_EQ(ungrouped("model {\n  group \"G\" { }\n  a = process\n}\n", { "G" }),
        "model {\n  a = process\n}\n");
    EXPECT_EQ(ungrouped("model {\n  group \"G\" {\n  }\n  a = process\n}\n", { "G" }),
        "model {\n  a = process\n}\n");
    EXPECT_EQ(
        ungrouped(
            "model {\n  group \"G\" {\n\n    // Nothing yet.\n\n  }\n  a = process\n}\n", { "G" }),
        "model {\n  // Nothing yet.\n  a = process\n}\n");
    EXPECT_EQ(ungrouped("model {\n  group \"G\"\n  {\n    a = process\n  }\n}\n", { "G" }),
        "model {\n  a = process\n}\n");
    EXPECT_EQ(ungrouped("model {\n  group \"G\" {\n  a = process\n  }\n}\n", { "G" }),
        "model {\n  a = process\n}\n");
    EXPECT_EQ(ungrouped("model {\n  group \"G\" { a = process\n    b = process }\n}\n", { "G" }),
        "model {\n  a = process\n  b = process\n}\n");
    EXPECT_EQ(ungrouped("model { group \"G\" {\n  a = process\n  b = process\n} }\n", { "G" }),
        "model {\n  a = process\n  b = process\n}\n");
}

TEST(Ungroup, KeepsTheCommentsOfTheLinesThatGo)
{
    // Beside a block with nothing in it.
    EXPECT_EQ(ungrouped("model {\n  a = process\n  group \"G\" { } // Later.\n  c = process\n}\n",
                  { "G" }),
        "model {\n  a = process\n  // Later.\n  c = process\n}\n");
    EXPECT_EQ(ungrouped("model {\n  group \"G\" { } /* Later. */\n  c = process\n}\n", { "G" }),
        "model {\n  /* Later. */\n  c = process\n}\n");
    // Before the brace of one on one line: what is in it is no part of the comment.
    EXPECT_EQ(
        ungrouped("model {\n  group \"G\" // note\n  { a = process }\n  b = process\n}\n", { "G" }),
        "model {\n  // note\n  a = process\n  b = process\n}\n");
    EXPECT_EQ(ungrouped("model {\n  group \"G\" // note\n  { }\n  b = process\n}\n", { "G" }),
        "model {\n  // note\n  b = process\n}\n");
    EXPECT_EQ(ungrouped("model {\n  s = system { group \"G\" // note\n  { a = process } }\n}\n",
                  { "s/G" }),
        "model {\n  s = system { // note\n    a = process }\n}\n");
    EXPECT_EQ(ungrouped("model {\n  s = system { group \"G\" // note\n  { } }\n}\n", { "s/G" }),
        "model {\n  s = system { // note\n     }\n}\n");
    // A block comment after the last brace.
    EXPECT_EQ(ungrouped("model {\n  group \"G\" {\n    a = process\n  } /* end */\n}\n", { "G" }),
        "model {\n  a = process\n  /* end */\n}\n");
}

TEST(Ungroup, KeepsTheTextOfABlockString)
{
    // One line is too far to the left to go a step back: the string stays where it is.
    const std::string source = R"(model {
  group "G" {
    a = process description """
      One:
 - two
    """
    b = process description """
      Three.
    """
  }
}
)";
    EXPECT_EQ(ungrouped(source, { "G" }), R"(model {
  a = process description """
      One:
 - two
    """
  b = process description """
    Three.
  """
}
)");
}

TEST(Ungroup, KeepsTheTextOfABlockStringInTabsAndSpaces)
{
    // The string is what its lines have after the blanks of the least indented one.
    const std::string source = "model {\n\t  group \"G\" {\n\t  \ta = process description \"\"\"\n"
                               "\t  \t  One\n   two\n\t  \t\"\"\"\n\t  }\n}\n";
    const std::string after = ungrouped(source, { "G" });
    EXPECT_EQ(
        after, "model {\n\t  a = process description \"\"\"\n  \t  One\n  two\n  \t\"\"\"\n}\n");
    EXPECT_EQ(dsl::parse(after).model.elements.find("a")->description,
        dsl::parse(source).model.elements.find("a")->description);
    grouped(source, { "a" }); // reads back as it was
}

TEST(Ungroup, KeepsTheTextOfABlockStringThatStartsBesideItsQuotes)
{
    // Its first line has no blanks to leave out, so the string says those of the others.
    const std::string source = R"(model {
  a = process
  b = process description """One
      two
    three"""
}
)";
    const std::string after = grouped(source, { "b" });
    EXPECT_EQ(after, R"(model {
  a = process
  group "Backend" {
    b = process description """One
      two
    three"""
  }
}
)");
    EXPECT_EQ(ungrouped(after, { "Backend" }), source);
    // A string that starts on the line of a brace.
    EXPECT_EQ(ungrouped(R"(model {
  group "G" { a = process description """
      One
        two
    """
    b = process }
}
)",
                  { "G" }),
        R"(model {
  a = process description """
    One
      two
  """
  b = process
}
)");
}

TEST(Ungroup, CutsNoBlankInHalf)
{
    // A no-break space is one column in two bytes. It goes as a space does, but not from a string,
    // which would say something else.
    struct Case {
        std::string_view held;
        std::string_view freed;
    };
    for (const auto& [held, freed] : {
             Case { "    /* one\n \xC2\xA0  two */\n    a = process\n",
                 "  /* one\n  two */\n  a = process\n" },
             Case { "    /* one\n \xC2\xA0two */\n    a = process\n",
                 "  /* one\ntwo */\n  a = process\n" },
             Case { "    a = process\n   \xC2\xA0// beside\n", "  a = process\n  // beside\n" },
             Case { "    a = process description \"\"\"\n \xC2\xA0One\n    two\n    \"\"\"\n",
                 "  a = process description \"\"\"\n \xC2\xA0One\n    two\n    \"\"\"\n" },
         }) {
        const std::string source
            = "model {\n  group \"G\" {\n" + std::string(held) + "  }\n  b = process\n}\n";
        EXPECT_EQ(
            ungrouped(source, { "G" }), "model {\n" + std::string(freed) + "  b = process\n}\n");
    }
}

TEST(Ungroup, MovesNoStringAndNoStatementThatWouldReadOtherwise)
{
    // What a string says depends on the blanks its lines share, and a no-break space is none of
    // them: beside the quotes it is text, and alone on a line too.
    for (const std::string_view lines : {
             "\xC2\xA0\n      one\n      two\n    ",
             "\n      one\n    \xC2\xA0\n      two\n    ",
         }) {
        const std::string source
            = "model {\n  // c\n  group \"G\" {\n    b = process description \"\"\""
            + std::string(lines) + "\"\"\"\n  }\n  a = process\n}\n";
        const auto says = [](const std::string& text) {
            return dsl::parse(text).model.elements.find("b")->description;
        };
        const std::string after = ungrouped(source, { "G" });
        EXPECT_EQ(says(after), says(source)) << after;
        EXPECT_EQ(says(grouped(after, { "b" })), says(source));
    }
    // The last line of a comment goes with the statement on it.
    EXPECT_EQ(ungrouped("model {\n  // c\n  group \"G\" {\n    a = process\n    /* x\n y\n"
                        " \xC2\xA0  z */ b = process\n  }\n}\n",
                  { "G" }),
        "model {\n  // c\n  a = process\n  /* x\n y\n  z */ b = process\n}\n");
    // A string that ends on the line of the last brace, and starts on that of the first.
    EXPECT_EQ(
        ungrouped("model {\n  // c\n  group \"G\" { a = process description \"\"\"\n      one\n"
                  "    two\"\"\" }\n}\n",
            { "G" }),
        "model {\n  // c\n  a = process description \"\"\"\n      one\n    two\"\"\"\n}\n");
}

TEST(Ungroup, LeavesOneBlankLineWhereAnEmptyGroupWas)
{
    for (const std::string_view group : { "group \"G\" { }", "group \"G\" {\n  }" }) {
        EXPECT_EQ(ungrouped("model {\n  a = process\n\n  " + std::string(group)
                          + "\n\n  b = process\n}\n",
                      { "G" }),
            "model {\n  a = process\n\n  b = process\n}\n");
    }
}

TEST(Ungroup, NeedsAGroup)
{
    const auto op = editor::ungroup_operation(
        dsl::parse("model {\n  a = process\n}\n"), Selection { { "a" }, { } });
    ASSERT_FALSE(op);
    EXPECT_EQ(op.error().message, "Select a group to dissolve it");
}

TEST(RenameGroup, WritesTheLabelAlone)
{
    const std::string source = R"(model {
  group   "Backend" /* ours */ { // here
    a = process
    group "Data" {
      b = process
    }
  }
  group "Data" {
    c = process
  }
}
)";
    std::string expected = source;
    expected.replace(expected.find("\"Backend\""), 9, "\"The \\\"core\\\"\"");
    EXPECT_EQ(renamed(source, "Backend", "The \"core\""), expected);
    EXPECT_EQ(renamed(source, "Backend", "Backend"), source);
    // Its own id, those in it, and the number of another.
    EXPECT_EQ(group_ids(renamed(source, "Backend", "Data")),
        (std::vector<std::string> { "Data", "Data/Data", "Data#2" }));
    const auto empty = editor::rename_group_operation(dsl::parse(source), "Backend", "  ");
    ASSERT_FALSE(empty);
    EXPECT_EQ(empty.error().message, "A group needs a title");
    EXPECT_FALSE(editor::rename_group_operation(dsl::parse(source), "nobody", "G"));
}

TEST(GroupOperations, RefuseWhatTheyCannotDo)
{
    const Model model = dsl::parse(R"(model {
  group "A" {
    a = process
  }
  b = process
  a -> b
}
)")
                            .model;
    auto why = [&](const Operation& op) {
        const auto applied = apply_operation(model, op);
        return applied ? std::string("nothing") : applied.error().message;
    };
    auto group = [](GroupId id, std::vector<ElementId> elements) {
        return op::GroupElements { { std::move(id), "G", { }, { } }, std::move(elements), { }, { },
            { }, { } };
    };
    EXPECT_EQ(why(group("G", { "nobody" })), "Element \"nobody\" not found");
    EXPECT_EQ(why(group("G", { "b", "a" })), "Element \"a\" is not in the group the others are in");
    EXPECT_EQ(why(group("G", { "a" })),
        "Group \"G\" does not go where the elements and groups put in it are");
    EXPECT_EQ(why(group("A", { "b" })), "Group \"A\" already exists");
    EXPECT_EQ(why(group("", { "b" })), "A group needs an id");
    auto op = group("G", { "b" });
    op.nested = { "nobody" };
    EXPECT_EQ(why(op), "Group \"nobody\" not found");
    op = group("G", { "b" });
    op.group.parent = "nobody";
    EXPECT_EQ(why(op), "Parent group \"nobody\" not found");
    op = group("G", { "b" });
    op.order.elements = { "a" };
    EXPECT_EQ(why(op), "The order leaves out \"b\"");
    op.order.elements = { "a", "b", "a" };
    EXPECT_EQ(why(op), "Element \"a\" is in the order twice");
    op.order = { { }, { "x" }, { } };
    EXPECT_EQ(why(op), "Relationship \"x\" not found");
    op.order = { { }, { }, { "A" } };
    EXPECT_EQ(why(op), "The order leaves out \"G\"");
    op = group("G", { "b" });
    op.groups = { { "nobody", "x" } };
    EXPECT_EQ(why(op), "Group \"nobody\" not found");
    EXPECT_EQ(why(op::Ungroup { }), "There is no group to dissolve");
    EXPECT_EQ(why(op::Ungroup { { "A", "A" }, { }, { } }), "Group \"A\" is dissolved twice");
    EXPECT_EQ(why(op::Ungroup { { "A", "nobody" }, { }, { } }), "Group \"nobody\" not found");
    EXPECT_EQ(why(op::Ungroup { { "A" }, { }, { { "A", "x" } } }), "Group \"A\" not found");
    EXPECT_EQ(
        why(op::Ungroup { { "A" }, { { "a->b", "" } }, { } }), "Relationship \"a->b\" needs an id");
    EXPECT_EQ(why(op::RenameGroup { "nobody", "G", { } }), "Group \"nobody\" not found");
    EXPECT_EQ(
        why(op::RenameGroup { "A", "G", { { "A", "" } } }), "Group \"A\" cannot get an empty id");
}

TEST(GroupOperations, PutInAGroupWhatOneBlockCanHold)
{
    const std::string source = R"(model {
  shop = system {
    web = container
    group "S" {
      db = container
    }
  }
  a = process
  group "G" {
    b = process
    group "H" {
      c = process
    }
  }
}
)";
    const Model model = dsl::parse(source).model;
    auto why = [&](std::vector<ElementId> elements, std::vector<GroupId> nested) {
        const Operation op { op::GroupElements {
            { "N", "N", { }, { } }, std::move(elements), std::move(nested), { }, { }, { } } };
        const auto applied = apply_operation(model, op);
        return applied ? std::string("nothing") : applied.error().message;
    };
    EXPECT_EQ(why({ "a" }, { "G" }), "nothing");
    EXPECT_EQ(why({ "a", "a" }, { }), "Element \"a\" is put in the group twice");
    EXPECT_EQ(why({ }, { "G", "G" }), "Group \"G\" is put in the group twice");
    EXPECT_EQ(why({ "a", "shop.web" }, { }),
        "Element \"a\" is not in the element that \"shop.web\" is in");
    EXPECT_EQ(
        why({ "a" }, { "shop/S" }), "Element \"a\" is not in the element that \"shop.db\" is in");
    EXPECT_EQ(
        why({ }, { "shop/S", "G" }), "Element \"b\" is not in the element that \"shop.db\" is in");
}

TEST(GroupOperations, DissolveGroupsInOthersInOneStep)
{
    const std::string source = R"(model {
  group "A" {
    a = process
    group "B" {
      b = process
      group "C" {
        c = process
        group "D" {
          d = process
        }
      }
    }
  }
}
)";
    const Operation op { op::Ungroup { { "A/B/C", "A/B" }, { }, { { "A/B/C/D", "A/D" } } } };
    const Model model = test::ok(apply_operation(dsl::parse(source).model, op));
    EXPECT_EQ(model.groups.keys(), (std::vector<GroupId> { "A", "A/D" }));
    EXPECT_EQ(model.groups.find("A/D")->parent, "A");
    for (const auto& [element, group] : std::vector<std::pair<ElementId, GroupId>> {
             { "a", "A" }, { "b", "A" }, { "c", "A" }, { "d", "A/D" } }) {
        EXPECT_EQ(model.elements.find(element)->group, group) << element;
    }
    // Their lines are in one another: the text is written anew.
    const auto update = test::ok(dsl::update_source(source, op));
    EXPECT_FALSE(update.minimal);
    EXPECT_EQ(to_json(update.result.model).dump(), to_json(model).dump());
}

TEST(GroupOperations, StandBesideAnError)
{
    const std::string source = R"(model {
  group "G" {
    a = process
    a -> nobody
  }
  b = process {
    b -> nobody
  }
  c = process
}
)";
    const dsl::ParseResult parsed = dsl::parse(source);
    const auto change = test::ok(editor::group_operation(parsed, { { "b", "c" }, { } }, "H"));
    EXPECT_EQ(test::ok(dsl::update_source(source, change.operation, &parsed)).source, R"(model {
  group "G" {
    a = process
    a -> nobody
  }
  group "H" {
    b = process {
      b -> nobody
    }
    c = process
  }
}
)");
    const auto gone = test::ok(editor::ungroup_operation(parsed, { { }, { }, { "G" } }));
    EXPECT_EQ(test::ok(dsl::update_source(source, gone, &parsed)).source, R"(model {
  a = process
  a -> nobody
  b = process {
    b -> nobody
  }
  c = process
}
)");
    const auto named = test::ok(editor::rename_group_operation(parsed, "G", "H"));
    EXPECT_TRUE(dsl::update_source(source, named->operation, &parsed));
}

TEST(Ungroup, DissolvesGroupsSideBySideAtOnce)
{
    // As it does one after another: the ids go along, a block in another waits for that one.
    const std::string source = R"(model {
  group "A" { // one
    a = process
    group "B" {
      b = process
      group "A" {
        c = process
      }
    }
  }
  group "A" {
    d = process
    // About e.
    e = process
  } // two
  s = system {
    group "A" { f = process }
    group "A" {
      g = process
    }
  }
  /* three */ group "A" /* four */ {
    h = process }
  group "A" {
  }
  a -> h
}
)";
    const std::vector<GroupId> groups = group_ids(source);
    ASSERT_EQ(groups,
        (std::vector<GroupId> { "A", "A/B", "A/B/A", "A#2", "s/A", "s/A#2", "A#3", "A#4" }));
    std::string one_by_one = source;
    while (!group_ids(one_by_one).empty()) {
        one_by_one = ungrouped(one_by_one, { group_ids(one_by_one).front() });
    }
    EXPECT_EQ(ungrouped(source, groups), one_by_one);
    EXPECT_EQ(one_by_one, R"(model {
  // one
  a = process
  b = process
  c = process
  d = process
  // About e.
  e = process
  // two
  s = system {
    f = process
    g = process
  }
  /* three */
  /* four */
  h = process
  a -> h
}
)");
    // Only some of them.
    EXPECT_EQ(group_ids(ungrouped(source, { "A/B", "A#2", "s/A", "A#4" })),
        (std::vector<GroupId> { "A", "A/A", "s/A", "A#2" }));
}

namespace {

    /// A session, and what each of its changes started from.
    struct Watched {
        Session session;
        std::vector<std::string> before;
        explicit Watched(const std::string& source)
            : session(source)
        {
            session.set_listener(
                [this](const editor::SessionEvent& e) { before.emplace_back(e.before); });
        }
    };

    Selection elements(std::vector<ElementId> ids) { return { std::move(ids), { }, { } }; }
    Selection groups(std::vector<GroupId> ids) { return { { }, { }, std::move(ids) }; }

    const Box& drawn(const editor::ViewRender& rendered, std::string_view id)
    {
        const Box* box = rendered.geometry.nodes.find(id);
        EXPECT_TRUE(box) << id << " is not drawn";
        static const Box none;
        return box ? *box : none;
    }

} // namespace

TEST(GroupSession, EachIsOneChangeOfTheText)
{
    const std::string source = R"(model {
  a = process
  b = process
  a -> b
}

view v {
  include *
}
)";
    Watched w(source);
    test::ok(w.session.render("v"));
    const auto made = test::ok(w.session.group("v", elements({ "a", "b" }), "G"));
    EXPECT_EQ(made.id, "G");
    const std::string grouped_text = w.session.source();
    EXPECT_NE(grouped_text.find("group \"G\" {\n    a = process\n"), std::string::npos);
    const auto drawn_groups = test::ok(w.session.render("v"));
    EXPECT_TRUE(drawn_groups.geometry.nodes.contains(group_node_id("G")));

    const auto titled = test::ok(w.session.rename_group("G", "Data stores"));
    ASSERT_TRUE(titled);
    EXPECT_EQ(titled->id, "Data stores");
    EXPECT_FALSE(test::ok(w.session.rename_group("Data stores", "Data stores")));
    const std::string titled_text = w.session.source();

    test::ok(w.session.ungroup(groups({ "Data stores" })));
    EXPECT_EQ(w.session.source(), source);
    EXPECT_EQ(w.before, (std::vector { source, grouped_text, titled_text }));
}

TEST(GroupSession, KeepsTheBoxesOfAFixedViewWhereTheyAre)
{
    Session session(R"(model {
  a = process
  b = process
  s = system {
    c = process
    d = process
  }
}

view v {
  include *
  layout fixed
  pin a at 40, 60
  pin b at 40, 260
  pin s at 300, 40 size 400, 200
  pin s.c at 30, 50
  pin s.d at 200, 50
}
)");
    const auto before = test::ok(session.render("v"));
    test::ok(session.group("v", elements({ "a", "b" }), "G"));
    test::ok(session.group("v", elements({ "s.c" }), "H"));
    const auto after = test::ok(session.render("v"));
    EXPECT_TRUE(after.geometry.ignored_hints.empty());
    for (const char* id : { "a", "b", "s", "s.c", "s.d" }) {
        EXPECT_EQ(drawn(after, id), drawn(before, id)) << id;
    }
    test::ok(session.ungroup(groups({ "G", "s/H" })));
    const auto last = test::ok(session.render("v"));
    for (const char* id : { "a", "b", "s", "s.c", "s.d" }) {
        EXPECT_EQ(drawn(last, id), drawn(before, id)) << id;
    }
}

TEST(GroupSession, TakesAHintThatTheFrameLeavesNoRoomFor)
{
    // `c` is on a line with `b` and with `e`, which the frame puts in different rows.
    const std::string automatic = R"(model {
  a = process
  b = process
  c = process
  d = process
  e = process
  s = process
  e -> b
  a -> s
  s -> a
  e -> d
  b -> c
}

view v {
  include *
  align b c
  align e c
  pin s left of c
}
)";
    // `c` is beside `b`, which would be in the frame round the others.
    const std::string fixed = R"(model {
  a = process
  b = process
  c = process
  d = process
  e = process
  s = system {
    p = container
    q = container
    t = container
    p -> q
  }
  c -> s.p
  c -> b
  s.p -> b
  c -> a
}

view v {
  include *
  layout fixed
  pin c right of b
  align a d
}
)";
    struct Case {
        std::string source;
        std::vector<ElementId> grouped;
        std::string_view hint;
    };
    for (const auto& [source, ids, hint] : std::vector<Case> {
             { automatic, { "a", "b", "d", "e", "s" }, "align b c" },
             // A pin at an end that still holds stays.
             { std::string(automatic).insert(automatic.rfind('}'), "  pin b first\n"),
                 { "a", "b", "d", "e", "s" }, "align b c" },
             { fixed, { "a", "c", "e", "s" }, "pin c right of b" },
         }) {
        Watched w(source);
        ASSERT_TRUE(test::ok(w.session.render("v")).geometry.ignored_hints.empty()) << source;
        test::ok(w.session.group("v", elements(ids), "G"));
        const auto after = test::ok(w.session.render("v"));
        EXPECT_TRUE(after.geometry.ignored_hints.empty()) << w.session.source();
        EXPECT_EQ(w.session.source().find(hint), std::string::npos) << w.session.source();
        // The others stay, and one undo brings back both.
        EXPECT_EQ(w.session.parsed().model.views.find("v")->hints.size(),
            dsl::parse(source).model.views.find("v")->hints.size() - 1)
            << w.session.source();
        EXPECT_EQ(w.before, std::vector { source });
    }
}

TEST(GroupSession, KeepsAPinAtAnEndBesideABoxAtAPoint)
{
    // `c` is in the frame above `b`, but a box at a point is in no layer: `b` is still first.
    const std::string source = "model {\n  a = process\n  b = process\n  c = process\n  a -> c\n}\n"
                               "view v {\n  include *\n  pin b first\n  pin c at 0, 0\n}\n";
    Watched w(source);
    ASSERT_TRUE(test::ok(w.session.render("v")).geometry.ignored_hints.empty());
    test::ok(w.session.group("v", elements({ "b", "c" }), "G"));
    EXPECT_TRUE(test::ok(w.session.render("v")).geometry.ignored_hints.empty());
    EXPECT_NE(w.session.source().find("  pin b first\n  pin c at 0, 0\n"), std::string::npos)
        << w.session.source();
    EXPECT_EQ(w.before, std::vector { source });
}

TEST(GroupSession, TheLayoutStartsFromWhereEverythingWas)
{
    // The numbers of the groups change, and the last layout knows each by the new one.
    Session session(R"(model {
  group "G" {
    a = process
  }
  group "G" {
    b = process
  }
  c = process
  a -> b
  b -> c
}

view v {
  include *
}
)");
    const auto before = test::ok(session.render("v"));
    test::ok(session.ungroup(groups({ "G" })));
    const auto after = test::ok(session.render("v"));
    EXPECT_TRUE(after.geometry.nodes.contains(group_node_id("G")));
    EXPECT_FALSE(after.geometry.nodes.contains(group_node_id("G#2")));
    EXPECT_EQ(drawn(after, group_node_id("G")).width, drawn(before, group_node_id("G#2")).width);
}

TEST(GroupSession, SaysWhatCannotBeGrouped)
{
    Session session(R"(model {
  api = container "API" {
    http = port
  }
  orders = container "Orders" {
    db = database
  }
}

view v {
  include **
}
)");
    test::ok(session.render("v"));
    const std::string source = session.source();
    auto why = [&](const Selection& selection) {
        const auto r = session.group("v", selection, "G");
        return r ? std::string("nothing") : r.error().message;
    };
    EXPECT_EQ(
        why(elements({ "api.http" })), "A port stays on its element: select the element instead");
    EXPECT_EQ(why({ }), "Select one or more elements to group them");
    // What is inside another that is selected goes along with it.
    EXPECT_EQ(why(elements({ "api", "api.http", "orders", "orders.db" })), "nothing");
    EXPECT_NE(session.source(), source);
    EXPECT_FALSE(session.ungroup(elements({ "api" })));
    EXPECT_FALSE(session.rename_group("nobody", "H"));
    EXPECT_FALSE(session.rename_group("G", " "));
}

TEST(GroupSession, LeavesAloneATextWithAnErrorInTheWay)
{
    // The block is cut short.
    const std::string source = "model {\n  group \"G\" {\n    a = process\n";
    Session session(source);
    const auto r = session.ungroup(groups({ "G" }));
    ASSERT_FALSE(r);
    EXPECT_TRUE(test::contains(r.error().message, "while line 4 has an error"))
        << r.error().message;
    EXPECT_EQ(session.source(), source);
}

// The groups that stay are numbered once, however many go, and not again for each of those.
TEST(Cost, UngroupingManyGroupsOfOneTitleTakesLinearTime)
{
    auto document = [](int n) {
        std::string s = "model {\n";
        for (int i = 0; i < n; ++i) {
            s += "  group \"A\" {\n    e" + std::to_string(i) + " = process\n  }\n";
        }
        return s + "}\n";
    };
    auto seconds = [&](int n) {
        const std::string source = document(n);
        const dsl::ParseResult parsed = dsl::parse(source);
        std::vector<GroupId> first_half = parsed.model.groups.keys();
        first_half.resize(first_half.size() / 2);
        const Selection selection = groups(std::move(first_half));
        return test::fastest_seconds([&] {
            const auto op = test::ok(editor::ungroup_operation(parsed, selection));
            const auto update = test::ok(dsl::update_source(source, op, &parsed));
            EXPECT_EQ(update.result.model.groups.size(), static_cast<std::size_t>(n - n / 2));
        });
    };
    const double small = seconds(200), large = seconds(800);
    EXPECT_LT(large, 9 * small + 0.01) << small << " s for 200, " << large << " s for 800";
}

// Each word of a line that moves is looked at once, without the rest of the line.
TEST(Cost, MovingOneLongLineTakesLinearTime)
{
    auto seconds = [](int n) {
        std::string source = "model {\n  group \"G\" {\n    a = process";
        for (int i = 0; i < n; ++i) {
            source += " tag \"t" + std::to_string(i) + "\"";
        }
        source += "\n  }\n}\n";
        const dsl::ParseResult parsed = dsl::parse(source);
        const auto op = test::ok(editor::ungroup_operation(parsed, groups({ "G" })));
        return test::fastest_seconds(
            [&] { EXPECT_TRUE(test::ok(dsl::update_source(source, op, &parsed)).minimal); });
    };
    const double small = seconds(4000), large = seconds(16000);
    EXPECT_LT(large, 9 * small + 0.01) << small << " s for 4000 tags, " << large << " s for 16000";
}

/// Groups and dissolves random siblings of the sample documents: each edit is written in place and
/// reads back as the model it makes, and dissolving the group of neighbours gives the text back.
TEST(GroupOperations, WriteTheSampleDocumentsInPlace)
{
    std::mt19937 rng(7);
    int documents = 0;
    for (const auto& file : std::filesystem::directory_iterator(DIADRAW_CORPUS_DIR)) {
        if (file.path().extension() != ".draw") {
            continue;
        }
        std::ifstream in(file.path(), std::ios::binary);
        std::ostringstream text;
        text << in.rdbuf();
        const std::string source = text.str();
        SCOPED_TRACE(file.path().filename().string());
        ++documents;
        const Model model = dsl::parse(source).model;
        if (model.elements.empty()) {
            continue;
        }
        const std::vector<ElementId> all = model.elements.keys();
        const Element& first = *model.elements.find(all[rng() % all.size()]);
        std::vector<ElementId> siblings;
        for (const Element& e : model.elements) {
            if (e.parent == first.parent && e.group == first.group) {
                siblings.push_back(e.id);
            }
        }
        std::vector<ElementId> some { first.id };
        for (const ElementId& id : siblings) {
            if (rng() % 3 == 0) {
                some.push_back(id);
            }
        }
        std::string id;
        const std::string scattered = grouped(source, some, { }, "Some", &id);
        ungrouped(scattered, { id });
        const std::string alone = grouped(source, { first.id }, { }, "One", &id);
        EXPECT_EQ(ungrouped(alone, { id }), source);
        const std::vector<GroupId> groups = model.groups.keys();
        if (!groups.empty()) {
            ungrouped(source, groups);
            renamed(source, groups[rng() % groups.size()], groups.front());
        }
    }
    EXPECT_GT(documents, 10);
}

} // namespace groups_test
