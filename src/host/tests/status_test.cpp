// The status line a Document's refresh writes, as every native shell shows it (the web app shows
// the same words): errors counted in words, then the ignored layout hints.

#include <gtest/gtest.h>

#include <string>

#include "host/document.hpp"

namespace status_test {

using namespace dd;
using namespace dd::host;

namespace {

    const std::string kScenario = R"(model {
  user = person "User"
  web = container "Web"
  api = container "API"
  db = database "DB"
  login = scenario {
    user -> web "Log in"
    web -> api "check"
    api -> db "find"
  }
}
)";

    std::string status_of(const std::string& text)
    {
        Document doc(text, "test.draw");
        return doc.refresh().status;
    }

} // namespace

TEST(DocumentStatus, CountsErrorsInWords)
{
    const std::string one = status_of("model {\n  a = process\n}\nb = process\n");
    EXPECT_TRUE(one.starts_with("1 error, first on line 4: ")) << one;
    EXPECT_TRUE(one.ends_with(". The diagram shows what could be read.")) << one;
    const std::string two = status_of("model {\n  a = process\n  a -> x\n  a -> y\n}\n");
    EXPECT_TRUE(two.starts_with("2 errors, first on line 3: ")) << two;
}

TEST(DocumentStatus, CountsIgnoredLayoutHintsInWords)
{
    EXPECT_EQ(status_of(kScenario + "view v of login {\n  order web user\n  order user web\n}\n"),
        "1 layout hint could not be honoured.");
    EXPECT_EQ(status_of(kScenario
                  + "view v of login {\n  order web user\n  order user web\n  order db api\n  "
                    "order api db\n}\n"),
        "2 layout hints could not be honoured.");
    EXPECT_EQ(status_of(kScenario + "view v of login {\n  include *\n}\n"), "");
}

} // namespace status_test
