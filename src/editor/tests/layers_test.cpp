// The layer commands: what each writes for the selected elements or for a tag, what a menu offers,
// and that none leaves a hint the layout cannot meet.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/editor/editor.hpp"
#include "helpers.hpp"

namespace layers_test {

using namespace dd;
using dd::editor::LayerChoice;
using dd::editor::LayerCommand;
using dd::editor::Session;
using Ids = std::vector<ElementId>;
using Tag = std::optional<std::string>;

namespace {

    const std::string kModel = R"(model {
  a = process
  b = process tag "db"
  c = process tag "db"
  d = process tag "db" tag "slow"
  box = container {
    in = process tag "db"
  }
  a -> b
  b -> c
  a -> d
}
)";

    /// A view of kModel with these lines.
    std::string with_lines(const std::string& lines, const std::string& layout = "layered")
    {
        return kModel + "view v {\n  include a b c d\n  layout " + layout + "\n" + lines + "}\n";
    }

    /// The hints written in the view, from the line after its layout to its end.
    std::string lines_of(const std::string& source)
    {
        const auto from = source.find('\n', source.find("\n  layout ") + 1) + 1;
        return source.substr(from, source.rfind("}\n") - from);
    }

    std::vector<LayoutHint> unmet(Session& session, std::string_view view = "v")
    {
        return test::ok(session.render(view)).geometry.ignored_hints;
    }

    /// The view's lines once the command is given; the same text when it changes nothing.
    std::string after(
        const std::string& lines, LayerCommand command, const Ids& ids, const Tag& tag = { })
    {
        Session session(with_lines(lines));
        EXPECT_TRUE(session.parsed().diagnostics.empty());
        EXPECT_TRUE(unmet(session).empty());
        test::ok(session.layer("v", command, ids, tag));
        EXPECT_TRUE(unmet(session).empty()) << session.source();
        return lines_of(session.source());
    }

    std::string problem(const std::string& source, LayerCommand command, const Ids& ids,
        const Tag& tag = { }, std::string_view view = "v")
    {
        Session session(source);
        const auto r = session.layer(view, command, ids, tag);
        EXPECT_EQ(session.source(), source);
        return r ? "" : r.error().message;
    }

} // namespace

TEST(Layers, PinsWhatIsSelectedFirstOrLast)
{
    EXPECT_EQ(after("", LayerCommand::First, { "c", "a" }), "  pin a c first\n");
    EXPECT_EQ(after("", LayerCommand::Last, { "b" }), "  pin b last\n");
    // Only what is not there yet is added, and the other end lets go.
    EXPECT_EQ(after("  pin a b first\n", LayerCommand::First, { "b", "d" }),
        "  pin a b first\n  pin d first\n");
    EXPECT_EQ(
        after("  pin a b first\n", LayerCommand::Last, { "b" }), "  pin a first\n  pin b last\n");
    // A place at a point is in no layer.
    EXPECT_EQ(after("  pin b at 400, 300\n", LayerCommand::Last, { "b" }), "  pin b last\n");
}

TEST(Layers, TakesBackWhatIsSaidAlready)
{
    EXPECT_EQ(after("  pin a b first\n", LayerCommand::First, { "b" }), "  pin a first\n");
    EXPECT_EQ(after("  pin b last\n", LayerCommand::Last, { "b" }), "");
    EXPECT_EQ(after("  align b c d\n", LayerCommand::Same, { "b", "c" }), "");
    EXPECT_EQ(after("  align b c d\n", LayerCommand::Same, { "b", "c", "d" }), "");
    EXPECT_EQ(after("  pin tag \"db\" last\n", LayerCommand::Last, { }, "db"), "");
    // A tag that picks only what the line names too.
    EXPECT_EQ(
        after("  pin tag \"slow\" d last\n", LayerCommand::Last, { }, "slow"), "  pin d last\n");
    // An element that a tag picks leaves by name.
    EXPECT_EQ(after("  pin tag \"db\" last\n", LayerCommand::Last, { "b" }), "  pin c d last\n");
}

TEST(Layers, PutsSeveralInOneLayer)
{
    EXPECT_EQ(after("", LayerCommand::Same, { "b", "c" }), "  align b c\n");
    // One line for all of them, instead of one for some.
    EXPECT_EQ(after("  align b c\n", LayerCommand::Same, { "b", "c", "d" }), "  align b c d\n");
    // Lined up along the flow is another thing, and cannot hold as well.
    EXPECT_EQ(after("  pin c below b\n", LayerCommand::Same, { "b", "c" }), "  align b c\n");
    // Both ends cannot be one layer; one end can.
    EXPECT_EQ(
        after("  pin a first\n  pin c last\n", LayerCommand::Same, { "a", "c" }), "  align a c\n");
    EXPECT_EQ(
        after("  pin c last\n", LayerCommand::Same, { "b", "c" }), "  pin c last\n  align b c\n");
}

TEST(Layers, SteersEveryElementWithATag)
{
    EXPECT_EQ(after("", LayerCommand::Last, { }, "db"), "  pin tag \"db\" last\n");
    EXPECT_EQ(after("  pin b first\n", LayerCommand::Last, { }, "db"), "  pin tag \"db\" last\n");
    EXPECT_EQ(after("  align b c\n", LayerCommand::Same, { }, "db"), "  align tag \"db\"\n");
    // A line that ties one of them to another shape goes, as it does for a name.
    EXPECT_EQ(after("  pin a below c\n", LayerCommand::Last, { }, "db"), "  pin tag \"db\" last\n");
    // The selected ones do not matter then.
    EXPECT_EQ(after("", LayerCommand::First, { "a" }, "db"), "  pin tag \"db\" first\n");
}

TEST(Layers, LetsTheLayoutPlaceWhatIsSelected)
{
    EXPECT_EQ(after("  pin b last\n  align b c d\n  order c b d\n  pin d right of b\n",
                  LayerCommand::Release, { "b" }),
        "  align c d\n  order c d\n  pin d right of b\n");
    EXPECT_EQ(after("  pin b at 10, 400\n  size b 200, 90\n", LayerCommand::Release, { "b" }),
        "  size b 200, 90\n");
    EXPECT_EQ(after("  pin b left of c\n", LayerCommand::Release, { "b" }), "");
    EXPECT_EQ(after("  pin tag \"db\" last\n", LayerCommand::Release, { "b" }), "  pin c d last\n");
    // Nothing places it.
    EXPECT_EQ(after("  pin tag \"db\" last\n", LayerCommand::Release, { "a" }),
        "  pin tag \"db\" last\n");
    // In a layout without layers too.
    Session grid(with_lines("  pin b at 500, 500\n", "grid"));
    EXPECT_TRUE(test::ok(grid.layer("v", LayerCommand::Release, { "b" })));
    EXPECT_EQ(lines_of(grid.source()), "");
}

TEST(Layers, SaysWhyItCannot)
{
    const std::string plain = with_lines("");
    EXPECT_EQ(problem(with_lines("", "grid"), LayerCommand::First, { "a" }),
        "Only the layered layout has layers, and this view's is grid");
    EXPECT_EQ(problem(with_lines("", "fixed"), LayerCommand::Release, { "a" }),
        "In a fixed layout each shape stays where it is put");
    EXPECT_EQ(problem(plain, LayerCommand::Same, { "a" }),
        "Select two or more shapes to put them in one layer");
    EXPECT_EQ(
        problem(plain, LayerCommand::Same, { }, "slow"), "Only one shape has the tag \"slow\"");
    // Neither what the view leaves out nor what does not exist.
    EXPECT_EQ(problem(plain, LayerCommand::First, { "box", "none" }),
        "Select a shape that the layout places");
    EXPECT_EQ(problem(plain, LayerCommand::First, { "a" }, { }, "w"), "View \"w\" not found");
    const std::string whole = kModel + "view v {\n  include *\n}\n";
    EXPECT_EQ(problem(whole, LayerCommand::Same, { "a", "box.in" }),
        "Shapes in different containers have no layer in common");
    EXPECT_EQ(
        problem(
            "model {\n  a = process\n  b = process\n  s = scenario {\n    a -> b \"x\"\n  }\n}\n"
            "view v of s {\n}\n",
            LayerCommand::First, { "a" }),
        "A sequence diagram has no layers");
}

TEST(Layers, OffersWhatTheSelectionCanTake)
{
    const Session session(with_lines("  pin tag \"db\" last\n  align b d\n"));
    std::vector<std::string> offered;
    const std::string names[] = { "first", "last", "same", "release" };
    for (const LayerChoice& c : session.layer_choices("v", { "b", "d" })) {
        offered.push_back(names[static_cast<int>(c.command)] + (c.tag ? " " + *c.tag : "")
            + (c.on ? " on" : "") + (c.problem.empty() ? "" : " no"));
    }
    EXPECT_EQ(offered,
        (std::vector<std::string> {
            "first", "last on", "same on", "release", "first db", "last db on", "same db" }));
    // Nothing places `a`, and one alone is in no layer with others.
    const auto alone = session.layer_choices("v", { "a" });
    ASSERT_EQ(alone.size(), 4U);
    EXPECT_FALSE(alone[2].problem.empty());
    EXPECT_FALSE(alone[3].problem.empty());
    EXPECT_TRUE(session.layer_choices("v", { }).empty());
    EXPECT_TRUE(session.layer_choices("w", { "a" }).empty());
}

TEST(Layers, TakesOutAnOlderLineThatReleasingLeavesUnmet)
{
    // Found by the test below: what is released held the others where `n3` could be first.
    Session session(R"(model {
  n1 = process
  n2 = process tag "t"
  n3 = process
  n4 = process tag "t"
  n6 = process
  n2 -> n3
  n3 -> n1
}
view v {
  include *
  pin n3 right of n1
  align n1 n2 n4
  pin tag "t" first
  pin n3 n6 first
}
)");
    ASSERT_TRUE(unmet(session).empty());
    EXPECT_TRUE(test::ok(session.layer("v", LayerCommand::Release, { "n2", "n4" })));
    EXPECT_TRUE(unmet(session).empty()) << session.source();
}

TEST(Layers, ReleasesFromALineThatWasUnmetAlready)
{
    // `b` cannot be below `a` and in its layer, with `d` or without.
    Session session(with_lines("  pin b below a\n  align a b d\n"));
    ASSERT_FALSE(unmet(session).empty());
    EXPECT_TRUE(test::ok(session.layer("v", LayerCommand::Release, { "d" })));
    EXPECT_EQ(lines_of(session.source()), "  pin b below a\n  align a b\n");
    EXPECT_FALSE(unmet(session).empty());
}

TEST(Layers, OffersNoEmptyTag)
{
    const Session session(
        "model {\n  a = process tag \"\" tag \"x\" tag \"x\"\n}\nview v {\n  include *\n}\n");
    const auto choices = session.layer_choices("v", { "a" });
    ASSERT_EQ(choices.size(), 7U);
    EXPECT_EQ(choices.back().tag, "x");
}

/// What the menu shows is worked out whenever the selection or the text changes: in time that grows
/// with the lines and the selection added, not multiplied.
TEST(Cost, LayerChoicesTakeLinearTime)
{
    auto seconds = [](int count) {
        std::string source = "model {\n";
        std::string lines;
        Ids all;
        for (int i = 0; i < count; ++i) {
            const std::string id = "e" + std::to_string(i);
            all.push_back(id);
            source += "  " + id + " = process tag \"t\" tag \"u\"\n";
            lines += "  pin " + id + (i % 2 ? " first\n" : " last\n");
        }
        const Model model = dsl::parse(source + "}\nview v {\n  include *\n" + lines + "}\n").model;
        const editor::ViewEdit edit(model, "v");
        return test::fastest_seconds([&] {
            EXPECT_EQ(edit.layer_choices(all).size(), 10U);
            EXPECT_TRUE(test::ok(edit.layer(LayerCommand::First, all)).has_value());
        });
    };
    const double small = seconds(1000), large = seconds(4000);
    EXPECT_LT(large, 9 * small + 0.01)
        << small << " s for 1000 shapes and lines, " << large << " s for 4000";
}

/// Gives random commands to random elements of random graphs and of the sample documents: a hint
/// that is met before is met after, or the command says that it cannot be and changes nothing.
TEST(Layers, LeaveNoHintUnmet)
{
    std::mt19937 rng(11);
    auto pick = [&](std::size_t n) { return static_cast<std::size_t>(rng() % n); };
    int made = 0, refused = 0;
    auto steer = [&](const std::string& source, int steps) {
        Session session(source);
        EXPECT_TRUE(session.parsed().diagnostics.empty()) << source;
        if (session.model().views.empty()) {
            return;
        }
        const std::string view = session.model().views.begin()->id;
        if (!session.render(view)) {
            return;
        }
        auto left = unmet(session, view);
        for (int step = 0; step < steps; ++step) {
            Ids ids;
            const Ids all = session.model().elements.keys();
            for (std::size_t n = 1 + pick(3); n > 0 && !all.empty(); --n) {
                ids.push_back(all[pick(all.size())]);
            }
            const Tag tag = pick(4) == 0 ? Tag("t") : Tag();
            const auto command = static_cast<LayerCommand>(pick(4));
            const std::string before = session.source();
            const auto r = session.layer(view, command, ids, tag);
            if (!r || !*r) {
                EXPECT_EQ(session.source(), before);
                refused += r ? 0 : 1;
                continue;
            }
            ++made;
            for (const LayoutHint& h : unmet(session, view)) {
                EXPECT_NE(std::ranges::find(left, h), left.end())
                    << "command " << static_cast<int>(command) << "\n"
                    << before << "\nbecame\n"
                    << session.source();
            }
            left = unmet(session, view);
            if (::testing::Test::HasFailure()) {
                return;
            }
        }
    };
    for (int graph = 0; graph < 25; ++graph) {
        std::string source = "model {\n  box = container {\n    p = process tag \"t\"\n"
                             "    q = process\n    r = process\n    p -> q\n    q -> r\n  }\n";
        constexpr int kCount = 7;
        for (int i = 0; i < kCount; ++i) {
            source += "  n" + std::to_string(i) + " = process" + (pick(3) == 0 ? " tag \"t\"" : "")
                + "\n";
        }
        for (int i = 0; i < 9; ++i) {
            source += "  n" + std::to_string(pick(kCount)) + " -> "
                + (pick(5) == 0 ? "box.q" : "n" + std::to_string(pick(kCount))) + "\n";
        }
        const std::string directions[] = { "down", "right", "up", "left" };
        std::string view = source + "}\nview v {\n  include *\n  layout layered direction "
            + directions[pick(4)] + "\n";
        // Older lines, those of them that can hold together.
        for (int line = 0; line < 6; ++line) {
            auto one = [&] { return " n" + std::to_string(pick(kCount)); };
            const std::string lines[] = { "  pin" + one() + " below" + one(),
                "  pin" + one() + " right of" + one(), "  align" + one() + one() + one(),
                "  order" + one() + one() + one(), "  pin" + one() + one() + " first",
                "  pin" + one() + " last", "  pin tag \"t\" first" };
            const std::string more = view + lines[pick(std::size(lines))] + "\n";
            Session tried(more + "}\n");
            if (tried.parsed().diagnostics.empty() && unmet(tried).empty()) {
                view = more;
            }
        }
        steer(view + "}\n", 12);
        if (::testing::Test::HasFailure()) {
            return;
        }
    }
    for (const auto& file : std::filesystem::directory_iterator(DIADRAW_CORPUS_DIR)) {
        if (file.path().extension() != ".draw" || file.file_size() > 8000) {
            continue;
        }
        std::ifstream in(file.path(), std::ios::binary);
        std::ostringstream text;
        text << in.rdbuf();
        SCOPED_TRACE(file.path().filename().string());
        steer(text.str(), 3);
    }
    EXPECT_GT(made, 100);
    EXPECT_LT(refused, made * 3);
}

} // namespace layers_test
