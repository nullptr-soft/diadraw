// The order of a pool's lanes and of what is in them, changed from the canvas
// (editor::Session::reorder).

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

#include "diadraw/editor/editor.hpp"
#include "session_helpers.hpp"

namespace lane_order_test {

using namespace dd;
using dd::editor::Reorder;
using dd::host::test::first_view;
using dd::host::test::session_for;

namespace {

    constexpr std::string_view kSales = "    sales = bpmn:lane \"Sales\"\n";
    constexpr std::string_view kBilling = "    billing = bpmn:lane \"Billing\"\n";
    constexpr std::string_view kReview = "    review = bpmn:usertask \"Review\" in sales\n";
    constexpr std::string_view kCharge = "    charge = bpmn:servicetask \"Charge\" in billing\n";
    constexpr std::string_view kRefuse = "    refuse = bpmn:usertask \"Refuse\" in sales\n";

    /// A pool with these lines in it.
    std::string pool(const std::vector<std::string_view>& lines)
    {
        std::string text = "import \"bpmn\"\n\nmodel {\n  shop = bpmn:pool \"Shop\" {\n";
        for (const std::string_view line : lines) {
            text += line;
        }
        return text + "    review -> charge\n    review -> refuse\n  }\n}\n";
    }

} // namespace

TEST(LaneOrder, ALanePassesALaneAndATaskOneInItsOwnLane)
{
    editor::Session session = session_for(pool({ kSales, kReview, kBilling, kCharge, kRefuse }));
    const std::string view = first_view(session);
    const auto left = [&](const ElementId& id) {
        const auto drawing = session.render(view);
        const Box* box = drawing ? drawing->geometry.nodes.find(id) : nullptr;
        EXPECT_NE(box, nullptr) << id;
        return box ? box->x : 0;
    };
    ASSERT_LT(left("shop.sales"), left("shop.billing"));
    using Ways = std::vector<Reorder>;
    EXPECT_EQ(session.reorders(view, "shop.sales"), (Ways { Reorder::Down }));
    EXPECT_EQ(session.reorders(view, "shop.billing"), (Ways { Reorder::Up }));
    EXPECT_EQ(session.reorders(view, "shop.review"), (Ways { Reorder::Down }));
    EXPECT_TRUE(session.reorders(view, "shop.charge").empty()); // the only one in its lane

    const auto moved = session.reorder(view, "shop.billing", Reorder::Up);
    ASSERT_TRUE(moved);
    ASSERT_TRUE(*moved);
    EXPECT_EQ(session.source(), pool({ kBilling, kSales, kReview, kCharge, kRefuse }));
    EXPECT_LT(left("shop.billing"), left("shop.sales"));
    ASSERT_TRUE(session.reorder(view, "shop.review", Reorder::Down));
    EXPECT_EQ(session.source(), pool({ kBilling, kSales, kCharge, kRefuse, kReview }));
}

} // namespace lane_order_test
