#include "host/share.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include "diadraw/io/codec.hpp"
#include "host/help_pages.hpp"

namespace dd::host::share_test {

TEST(ShareLink, PreservesTheEntireEditorBufferInTheFragment)
{
    // An unfinished edit, including comments and non-ASCII text, must not be reprinted.
    const std::string source = "// Draft ✓\nmodel {\n  a = process \"Café\"\n";
    auto link = share_link(source);
    ASSERT_TRUE(link);
    const auto prefix = website_url() + "app/#v1:";
    ASSERT_TRUE(link->starts_with(prefix));
    auto token = link->substr(prefix.size());
    EXPECT_EQ(
        token.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"),
        std::string::npos);
    std::ranges::replace(token, '-', '+');
    std::ranges::replace(token, '_', '/');
    auto bytes = io::base64_decode(token);
    ASSERT_TRUE(bytes);
    auto decoded = io::inflate_raw(*bytes);
    ASSERT_TRUE(decoded);
    EXPECT_EQ(*decoded, source);
}

TEST(ShareLink, UsesTheWebLimitInUtf8BytesBeforeCompression)
{
    std::string source(kMaxSharedSourceBytes - 2, 'x');
    source += "é";
    EXPECT_TRUE(share_link(source));
    source += 'x';
    auto link = share_link(source);
    ASSERT_FALSE(link);
    EXPECT_NE(link.error().message.find("8 MiB"), std::string::npos);
}

TEST(ShareLink, EmptyEditorStillHasACompressedStream)
{
    auto link = share_link({ });
    ASSERT_TRUE(link);
    EXPECT_EQ(*link, website_url() + "app/#v1:AwA");
}

} // namespace dd::host::share_test
