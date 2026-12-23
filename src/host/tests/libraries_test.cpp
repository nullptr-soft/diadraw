// draw.io's stencil sets are not shipped (docs/decisions/drawio-stencils-are-not-shipped.md): the
// host finds them only where it is told to, never next to the executable or in the source tree.

#include "host/libraries.hpp"

#include <gtest/gtest.h>

#include <cstdlib>

namespace libraries_test {

namespace {

    TEST(Libraries, DrawioSetsAreNotFoundWithoutAnExplicitCopy)
    {
        if (const char* dir = std::getenv("DIADRAW_DRAWIO"); dir && *dir) {
            GTEST_SKIP() << "$DIADRAW_DRAWIO is set";
        }
        EXPECT_EQ(dd::host::drawio_index(), nullptr);
    }

} // namespace

} // namespace libraries_test
