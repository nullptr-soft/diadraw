// Completion in a text view, as complete::Completer drives it (the web app's completion controller
// goes through it in the WebAssembly module): when the list opens and closes as the person types,
// the keys it takes, and the edit an accepted item makes.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/complete/complete.hpp"
#include "diadraw/complete/completer.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/library/library.hpp"

namespace completer_test {

using namespace dd;
using complete::Completer;

namespace {

    const std::string kSource = R"(model {
  shop = system "Shop" {
    web = container "Web app"
    api = container "API"
  }
  user = person
}
)";

    /// The built-in libraries `parsed` uses, as completion reads them, with every built-in one a
    /// `import` can name.
    complete::Libraries libraries_of(const dsl::ParseResult& parsed)
    {
        return complete::Libraries(
            library::resolve_uses(parsed.model.libraries.value_or(std::vector<LibraryUse> { }),
                { library::builtin_source() })
                .set,
            complete::builtin_available());
    }

    /// A text view: its text and caret, the parse of the text it opened with (as an editor parses
    /// only after a pause in typing), and the completer it tells about each change.
    struct View {
        std::string text;
        std::size_t caret = 0;
        std::string parsed_text;
        dsl::ParseResult parsed;
        complete::Libraries libraries;
        Completer completer { [this](std::string_view t, std::size_t at) {
            return complete::complete(t, at, parsed, parsed_text, &libraries);
        } };
        std::pair<std::size_t, std::size_t> selection;

        View(std::string source, std::size_t at)
            : text(source)
            , caret(at)
            , parsed_text(std::move(source))
            , parsed(dsl::parse(parsed_text))
            , libraries(libraries_of(parsed))
        {
        }
        View(const View&) = delete;
        View& operator=(const View&) = delete;

        /// Types `s` one character at a time; returns whether the list is open after it.
        bool type(std::string_view s)
        {
            bool open = completer.is_open();
            for (char c : s) {
                text.insert(caret, 1, c);
                ++caret;
                open = completer.text_changed(text, std::string_view(&c, 1), caret);
            }
            return open;
        }
        bool backspace()
        {
            text.erase(--caret, 1);
            return completer.text_changed(text, "", caret);
        }
        /// Enter: applies the selected item as the text view would.
        bool enter()
        {
            auto edit = completer.accept();
            if (!edit) {
                return false;
            }
            text = dsl::apply_edits(text, { edit->edit });
            caret = edit->select_to;
            selection = { edit->select_from, edit->select_to };
            return true;
        }
        std::vector<std::string> labels() const
        {
            std::vector<std::string> out;
            for (const auto& item : completer.items()) {
                out.push_back(item.label);
            }
            return out;
        }
        std::string selected() const { return completer.items().at(completer.selected()).label; }
    };

    bool has(const std::vector<std::string>& labels, std::string_view label)
    {
        return std::ranges::find(labels, label) != labels.end();
    }

    std::size_t end_of_model(const std::string& text) { return text.rfind('}'); }

} // namespace

TEST(Completer, OpensAfterACharacterThatStartsAPartOfAStatement)
{
    View v(kSource, end_of_model(kSource));
    EXPECT_FALSE(v.completer.is_open());
    EXPECT_TRUE(v.type("  bot = ")); // the space after `=` opens it: the kinds
    EXPECT_TRUE(has(v.labels(), "container"));
    // Typing on filters it, best first.
    EXPECT_TRUE(v.type("conta"));
    EXPECT_EQ(v.selected(), "container");
}

TEST(Completer, StaysClosedAtAStringsClosingQuote)
{
    View v(kSource, end_of_model(kSource));
    // Enter after the label ends the line: no list is open to take it.
    EXPECT_FALSE(v.type("  bot = container \"Bot\""));
    EXPECT_FALSE(v.enter());
    EXPECT_TRUE(v.type(" ")); // the clauses, after a space
    EXPECT_TRUE(has(v.labels(), "description"));
}

TEST(Completer, OpensAtTheFirstLetterOfAWordOnly)
{
    View v(kSource, end_of_model(kSource));
    EXPECT_TRUE(v.type("  u")); // a statement can start with `user`
    EXPECT_TRUE(has(v.labels(), "user"));
    v.completer.close(); // Esc
    EXPECT_FALSE(v.type("s")); // not the first letter: it stays closed
    EXPECT_FALSE(v.completer.is_open());
}

TEST(Completer, ClosesWhenTheCaretLeavesTheWordOrNothingFits)
{
    View v(kSource, end_of_model(kSource));
    EXPECT_TRUE(v.type("  user -> s"));
    EXPECT_TRUE(has(v.labels(), "shop"));
    EXPECT_TRUE(v.backspace()); // back to the word's start: still open
    EXPECT_FALSE(v.backspace()); // past it: closed
    EXPECT_TRUE(v.type(" s"));
    v.completer.caret_moved(v.caret - 3); // a click before the word
    EXPECT_FALSE(v.completer.is_open());
    EXPECT_FALSE(v.type("h")); // closed, and `h` is no first letter: it stays closed
    // Nothing fits: closed.
    View w(kSource, end_of_model(kSource));
    EXPECT_TRUE(w.type("  user -> s"));
    EXPECT_FALSE(w.type("zzz"));
    // A line break and a paste close it.
    View x(kSource, end_of_model(kSource));
    EXPECT_TRUE(x.type("  user -> s"));
    EXPECT_FALSE(x.type("\n"));
}

TEST(Completer, OpensAnotherListAtADot)
{
    View v(kSource, end_of_model(kSource));
    EXPECT_TRUE(v.type("  user -> shop"));
    EXPECT_TRUE(v.type("."));
    EXPECT_EQ(v.labels(), (std::vector<std::string> { "shop.web", "shop.api" }));
}

TEST(Completer, MovesTheSelectionWithTheKeys)
{
    View v(kSource, end_of_model(kSource));
    EXPECT_TRUE(v.type("  user -> shop."));
    ASSERT_EQ(v.labels().size(), 2u);
    EXPECT_TRUE(v.completer.key(Completer::Key::Down));
    EXPECT_EQ(v.selected(), "shop.api");
    EXPECT_TRUE(v.completer.key(Completer::Key::Down)); // round to the first
    EXPECT_EQ(v.selected(), "shop.web");
    EXPECT_TRUE(v.completer.key(Completer::Key::Up));
    EXPECT_EQ(v.selected(), "shop.api");
    EXPECT_TRUE(v.completer.key(Completer::Key::PageUp));
    EXPECT_EQ(v.selected(), "shop.web");
    EXPECT_TRUE(v.completer.key(Completer::Key::PageDown));
    EXPECT_EQ(v.selected(), "shop.api");
    EXPECT_TRUE(v.completer.key(Completer::Key::Close));
    EXPECT_FALSE(v.completer.is_open());
    // A closed list takes no key: the text view moves its caret.
    EXPECT_FALSE(v.completer.key(Completer::Key::Down));
    EXPECT_FALSE(v.completer.accept());
}

TEST(Completer, AcceptingReplacesTheWholeWord)
{
    std::string source = kSource;
    source.insert(end_of_model(source), "  user -> shop.wxyz\n");
    // The caret after `shop.w`: the item replaces the word to its end.
    View v(source, source.find("wxyz") + 1);
    ASSERT_TRUE(v.completer.invoke(v.text, v.caret));
    EXPECT_EQ(v.labels(), (std::vector<std::string> { "shop.web" }));
    ASSERT_TRUE(v.enter());
    EXPECT_NE(v.text.find("  user -> shop.web\n"), std::string::npos);
    EXPECT_EQ(v.caret, v.text.find("shop.web\n") + 8);
    EXPECT_FALSE(v.completer.is_open());
}

TEST(Completer, WorksOnTextNotParsedYet)
{
    // An editor parses after a pause; completion reads the text view's text.
    View v(kSource, end_of_model(kSource));
    EXPECT_FALSE(v.type("  cart = container\n")); // the line break closes the list
    EXPECT_TRUE(v.type("  user -> c"));
    EXPECT_TRUE(has(v.labels(), "cart"));
}

TEST(Completer, CompletesALibraryWithItsAlias)
{
    View v("", 0);
    EXPECT_TRUE(v.type("import \""));
    EXPECT_TRUE(v.type("flow"));
    ASSERT_EQ(v.selected(), "flowchart");
    ASSERT_TRUE(v.enter());
    EXPECT_EQ(v.text.substr(0, v.text.find('\n')), "import \"flowchart\" as fc");
}

TEST(Completer, AcceptsASnippetWithItsFirstFieldSelected)
{
    const std::string source = "import \"c4\"\nmodel {\n\n}\n";
    View v(source, source.find("\n\n") + 1);
    EXPECT_TRUE(v.type("  c4:conta"));
    ASSERT_EQ(v.selected(), "c4:containers");
    ASSERT_TRUE(v.enter());
    // Written with the word's indentation, and its first field, the system's name, selected.
    EXPECT_NE(v.text.find("  app = system \"Application\" {\n    web = "), std::string::npos)
        << v.text;
    EXPECT_EQ(v.text.substr(v.selection.first, v.selection.second - v.selection.first), "app");
    EXPECT_FALSE(v.completer.is_open());
}

TEST(Completer, AcceptsAClickedItem)
{
    View v(kSource, end_of_model(kSource));
    ASSERT_TRUE(v.type("  user -> "));
    const auto labels = v.labels();
    const auto api = std::ranges::find(labels, "shop.api");
    ASSERT_NE(api, labels.end());
    const auto accepted = v.completer.accept(static_cast<std::size_t>(api - labels.begin()));
    ASSERT_TRUE(accepted);
    EXPECT_EQ(accepted->edit.insert, "shop.api");
    EXPECT_EQ(accepted->select_from, accepted->select_to);
    EXPECT_FALSE(v.completer.accept(0)) << "the list closed";
}

TEST(Completer, IgnoresAnItemPastTheList)
{
    View v(kSource, end_of_model(kSource));
    ASSERT_TRUE(v.type("  user -> "));
    EXPECT_FALSE(v.completer.accept(v.labels().size()));
    EXPECT_FALSE(v.completer.accept(static_cast<std::size_t>(-1)));
    EXPECT_TRUE(v.completer.is_open());
}

TEST(Completer, SaysWhichKeysItReadsTheTextFor)
{
    Completer closed { [](std::string_view, std::size_t) { return complete::Result { }; } };
    EXPECT_TRUE(closed.wants(":", 'a'));
    EXPECT_TRUE(closed.wants(" ", 'a'));
    EXPECT_TRUE(closed.wants("w", ' '));
    EXPECT_TRUE(closed.wants("w", '\0'));
    EXPECT_FALSE(closed.wants("e", 'w')) << "within a word";
    EXPECT_FALSE(closed.wants("ab", ' ')) << "a paste";
    EXPECT_FALSE(closed.wants("\n", 'a'));
    View v(kSource, end_of_model(kSource));
    ASSERT_TRUE(v.type("  user -> "));
    EXPECT_TRUE(v.completer.wants("e", 'w')) << "an open list filters";
}

TEST(Completer, SplitsALabelAtWhatTheWordMatched)
{
    complete::Item item;
    item.label = "container";
    item.matched
        = { { 0, 3 }, { 5, 6 }, { 4, 99 } }; // the last overlaps the one before and runs past
    const auto runs = complete::label_runs(item);
    std::vector<std::pair<std::string, bool>> out;
    for (const auto& r : runs) {
        out.emplace_back(std::string(r.text), r.matched);
    }
    EXPECT_EQ(out,
        (std::vector<std::pair<std::string, bool>> {
            { "con", true }, { "ta", false }, { "i", true }, { "ner", false } }));
}

} // namespace completer_test
