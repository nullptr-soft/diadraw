// Completion in the native apps' text views, as complete::Completer drives it over a Document: when
// the list opens and closes as the person types, the keys it takes, and the edit an accepted item
// makes.

#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include "diadraw/complete/complete.hpp"
#include "diadraw/complete/completer.hpp"
#include "diadraw/dsl/patch.hpp"
#include "host/document.hpp"

namespace completion_test {

using namespace dd;
using namespace dd::host;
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

    /// A text view: its text and caret, a document synced to it only when asked (as the apps sync
    /// after a pause in typing), and the completer it tells about each change.
    struct View {
        std::string text;
        std::size_t caret = 0;
        Document doc;
        Completer completer { [this](std::string_view t, std::size_t at) {
            return doc.complete(t, at);
        } };

        View(std::string source, std::size_t at)
            : text(source)
            , caret(at)
            , doc(std::move(source), "test.draw")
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
        std::pair<std::size_t, std::size_t> selection;
    };

    bool has(const std::vector<std::string>& labels, std::string_view label)
    {
        return std::ranges::find(labels, label) != labels.end();
    }

    std::size_t end_of_model(const std::string& text) { return text.rfind('}'); }

} // namespace

TEST(Completion, OpensAfterACharacterThatStartsAPartOfAStatement)
{
    View v(kSource, end_of_model(kSource));
    EXPECT_FALSE(v.completer.is_open());
    EXPECT_TRUE(v.type("  bot = ")); // the space after `=` opens it: the kinds
    EXPECT_TRUE(has(v.labels(), "container"));
    // Typing on filters it, best first.
    EXPECT_TRUE(v.type("conta"));
    EXPECT_EQ(v.selected(), "container");
}

TEST(Completion, OpensAtTheFirstLetterOfAWordOnly)
{
    View v(kSource, end_of_model(kSource));
    EXPECT_TRUE(v.type("  u")); // a statement can start with `user`
    EXPECT_TRUE(has(v.labels(), "user"));
    v.completer.close(); // Esc
    EXPECT_FALSE(v.type("s")); // not the first letter: it stays closed
    EXPECT_FALSE(v.completer.is_open());
}

TEST(Completion, ClosesWhenTheCaretLeavesTheWordOrNothingFits)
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

TEST(Completion, OpensAnotherListAtADot)
{
    View v(kSource, end_of_model(kSource));
    EXPECT_TRUE(v.type("  user -> shop"));
    EXPECT_TRUE(v.type("."));
    EXPECT_EQ(v.labels(), (std::vector<std::string> { "shop.web", "shop.api" }));
}

TEST(Completion, MovesTheSelectionWithTheKeys)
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

TEST(Completion, AcceptingReplacesTheWholeWord)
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

TEST(Completion, WorksOnTextTheDocumentHasNotSeenYet)
{
    // The apps hand the text to the document after a pause; completion reads the text view's.
    View v(kSource, end_of_model(kSource));
    EXPECT_FALSE(v.type("  cart = container\n")); // the line break closes the list
    EXPECT_TRUE(v.type("  user -> c"));
    EXPECT_TRUE(has(v.labels(), "cart"));
}

TEST(Completion, CompletesALibraryWithItsAlias)
{
    View v("", 0);
    EXPECT_TRUE(v.type("use \""));
    EXPECT_TRUE(v.type("flow"));
    ASSERT_EQ(v.selected(), "flowchart");
    ASSERT_TRUE(v.enter());
    EXPECT_EQ(v.text.substr(0, v.text.find('\n')), "use \"flowchart@^1\" as fc");
}

TEST(Completion, AcceptsASnippetWithItsFirstFieldSelected)
{
    const std::string source = "use \"c4\"\nmodel {\n\n}\n";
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

TEST(Completion, AcceptsAClickedItem)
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

TEST(Completion, IgnoresAnItemPastTheList)
{
    View v(kSource, end_of_model(kSource));
    ASSERT_TRUE(v.type("  user -> "));
    EXPECT_FALSE(v.completer.accept(v.labels().size()));
    EXPECT_FALSE(v.completer.accept(static_cast<std::size_t>(-1)));
    EXPECT_TRUE(v.completer.is_open());
}

TEST(Completion, SaysWhichKeysItReadsTheTextFor)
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

TEST(Completion, SplitsALabelAtWhatTheWordMatched)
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

} // namespace completion_test
