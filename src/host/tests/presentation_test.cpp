#include "host/presentation.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <string>

#include "diadraw/canvas/canvas.hpp"
#include "host/document.hpp"

namespace dd::host::presentation_test {

TEST(Presentation, WrapsFromTheSelectedViewWithoutEditing)
{
    const std::string source = R"(model {
  a = system "A"
}
view first {
  include *
}
view second {
  include *
}
view third {
  include *
}
)";
    Document doc(source, "");
    doc.refresh();
    doc.choose_view("second");
    canvas::Canvas canvas;
    auto refreshed = doc.refresh();
    ASSERT_TRUE(refreshed.render);
    canvas.show(*refreshed.render);
    Presentation show(doc);
    EXPECT_EQ(&show.page(canvas), &canvas.page());
    ASSERT_TRUE(show.step(doc, true));
    EXPECT_EQ(show.caption(), "third  3 / 3");
    ASSERT_TRUE(show.page(canvas));
    EXPECT_NE(&show.page(canvas), &canvas.page());
    ASSERT_TRUE(show.step(doc, true));
    EXPECT_EQ(show.caption(), "first  1 / 3");
    ASSERT_TRUE(show.step(doc, false));
    EXPECT_EQ(doc.view(), "second");
    EXPECT_TRUE(show.finish(doc));
    EXPECT_EQ(doc.view(), "third");
    EXPECT_EQ(doc.text(), source);
}

TEST(Presentation, DoesNotRefreshAnEmptyOrSingleViewDocument)
{
    Document doc("model {\n  a = system \"A\"\n}\n", "");
    EXPECT_FALSE(Presentation(doc).step(doc, true));
    auto refreshed = doc.refresh();
    ASSERT_EQ(doc.views().size(), 1u);
    EXPECT_FALSE(Presentation(doc).step(doc, false));
    ASSERT_TRUE(refreshed.render);
    canvas::Canvas canvas;
    canvas.show(*refreshed.render);
    ASSERT_TRUE(canvas.page());
    const auto count = canvas.page()->items.size();
    canvas.set_grid(20);
    ASSERT_TRUE(canvas.page());
    EXPECT_EQ(canvas.page()->items.size(), count);
    ASSERT_TRUE(canvas.list());
    EXPECT_EQ(canvas.list()->items.size() + 1, count);
}

TEST(Presentation, FitsBothOrientationsAndRejectsMissingDimensions)
{
    auto wide = fit_page(400, 200, 200, 200);
    ASSERT_TRUE(wide);
    EXPECT_EQ(wide->scale, 0.5);
    EXPECT_EQ(wide->x, 0);
    EXPECT_EQ(wide->y, 50);
    auto tall = fit_page(20, 40, 200, 200);
    ASSERT_TRUE(tall);
    EXPECT_EQ(tall->scale, 5);
    EXPECT_EQ(tall->x, 50);
    EXPECT_EQ(tall->y, 0);
    EXPECT_FALSE(fit_page(0, 100, 100, 100));
    EXPECT_FALSE(fit_page(100, 100, 100, -1));
    EXPECT_FALSE(fit_page(100, 100, std::numeric_limits<double>::infinity(), 100));
}

} // namespace dd::host::presentation_test
