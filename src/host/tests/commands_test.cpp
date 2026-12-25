// The menus' commands, described once (host/commands.hpp).

#include "host/commands.hpp"

#include <gtest/gtest.h>

#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace commands_test {

using namespace dd::host;

namespace {

    constexpr std::string_view kSample
        = "// a comment\n"
          "skipped\tdo\tBefore Any Menu\t-\talways\tall\t-\n"
          "\n"
          "# File\n"
          "open\tdo\tOpen…\tPrimary+O\talways\tall\t-\n"
          "---\n"
          "---\n"
          "  save \t do \t Save \t Primary+S \t always \t mac, web \t Save it \r\n"
          "# Edit\n"
          "grid\tswitch\tShow Grid\tPrimary+'\talways\tall\tThe grid\n"
          "help\tdo\tHelp\tF1 | mac Primary+? | windows Shift+F1\tone-element\tgtk\t-\n"
          "# Empty\n"
          "---\n";

    Command command(std::string id, CommandKind kind, std::string label, std::string shortcut,
        std::string mac, CommandWhen when, AppSet apps, std::string tip, std::string windows = "")
    {
        return { std::move(id), kind, std::move(label), std::move(shortcut), std::move(mac),
            std::move(windows), when, apps, std::move(tip) };
    }

    constexpr AppSet kMacWeb = static_cast<AppSet>(App::mac) | static_cast<AppSet>(App::web);

} // namespace

TEST(Commands, ReadsMenusGroupsAndCommands)
{
    EXPECT_EQ(parse_commands(kSample),
        (std::vector<CommandMenu> {
            { "File",
                { { { command("open", CommandKind::run, "Open…", "Primary+O", "",
                      CommandWhen::always, kAllApps, "") } },
                    { { command("save", CommandKind::run, "Save", "Primary+S", "",
                        CommandWhen::always, kMacWeb, "Save it") } } } },
            { "Edit",
                { { { command("grid", CommandKind::toggle, "Show Grid", "Primary+'", "",
                          CommandWhen::always, kAllApps, "The grid"),
                    command("help", CommandKind::run, "Help", "F1", "Primary+?",
                        CommandWhen::one_element, static_cast<AppSet>(App::gtk), "",
                        "Shift+F1") } } } },
        }));
}

TEST(Commands, SkipsMalformedLinesAndDuplicateIds)
{
    const std::string_view bad
        = "# File\n"
          "a\tdo\tA\t-\talways\tall\n" // six fields
          "b\tdo\tB\t-\talways\tall\t-\textra\n" // eight fields
          "c\tpress\tC\t-\talways\tall\t-\n" // unknown kind
          "d\tdo\tD\t-\tsometimes\tall\t-\n" // unknown condition
          "e\tdo\tE\t-\talways\tlinux\t-\n" // unknown app
          "f\tdo\tF\tPrimary+Space\talways\tall\t-\n" // unknown key
          "g\tdo\tG\tMeta+G\talways\tall\t-\n" // unknown modifier
          "h\tdo\tH\tPrimary+\talways\tall\t-\n" // no key
          "i\tdo\tI\tF13\talways\tall\t-\n" // past F12
          "l\tdo\tL\tF01\talways\tall\t-\n" // a leading 0
          "j\tdo\tJ\t- | mac -\talways\tall\t-\n" // a Mac shortcut of none
          "m\tdo\tM\tF3 | mac F4 | mac F5\talways\tall\t-\n" // the Mac's twice
          "n\tdo\tN\tF3 | linux F4\talways\tall\t-\n" // an app with no shortcut of its own
          "o\tdo\tO\tF3 | windows\talways\tall\t-\n" // no keys after the app
          "p\tdo\tP\t- | windows -\talways\tall\t-\n" // none where there is none anyway
          "\tdo\tNo Id\t-\talways\tall\t-\n" // no id: trimmed, it has six fields
          "k\tdo\t\t-\talways\tall\t-\n" // no label
          "ok\tdo\tOK\tF12\talways\tall\t-\n"
          "ok\tdo\tAgain\t-\talways\tall\t-\n"; // the same id again
    auto menus = parse_commands(bad);
    ASSERT_EQ(menus.size(), 1u);
    ASSERT_EQ(menus[0].groups.size(), 1u);
    ASSERT_EQ(menus[0].groups[0].commands.size(), 1u);
    EXPECT_EQ(menus[0].groups[0].commands[0].label, "OK");
}

TEST(Commands, WritesShortcutsForEachPlatform)
{
    auto with = [](std::string shortcut, std::string mac = "") {
        return command("x", CommandKind::run, "X", std::move(shortcut), std::move(mac),
            CommandWhen::always, kAllApps, "");
    };
    EXPECT_EQ(with("Primary+Shift+Z").shortcut_text(ShortcutStyle::mac), "⇧⌘Z");
    EXPECT_EQ(with("Primary+Shift+Z").shortcut_text(ShortcutStyle::windows), "Ctrl+Shift+Z");
    EXPECT_EQ(with("Primary+Shift+Z").shortcut_text(ShortcutStyle::gtk), "<Primary><Shift>z");
    EXPECT_EQ(with("Primary+Alt+=").shortcut_text(ShortcutStyle::mac), "⌥⌘=");
    EXPECT_EQ(with("Primary+Alt+=").shortcut_text(ShortcutStyle::gtk), "<Primary><Alt>equal");
    EXPECT_EQ(with("Shift+Alt+F").shortcut_text(ShortcutStyle::windows), "Shift+Alt+F");
    EXPECT_EQ(with("Primary+'").shortcut_text(ShortcutStyle::gtk), "<Primary>apostrophe");
    EXPECT_EQ(with("Primary+Plus").shortcut_text(ShortcutStyle::windows), "Ctrl++");
    EXPECT_EQ(with("Primary+Minus").shortcut_text(ShortcutStyle::mac), "⌘−");
    EXPECT_EQ(with("Ctrl+Alt+P").shortcut_text(ShortcutStyle::mac), "⌃⌥P");
    EXPECT_EQ(with("F2").shortcut_text(ShortcutStyle::gtk), "F2");
    EXPECT_EQ(with("F1", "Primary+?").shortcut_text(ShortcutStyle::mac), "⌘?");
    EXPECT_EQ(with("F1", "Primary+?").shortcut_text(ShortcutStyle::windows), "F1");
    EXPECT_EQ(with("", "Primary+Alt+N").shortcut_text(ShortcutStyle::gtk), "");
    EXPECT_EQ(with("").shortcut_text(ShortcutStyle::mac), "");
    Command windows = command("x", CommandKind::run, "X", "Primary+Alt+B", "", CommandWhen::always,
        kAllApps, "", "Primary+Shift+B");
    EXPECT_EQ(windows.shortcut_text(ShortcutStyle::windows), "Ctrl+Shift+B");
    EXPECT_EQ(windows.shortcut_text(ShortcutStyle::mac), "⌥⌘B");
    EXPECT_EQ(windows.shortcut_keys(App::windows),
        (ShortcutKeys { .primary = true, .shift = true, .key = "B" }));
    EXPECT_EQ(windows.shortcut_keys(App::gtk),
        (ShortcutKeys { .primary = true, .alt = true, .key = "B" }));
    EXPECT_EQ(with("").shortcut_keys(App::web), std::nullopt);
    // Each app's own, or the shortcut when it has none; `-` takes it away there.
    EXPECT_EQ(with("F1", "Primary+?").shortcut_keys(App::windows), (ShortcutKeys { .key = "F1" }));
    EXPECT_EQ(with("F1", "Primary+?").shortcut_keys(App::mac),
        (ShortcutKeys { .primary = true, .key = "?" }));
    auto none_on_windows
        = parse_commands("# M\nx\tdo\tX\tPrimary+Alt+= | windows - | mac F5\talways\tall\t-\n");
    ASSERT_EQ(none_on_windows.size(), 1u);
    const Command& x = none_on_windows[0].groups[0].commands[0];
    EXPECT_EQ(x.shortcut_keys(App::windows), std::nullopt);
    EXPECT_EQ(x.shortcut_text(ShortcutStyle::windows), "");
    EXPECT_EQ(x.shortcut_text(ShortcutStyle::mac), "F5");
    EXPECT_EQ(x.shortcut_text(ShortcutStyle::gtk), "<Primary><Alt>equal");
}

TEST(Commands, NamesFunctionKeys)
{
    EXPECT_EQ(function_key("F1"), 1);
    EXPECT_EQ(function_key("F12"), 12);
    EXPECT_EQ(function_key("F13"), std::nullopt);
    EXPECT_EQ(function_key("F01"), std::nullopt);
    EXPECT_EQ(function_key("F1x"), std::nullopt);
    EXPECT_EQ(function_key("F"), std::nullopt);
    EXPECT_EQ(function_key("Z"), std::nullopt);
}

TEST(Commands, WritesLabelsInSentenceCase)
{
    EXPECT_EQ(sentence_case("Size to Fit Content"), "Size to fit content");
    EXPECT_EQ(
        sentence_case("Import Without draw.io Properties…"), "Import without draw.io properties…");
    EXPECT_EQ(sentence_case("About DiaDraw"), "About DiaDraw");
    EXPECT_EQ(sentence_case("Export SVG"), "Export SVG");
    EXPECT_EQ(sentence_case("Report a Bug…"), "Report a bug…");
    EXPECT_EQ(sentence_case("Undo"), "Undo");
    EXPECT_EQ(sentence_case(""), "");
}

TEST(Commands, EnablesByTheSelection)
{
    EXPECT_TRUE(command_enabled(CommandWhen::always, { }));
    EXPECT_TRUE(command_enabled(CommandWhen::one_element, { .elements = 1 }));
    EXPECT_FALSE(command_enabled(CommandWhen::one_element, { .elements = 2 }));
    EXPECT_FALSE(command_enabled(CommandWhen::one_element, { .elements = 1, .lines = 1 }));
    EXPECT_TRUE(command_enabled(CommandWhen::one_element, { .element_at_cursor = true }));
    EXPECT_FALSE(
        command_enabled(CommandWhen::one_element, { .elements = 2, .element_at_cursor = true }));
    EXPECT_TRUE(command_enabled(CommandWhen::elements, { .elements = 3, .lines = 1 }));
    EXPECT_FALSE(command_enabled(CommandWhen::elements, { .lines = 1 }));
    EXPECT_TRUE(command_enabled(CommandWhen::one_line, { .lines = 1 }));
    EXPECT_FALSE(command_enabled(CommandWhen::one_line, { .elements = 1, .lines = 1 }));
    EXPECT_FALSE(command_enabled(CommandWhen::views, { }));
    EXPECT_TRUE(command_enabled(CommandWhen::views, { .views = 2 }));
}

TEST(Commands, MatchesTheMacCanvasShortcutWithoutTakingModifiedLetters)
{
    ShortcutKeys pressed { .shift = true, .key = "a" };
    EXPECT_TRUE(matches_add_shape(App::mac, pressed));
    pressed.key = "A";
    EXPECT_TRUE(matches_add_shape(App::mac, pressed));
    pressed.primary = true;
    EXPECT_FALSE(matches_add_shape(App::mac, pressed));
    pressed.primary = false;
    pressed.shift = false;
    EXPECT_FALSE(matches_add_shape(App::mac, pressed));
}

TEST(Commands, WindowsCanvasShortcutLeavesControlAndAltGrAlone)
{
    ShortcutKeys pressed { .shift = true, .key = "A" };
    EXPECT_TRUE(matches_add_shape(App::windows, pressed));
    pressed.ctrl = true;
    EXPECT_FALSE(matches_add_shape(App::windows, pressed));
    pressed.alt = true;
    EXPECT_FALSE(matches_add_shape(App::windows, pressed));
    pressed.ctrl = false;
    EXPECT_FALSE(matches_add_shape(App::windows, pressed));
    pressed = { .primary = true, .shift = true, .key = "A" };
    EXPECT_FALSE(matches_add_shape(App::windows, pressed));
}

// The built-in file: no line dropped as malformed, and the commands each app already has.
TEST(Commands, BuiltInFileReadsWhole)
{
    const auto& menus = command_menus();
    std::vector<std::string> titles;
    std::vector<std::string> ids;
    for (const auto& menu : menus) {
        titles.push_back(menu.title);
        for (const auto& group : menu.groups) {
            for (const auto& c : group.commands) {
                ids.push_back(c.id);
            }
        }
    }
    EXPECT_EQ(titles, (std::vector<std::string> { "File", "Edit", "View", "Help" }));
    // Every command in order: each app's handlers are keyed by these ids, so a renamed or dropped
    // one must show up here first.
    ASSERT_EQ(ids,
        (std::vector<std::string> { "new", "open", "import", "import-without-drawio-properties",
            "examples", "save", "save-as", "cloud", "export", "share", "undo", "redo", "add-shape",
            "rename-element", "add-port", "add-provided-interface", "add-required-interface",
            "switch-interface", "fit", "draw-connectors", "draw-line", "clear-canvas", "format",
            "indent-size", "wrap-properties", "check-notation", "group-statements", "text-pane",
            "properties-panel", "grid", "grid-size", "guides", "zoom-in", "zoom-out", "zoom-actual",
            "zoom-fit", "new-view", "new-scenario", "rename-view", "remove-view", "open-inside",
            "present", "help-pages", "help", "report-bug", "send-feedback", "about" }));
    for (std::string_view id : { "open", "save", "undo", "redo", "add-port", "fit", "grid",
             "grid-size", "zoom-fit", "about" }) {
        const Command* c = find_command(id);
        ASSERT_NE(c, nullptr) << id;
        EXPECT_EQ(c->apps, kAllApps) << id;
    }
    EXPECT_EQ(find_command("nothing"), nullptr);
    const auto* present = find_command("present");
    EXPECT_EQ(present->apps, kAllApps);
    EXPECT_EQ(present->shortcut_text(ShortcutStyle::windows), "Ctrl+Shift+P");
    EXPECT_EQ(present->shortcut_text(ShortcutStyle::gtk), "<Primary><Alt>p");
    EXPECT_EQ(present->shortcut_text(ShortcutStyle::mac), "⌥⌘P");
    const auto* add = find_command("add-shape");
    EXPECT_EQ(add->apps, kAllApps);
    EXPECT_EQ(add->shortcut_text(ShortcutStyle::windows), "Shift+A");
    EXPECT_EQ(add->shortcut_text(ShortcutStyle::gtk), "<Shift>a");
    EXPECT_EQ(add->shortcut_text(ShortcutStyle::mac), "⇧A");
    EXPECT_EQ(find_command("share")->apps, kAllApps);
    EXPECT_EQ(find_command("redo")->shortcut_text(ShortcutStyle::gtk), "<Primary><Shift>z");
    EXPECT_EQ(find_command("help")->shortcut_text(ShortcutStyle::mac), "⌘?");
    EXPECT_EQ(
        find_command("properties-panel")->shortcut_text(ShortcutStyle::windows), "Ctrl+Shift+B");
    EXPECT_EQ(find_command("redo")->shortcut_text(ShortcutStyle::windows), "Ctrl+Y");
    // Windows reports AltGr as Ctrl+Alt, so no command takes Ctrl+Alt there.
    for (const auto& menu : menus) {
        for (const auto& group : menu.groups) {
            for (const auto& c : group.commands) {
                if (auto keys = c.shortcut_keys(App::windows);
                    keys && c.available_in(App::windows)) {
                    EXPECT_FALSE((keys->primary || keys->ctrl) && keys->alt) << c.id;
                }
            }
        }
    }
    ASSERT_NE(command_group_of("new-view"), nullptr);
    EXPECT_EQ(command_group_of("new-view")->commands.front().id, "new-view");
    EXPECT_EQ(command_group_of("nothing"), nullptr);
    ASSERT_NE(command_menu_of("save"), nullptr);
    EXPECT_EQ(command_menu_of("save")->title, "File");
    EXPECT_EQ(command_menu_of("nothing"), nullptr);
}

} // namespace commands_test
