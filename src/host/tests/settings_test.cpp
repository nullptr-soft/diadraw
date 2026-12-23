// The GTK and Windows apps' settings file: Format Document's indent size, Wrap Properties and
// Group Statements, and Check Notation, survive a restart.

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "host/settings.hpp"

namespace settings_test {

namespace fs = std::filesystem;
using namespace dd::host;

namespace {

    fs::path temp_file(const char* name)
    {
        fs::path dir = fs::temp_directory_path() / "diadraw-settings-test";
        fs::create_directories(dir);
        fs::path file = dir / name;
        fs::remove(file);
        return file;
    }

} // namespace

TEST(Settings, IndentSizeDefaultsAndIsRemembered)
{
    fs::path file = temp_file("indent.ini");
    EXPECT_EQ(read_indent_size(file), 2);
    ASSERT_TRUE(write_indent_size(4, file));
    EXPECT_EQ(read_indent_size(file), 4);
    ASSERT_TRUE(write_indent_size(8, file));
    EXPECT_EQ(read_indent_size(file), 8);
}

TEST(Settings, KeepsOtherKeysAndIgnoresBadValues)
{
    fs::path file = temp_file("other.ini");
    {
        std::ofstream out(file, std::ios::binary);
        out << "canvas.grid=10\r\nformat.indent=nope\n";
    }
    EXPECT_EQ(read_indent_size(file), 2);
    ASSERT_TRUE(write_indent_size(3, file));
    EXPECT_EQ(read_indent_size(file), 3);
    EXPECT_EQ(read_setting(file, "canvas.grid"), "10");
    for (const char* bad : { "0", "9", "4x", "" }) {
        ASSERT_TRUE(write_setting(file, "format.indent", bad));
        EXPECT_EQ(read_indent_size(file), 2) << bad;
    }
    EXPECT_FALSE(write_setting(file, "a=b", "1"));
    EXPECT_FALSE(write_setting(file, "k", "two\nlines"));
    EXPECT_FALSE(write_indent_size(4, fs::path()));
}

TEST(Settings, WrapDefaultsToNeverAndIsRemembered)
{
    fs::path file = temp_file("wrap.ini");
    EXPECT_EQ(read_wrap(file).wrap, dd::dsl::Wrap::Never);
    ASSERT_TRUE(write_wrap(*find_wrap("120"), file));
    EXPECT_EQ(read_wrap(file).wrap, dd::dsl::Wrap::Long);
    EXPECT_EQ(read_wrap(file).max_width, 120);
    ASSERT_TRUE(write_indent_size(4, file)); // the other format setting leaves it alone
    EXPECT_EQ(read_wrap(file).key, "120");
    ASSERT_TRUE(write_setting(file, "format.wrap", "sometimes"));
    EXPECT_EQ(read_wrap(file).key, "never");
    EXPECT_EQ(find_wrap("sometimes"), nullptr);
    const auto options = format_options(3, *find_wrap("always"));
    EXPECT_EQ(options.indent_size, 3);
    EXPECT_EQ(options.wrap, dd::dsl::Wrap::Always);
    EXPECT_FALSE(options.group);
}

TEST(Settings, GroupIsOffUntilTurnedOn)
{
    fs::path file = temp_file("group.ini");
    EXPECT_FALSE(read_group(file));
    ASSERT_TRUE(write_group(true, file));
    EXPECT_TRUE(read_group(file));
    ASSERT_TRUE(write_wrap(*find_wrap("80"), file)); // the other format settings leave it alone
    EXPECT_TRUE(read_group(file));
    EXPECT_EQ(read_wrap(file).key, "80");
    ASSERT_TRUE(write_group(false, file));
    EXPECT_FALSE(read_group(file));
    ASSERT_TRUE(write_setting(file, "format.group", "yes"));
    EXPECT_FALSE(read_group(file));
    EXPECT_TRUE(format_options(2, *find_wrap("never"), true).group);
}

TEST(Settings, CheckNotationIsOffUntilTurnedOn)
{
    fs::path file = temp_file("check.ini");
    EXPECT_FALSE(read_check_notation(file));
    ASSERT_TRUE(write_check_notation(true, file));
    EXPECT_TRUE(read_check_notation(file));
    ASSERT_TRUE(write_check_notation(false, file));
    EXPECT_FALSE(read_check_notation(file));
    ASSERT_TRUE(write_setting(file, "check.notation", "yes"));
    EXPECT_FALSE(read_check_notation(file));
}

TEST(Settings, FileFollowsTheConfigFolder)
{
#if !defined(_WIN32)
    const char* was = std::getenv("XDG_CONFIG_HOME");
    std::string saved = was ? was : "";
    setenv("XDG_CONFIG_HOME", "/tmp/xdg", 1);
    EXPECT_EQ(settings_file(), fs::path("/tmp/xdg/diadraw/settings.ini"));
    if (was) {
        setenv("XDG_CONFIG_HOME", saved.c_str(), 1);
    } else {
        unsetenv("XDG_CONFIG_HOME");
    }
#endif
}

} // namespace settings_test
