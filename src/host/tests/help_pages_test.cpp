// Help's pages on the website (host/help_pages.hpp).

#include "host/help_pages.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <string_view>

namespace dd::host::help_pages_test {
namespace {

    // The website's address with one slash before the page's path.
    std::string website()
    {
        std::string url = DIADRAW_WEBSITE_URL;
        if (!url.ends_with('/')) {
            url += '/';
        }
        return url;
    }

    TEST(HelpPages, AnAddressIsTheWebsitesAndThePagesPath)
    {
        EXPECT_TRUE(help_page_url(kHelpPages[0]).starts_with(DIADRAW_WEBSITE_URL));
        EXPECT_EQ(help_page_url(kHelpPages[0]), website() + "concepts/");
        for (const auto& page : kHelpPages) {
            EXPECT_EQ(help_page_url(page), website() + std::string(page.path));
        }
    }

    TEST(HelpPages, FindsAPageByItsId)
    {
        ASSERT_NE(find_help_page("language"), nullptr);
        EXPECT_EQ(find_help_page("language")->path, "reference/dsl/");
        EXPECT_EQ(find_help_page("nothing"), nullptr);
        EXPECT_EQ(find_help_page(""), nullptr);
    }

    TEST(HelpPages, EachPageHasItsOwnIdAndPath)
    {
        std::set<std::string_view> ids;
        std::set<std::string_view> paths;
        for (const auto& page : kHelpPages) {
            EXPECT_FALSE(page.title.empty()) << page.id;
            EXPECT_FALSE(page.about.empty()) << page.id;
            // The website's addresses end in a slash (trailingSlash: 'always' in
            // site/astro.config.mjs).
            EXPECT_TRUE(page.path.ends_with('/')) << page.id;
            EXPECT_FALSE(page.path.starts_with('/')) << page.id;
            EXPECT_TRUE(ids.insert(page.id).second) << page.id;
            EXPECT_TRUE(paths.insert(page.path).second) << page.id;
        }
    }

    // Each page is one the website builds: an authored page under site/src/content/docs, or one
    // that site/scripts/sync-docs.mjs makes from docs/.
    TEST(HelpPages, EachPageIsOnTheWebsite)
    {
        const std::map<std::string_view, std::string_view> sources = {
            { "concepts/", "site/src/content/docs/concepts.mdx" },
            { "tutorial/", "site/src/content/docs/tutorial.mdx" },
            { "reference/dsl/", "docs/dsl/README.md" },
            { "reference/guide/", "docs/guide/README.md" },
            { "reference/libraries/", "docs/libraries.md" },
        };
        for (const auto& page : kHelpPages) {
            auto source = sources.find(page.path);
            ASSERT_NE(source, sources.end()) << "no source known for " << page.path;
            EXPECT_TRUE(
                std::filesystem::exists(std::filesystem::path(DIADRAW_SOURCE_DIR) / source->second))
                << source->second;
        }
    }

} // namespace
} // namespace dd::host::help_pages_test
