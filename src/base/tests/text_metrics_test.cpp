// Text widths from the fonts' advance widths (base/text_metrics.hpp).

#include "diadraw/base/text_metrics.hpp"

#include <gtest/gtest.h>

#include <cstdint>

namespace dd {
namespace {

    // Advance widths from Inter 4.001's hmtx (per 2048 em) and Helvetica's AFM (per 1000 em).

    TEST(TextMetrics, MeasuresInterInItsWeight)
    {
        EXPECT_DOUBLE_EQ(text_ems("il", Face::Inter), (496.0 + 496) / 2048);
        EXPECT_DOUBLE_EQ(text_ems("Mw", Face::Inter), (1850.0 + 1676) / 2048);
        EXPECT_DOUBLE_EQ(text_ems("A b", Face::Inter), (1413.0 + 576 + 1254) / 2048);
        EXPECT_DOUBLE_EQ(
            text_ems("Inter", Face::InterSemiBold), (567.0 + 1253 + 723 + 1211 + 813) / 2048);
        // Semibold runs wider than regular.
        EXPECT_GT(
            text_ems("Order service", Face::InterSemiBold), text_ems("Order service", Face::Inter));
    }

    TEST(TextMetrics, MeasuresHelveticaForDrawioLabels)
    {
        EXPECT_DOUBLE_EQ(text_ems("Hi", Face::Helvetica), (722.0 + 222) / 1000);
        EXPECT_DOUBLE_EQ(text_ems("Hi", Face::HelveticaBold), (722.0 + 278) / 1000);
        // WinAnsi's 0x80 to 0x9F hold the euro sign, dashes and quotes.
        EXPECT_DOUBLE_EQ(advance_ems(0x20AC, Face::Helvetica), 0.556);
        // Outside WinAnsi, Inter's widths stand for the fallback font.
        EXPECT_DOUBLE_EQ(advance_ems(0x0416, Face::Helvetica), advance_ems(0x0416, Face::Inter));
    }

    TEST(TextMetrics, FallsBackForWhatTheFontLacks)
    {
        EXPECT_DOUBLE_EQ(text_ems("\xE4\xB8\xAD\xE6\x96\x87", Face::Inter), 2.0); // 中文: wide
        EXPECT_DOUBLE_EQ(advance_ems(0x1F600, Face::InterSemiBold), 1.0); // an emoji
        EXPECT_DOUBLE_EQ(advance_ems(0x1F680, Face::Inter), 1.0); // 🚀
        EXPECT_DOUBLE_EQ(advance_ems(0x2705, Face::Inter), 1.0); // ✅
        EXPECT_DOUBLE_EQ(advance_ems(0xFE0F, Face::Inter), 0); // emoji presentation
        EXPECT_DOUBLE_EQ(advance_ems(0x0E01, Face::Inter), 0.6); // Thai: not in Inter
        // Zero-width characters and controls take no room.
        EXPECT_DOUBLE_EQ(text_ems("a\xE2\x80\x8B"
                                  "b",
                             Face::Inter),
            text_ems("ab", Face::Inter));
        EXPECT_DOUBLE_EQ(text_ems("\xC2\xAD\t", Face::Inter), 0);
        EXPECT_DOUBLE_EQ(text_ems("", Face::Inter), 0);
    }

    TEST(TextMetrics, CoversInterCyrillicAndGreek)
    {
        // Every letter of these scripts is in the table, so none falls back to 0.6 em.
        for (std::uint32_t cp : { 0x0410u, 0x044Fu, 0x0391u, 0x03C9u, 0x00E9u, 0x0161u }) {
            EXPECT_NE(advance_ems(cp, Face::Inter), 0.6) << std::hex << cp;
            EXPECT_GT(advance_ems(cp, Face::Inter), 0.2) << std::hex << cp;
        }
    }

} // namespace
} // namespace dd
