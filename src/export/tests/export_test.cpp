// PNG and PDF export through the configured backends.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "diadraw/export/export.hpp"
#include "miniz.h"

namespace export_test {

using namespace dd::exporting;

namespace {
    const char* kSvg
        = R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="120" height="60" viewBox="-10 -10 120 60">)svg"
          R"svg(<defs><marker id="m" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto">)svg"
          R"svg(<path d="M0,0 L10,5 L0,10 z" fill="#475569"/></marker></defs>)svg"
          R"svg(<rect x="0" y="0" width="40" height="30" rx="6" fill="#1e3a8a" stroke="#000" fill-opacity="0.5"/>)svg"
          R"svg(<path d="M40,15 C60,15 60,15 80,15 A5 5 0 0 1 90 20" fill="none" stroke="#475569" stroke-dasharray="4 2" marker-end="url(#m)"/>)svg"
          R"svg(<svg x="80" y="0" width="20" height="20" viewBox="0 0 48 48"><circle cx="24" cy="24" r="20" fill="red"/></svg>)svg"
          R"svg(<text x="20" y="15" text-anchor="middle" dominant-baseline="central" font-size="11" font-weight="600" fill="#fff">Café €</text></svg>)svg";
}

TEST(Export, SvgSize)
{
    auto size = svg_size(kSvg);
    ASSERT_TRUE(size);
    EXPECT_EQ(size->width, 120);
    EXPECT_FALSE(svg_size("<svg/>"));
}

TEST(Export, PngPixelsRefuseBadScalesAndHugeImages)
{
    auto pixels = png_pixels({ 120, 60 }, 2);
    ASSERT_TRUE(pixels.ok());
    EXPECT_EQ(pixels->first, 240);
    EXPECT_EQ(pixels->second, 120);
    EXPECT_FALSE(png_pixels({ 120, 60 }, 0).ok());
    EXPECT_FALSE(png_pixels({ 120, 60 }, -1).ok());
    EXPECT_FALSE(png_pixels({ 120, 60 }, std::numeric_limits<double>::quiet_NaN()).ok());
    EXPECT_FALSE(png_pixels({ 120, 60 }, std::numeric_limits<double>::infinity()).ok());
    EXPECT_FALSE(png_pixels({ 120, 60 }, 1e12).ok());
    EXPECT_TRUE(png_pixels({ kMaxPngSide, 1 }, 1).ok());
    EXPECT_FALSE(png_pixels({ kMaxPngSide + 1, 1 }, 1).ok());
    EXPECT_TRUE(
        png_pixels({ kMaxPngSide, kMaxPngSide }, 1).ok()); // 1 GB of pixels, the most there may be
    EXPECT_FALSE(png_pixels({ kMaxPngSide, kMaxPngSide + 1.0 }, 1).ok());
    EXPECT_FALSE(png_pixels({ 120, 60 }, 0.001).ok()); // smaller than a pixel
    EXPECT_FALSE(png_pixels({ std::numeric_limits<double>::quiet_NaN(), 10 }, 1).ok());
    EXPECT_FALSE(png_pixels({ -1e20, 10 }, 1).ok());
}

TEST(Export, PngBackgroundIsHex)
{
    EXPECT_EQ(parse_png_background("#ffffff").value(), 0xFFFFFFFFu);
    EXPECT_EQ(parse_png_background("#1e3A8a").value(), 0x1E3A8AFFu);
    EXPECT_EQ(parse_png_background("#abc").value(), 0xAABBCCFFu);
    EXPECT_FALSE(parse_png_background("#zzzzzz").ok());
    EXPECT_FALSE(parse_png_background("white").ok());
    EXPECT_FALSE(parse_png_background("#abcd").ok());
    EXPECT_FALSE(parse_png_background("").ok());
}

TEST(Export, PdfIsAOnePageVectorDocument)
{
    auto writer = make_pdf_writer();
    if (!writer) {
        GTEST_SKIP() << "no PDF backend in this build";
    }
    auto pdf = writer->pdf(kSvg);
    ASSERT_TRUE(pdf) << pdf.error().message;
    EXPECT_EQ(pdf->substr(0, 8), "%PDF-1.4");
    EXPECT_NE(pdf->find("/MediaBox [0 0 120 60]"), std::string::npos);
    EXPECT_NE(pdf->find("/BaseFont /Helvetica-Bold"), std::string::npos);
    EXPECT_NE(pdf->find("/BaseFont /Helvetica-Oblique"), std::string::npos);
    EXPECT_NE(pdf->find("/BaseFont /Helvetica-BoldOblique"), std::string::npos);
    EXPECT_NE(pdf->find("/ExtGState"), std::string::npos);
    EXPECT_EQ(pdf->substr(pdf->size() - 6), "%%EOF\n");
}

TEST(Export, PngAtScale)
{
    auto rasterizer = make_rasterizer();
    if (!rasterizer) {
        GTEST_SKIP() << "no PNG backend in this build";
    }
    auto png = rasterizer->png(kSvg, { 2, "#ffffff" });
    ASSERT_TRUE(png) << png.error().message;
    EXPECT_EQ(png->substr(1, 3), "PNG");
    // IHDR: width and height, big-endian, at bytes 16..23.
    auto be32 = [&](std::size_t at) -> std::uint32_t {
        return (static_cast<unsigned char>((*png)[at]) << 24)
            | (static_cast<unsigned char>((*png)[at + 1]) << 16)
            | (static_cast<unsigned char>((*png)[at + 2]) << 8)
            | static_cast<unsigned char>((*png)[at + 3]);
    };
    EXPECT_EQ(be32(16), 240u);
    EXPECT_EQ(be32(20), 120u);
}

TEST(Export, PngRefusesScalesItCannotDraw)
{
    auto rasterizer = make_rasterizer();
    if (!rasterizer) {
        GTEST_SKIP() << "no PNG backend in this build";
    }
    for (double scale : { 0.0, -1.0, 1e6, std::numeric_limits<double>::infinity(),
             std::numeric_limits<double>::quiet_NaN() }) {
        EXPECT_FALSE(rasterizer->png(kSvg, { scale, std::nullopt })) << scale;
    }
}

TEST(Export, PdfDrawsEachRunOfALabelInItsFace)
{
    auto writer = make_pdf_writer();
    if (!writer) {
        GTEST_SKIP() << "no PDF backend in this build";
    }
    auto pdf = writer->pdf(
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="200" height="40"><text x="10" y="20" font-size="10" fill="#000">)"
        R"(<tspan>a </tspan><tspan font-weight="600" font-style="italic">b</tspan><tspan font-style="italic"> c</tspan>)"
        R"(<tspan text-decoration="underline line-through">d</tspan></text></svg>)");
    ASSERT_TRUE(pdf) << pdf.error().message;
    // The page's content stream, inflated.
    const auto start = pdf->find("stream\n") + 7;
    const auto end = pdf->find("\nendstream", start);
    ASSERT_LT(start, end);
    std::size_t size = 0;
    void* raw = tinfl_decompress_mem_to_heap(
        pdf->data() + start, end - start, &size, TINFL_FLAG_PARSE_ZLIB_HEADER);
    ASSERT_NE(raw, nullptr);
    const std::string content(static_cast<const char*>(raw), size);
    std::free(raw);
    EXPECT_NE(content.find("/F1 10 Tf"), std::string::npos) << content;
    EXPECT_NE(content.find("/F4 10 Tf"), std::string::npos) << content;
    EXPECT_NE(content.find("/F3 10 Tf"), std::string::npos) << content;
    // An underline and a strike-through under and through "d".
    std::size_t bars = 0;
    for (auto at = content.find(" re f"); at != std::string::npos;
        at = content.find(" re f", at + 1)) {
        ++bars;
    }
    EXPECT_EQ(bars, 2U) << content;
}

namespace {
    /// Every stream of a PDF, inflated.
    std::vector<std::string> streams(const std::string& pdf)
    {
        std::vector<std::string> out;
        for (auto at = pdf.find("\nstream\n"); at != std::string::npos;
            at = pdf.find("\nstream\n", at + 1)) {
            const auto start = at + 8, end = pdf.find("\nendstream", start);
            std::size_t size = 0;
            void* raw = tinfl_decompress_mem_to_heap(
                pdf.data() + start, end - start, &size, TINFL_FLAG_PARSE_ZLIB_HEADER);
            if (raw) {
                out.emplace_back(static_cast<const char*>(raw), size);
                std::free(raw);
            }
        }
        return out;
    }

    bool any_has(const std::vector<std::string>& texts, const std::string& part)
    {
        for (const auto& t : texts) {
            if (t.find(part) != std::string::npos) {
                return true;
            }
        }
        return false;
    }

    std::string inter()
    {
        std::ifstream in(DIADRAW_CORPUS_DIR "/../assets/fonts/Inter.ttc", std::ios::binary);
        return { std::istreambuf_iterator<char>(in), { } };
    }

    std::string page(
        const std::string& body, const std::string& size = "width=\"200\" height=\"40\"")
    {
        return "<svg xmlns=\"http://www.w3.org/2000/svg\" " + size + ">" + body + "</svg>";
    }

    std::string label(const std::string& text, const std::string& family = "Inter, system-ui")
    {
        return "<text x=\"10\" y=\"20\" font-size=\"10\" font-family=\"" + family + "\">" + text
            + "</text>";
    }

    /// An empty document in Inter; null when the build has no PDF backend.
    std::unique_ptr<PdfDocument> document(std::string font = inter())
    {
        auto writer = make_pdf_writer();
        if (!writer) {
            return nullptr;
        }
        auto made = writer->document(std::move(font));
        EXPECT_TRUE(made) << (made ? "" : made.error().message);
        return made ? std::move(made).value() : nullptr;
    }
}

TEST(Export, PdfEmbedsTheGlyphsOfInterItUses)
{
    auto doc = document();
    if (!doc) {
        GTEST_SKIP() << "no PDF backend in this build";
    }
    ASSERT_FALSE(
        doc->add_page(page(label("Замовлення") + label("<tspan font-weight=\"600\">Ω</tspan>"))));
    EXPECT_TRUE(doc->pictures().empty());
    const auto pdf = doc->file();
    ASSERT_TRUE(pdf) << pdf.error().message;
    EXPECT_NE(pdf->find("+Inter-Regular"), std::string::npos);
    EXPECT_NE(pdf->find("+Inter-SemiBold"), std::string::npos);
    EXPECT_EQ(pdf->find("+Inter-Italic"), std::string::npos); // no text is italic
    EXPECT_LT(pdf->size(), 60'000U); // the whole face is over 200 KB
    const auto parts = streams(*pdf);
    EXPECT_TRUE(any_has(parts, "<0417>\n")); // З can be searched for
    EXPECT_TRUE(any_has(parts, "<03A9>\n"));
}

TEST(Export, PdfHasAPageForEachDiagram)
{
    auto doc = document();
    if (!doc) {
        GTEST_SKIP() << "no PDF backend in this build";
    }
    EXPECT_FALSE(doc->file()); // no page yet
    EXPECT_TRUE(doc->add_page("<svg/>"));
    ASSERT_FALSE(doc->add_page(page(label("one"))));
    ASSERT_FALSE(doc->add_page(page(label("two"), "width=\"28800\" height=\"40\"")));
    const auto pdf = doc->file();
    ASSERT_TRUE(pdf) << pdf.error().message;
    EXPECT_NE(pdf->find("/Count 2"), std::string::npos);
    EXPECT_NE(pdf->find("/MediaBox [0 0 200 40]"), std::string::npos);
    // Past the largest page a reader takes: half the size, in units twice as large.
    EXPECT_NE(pdf->find("/MediaBox [0 0 14400 20] /UserUnit 2"), std::string::npos);
}

TEST(Export, PdfAsksForPicturesOfTheLabelsItCannotWrite)
{
    auto doc = document();
    if (!doc) {
        GTEST_SKIP() << "no PDF backend in this build";
    }
    // Chinese, an accent on its own, and another font; draw.io's Helvetica is one it has.
    ASSERT_FALSE(
        doc->add_page(page(label("订单 &amp; 1") + label("e\u0301") + label("a", "Georgia, Inter")
            + label("b", "Helvetica, Arial, sans-serif") + label("订单 &amp; 1"))));
    ASSERT_EQ(doc->pictures().size(), 3U); // the same label twice is one picture
    const PdfPicture first = doc->pictures()[0];
    EXPECT_NE(first.svg.find("订单 &amp; 1"), std::string::npos) << first.svg;
    EXPECT_NE(doc->pictures()[2].svg.find("Georgia"), std::string::npos);
    auto pdf = doc->file();
    ASSERT_TRUE(pdf);
    EXPECT_EQ(pdf->find("/Subtype /Image"), std::string::npos); // none was given

    EXPECT_TRUE(doc->set_picture(3, 1, 1, "rgba"));
    EXPECT_TRUE(doc->set_picture(0, 2, 1, "rgba"));
    EXPECT_TRUE(doc->set_picture(0, 0, 0, ""));
    EXPECT_FALSE(doc->set_picture(0, 2, 1, std::string("\1\2\3\x80\4\5\6\xFF", 8)));
    pdf = doc->file();
    ASSERT_TRUE(pdf);
    EXPECT_NE(pdf->find("/SMask"), std::string::npos);
    const auto parts = streams(*pdf);
    EXPECT_TRUE(any_has(parts, "\1\2\3\4\5\6"));
    EXPECT_TRUE(any_has(parts, "/P0 Do"));
}

TEST(Export, PdfTakesAPictureForArtItCannotDraw)
{
    auto doc = document();
    if (!doc) {
        GTEST_SKIP() << "no PDF backend in this build";
    }
    const std::string plain
        = R"(<svg x="0" y="0" width="20" height="20" viewBox="0 0 4 4"><rect width="4" height="4" fill="#ff0000"/></svg>)";
    const std::string shaded
        = R"(<svg x="50" y="0" width="20" height="20" viewBox="0 0 4 4"><defs><linearGradient id="g"/></defs>)"
          R"svg(<rect width="4" height="4" fill="url(#g)"/>)svg"
        + label("订") + "</svg>";
    ASSERT_FALSE(doc->add_page(page(plain + shaded)));
    // The art whole: the label in it is not a second picture.
    ASSERT_EQ(doc->pictures().size(), 1U);
    EXPECT_NE(doc->pictures()[0].svg.find("url(#g)"), std::string::npos);
    EXPECT_EQ(doc->pictures()[0].svg.find("x=\"50\""), std::string::npos);
    const std::string grey = "0.8 0.8 0.8 rg"; // what stands for a gradient without a picture
    auto pdf = doc->file();
    ASSERT_TRUE(pdf);
    EXPECT_TRUE(any_has(streams(*pdf), grey));
    ASSERT_FALSE(doc->set_picture(0, 1, 1, "\1\2\3\xFF"));
    pdf = doc->file();
    ASSERT_TRUE(pdf);
    EXPECT_FALSE(any_has(streams(*pdf), grey));
    EXPECT_TRUE(any_has(streams(*pdf), "1 0 0 rg")); // the plain art is drawn still
    EXPECT_EQ(pdf->find("/SMask"), std::string::npos); // opaque
}

TEST(Export, PdfKeepsPicturesWithinItsLimits)
{
    auto doc = document();
    if (!doc) {
        GTEST_SKIP() << "no PDF backend in this build";
    }
    ASSERT_FALSE(doc->add_page(page(label("订") + label("单") + label("一"))));
    ASSERT_EQ(doc->pictures().size(), 3U);
    EXPECT_EQ(doc->picture_scale(0), 4);
    const std::string side(std::size_t { 4 } * kMaxPdfPictureSide, '\x7F');
    EXPECT_FALSE(doc->set_picture(0, kMaxPdfPictureSide, 1, side));
    EXPECT_TRUE(doc->set_picture(0, kMaxPdfPictureSide + 1, 1, side + "rgba"));
    // Two of the largest are all it holds, until one is given again smaller.
    const std::string largest(side.size() * kMaxPdfPictureSide, '\x7F');
    static_assert(kMaxPdfPicturePixels == 2ULL * kMaxPdfPictureSide * kMaxPdfPictureSide);
    for (const std::size_t index : { 0, 1 }) {
        EXPECT_FALSE(doc->set_picture(index, kMaxPdfPictureSide, kMaxPdfPictureSide, largest));
    }
    EXPECT_TRUE(doc->set_picture(2, 1, 1, "rgba"));
    EXPECT_FALSE(doc->set_picture(1, 1, 1, "rgba"));
    EXPECT_FALSE(doc->set_picture(2, 1, 1, "rgba"));

    // Art too large for the usual scale is drawn at less, so that all of it fits.
    auto wide = document();
    const auto art = [](int size, const char* color) {
        const std::string s = std::to_string(size);
        return "<svg width=\"" + s + "\" height=\"" + s + "\"><rect filter=\"url(#f)\" fill=\""
            + color + "\" width=\"9\" height=\"9\"/></svg>";
    };
    std::string body;
    for (int i = 0; i < 8; ++i) {
        body += art(3000 + i, "red");
    }
    ASSERT_FALSE(wide->add_page(page(body, "width=\"9000\" height=\"9000\"")));
    ASSERT_FALSE(wide->add_page(page(label("订"))));
    ASSERT_EQ(wide->pictures().size(), 9U);
    double pixels = 0;
    for (std::size_t i = 0; i < 8; ++i) {
        const auto& p = wide->pictures()[i];
        const double scale = wide->picture_scale(i);
        EXPECT_LE(std::max(p.width, p.height) * scale, kMaxPdfPictureSide);
        pixels += p.width * p.height * scale * scale;
    }
    EXPECT_LT(pixels, static_cast<double>(kMaxPdfPicturePixels));

    // One that the side limits alone does not make the others smaller.
    auto huge = document();
    ASSERT_FALSE(huge->add_page(page(art(1'000'000, "red") + label("订"))));
    ASSERT_EQ(huge->pictures().size(), 2U);
    EXPECT_GT(huge->picture_scale(1), 3.9);
}

TEST(Export, PdfKeepsEveryPixelOfAPicture)
{
    auto doc = document();
    if (!doc) {
        GTEST_SKIP() << "no PDF backend in this build";
    }
    ASSERT_FALSE(doc->add_page(page(label("订"))));
    // Noise, which does not compress, over several of the chunks it is compressed in.
    std::string rgba, colours, alphas;
    std::uint32_t seed = 1;
    for (int i = 0; i < 300 * 200; ++i) {
        for (int channel = 0; channel < 4; ++channel) {
            seed = seed * 1664525U + 1013904223U;
            const char byte = static_cast<char>(seed >> 24);
            rgba.push_back(byte);
            (channel < 3 ? colours : alphas).push_back(byte);
        }
    }
    ASSERT_FALSE(doc->set_picture(0, 300, 200, rgba));
    const auto pdf = doc->file();
    ASSERT_TRUE(pdf);
    const auto parts = streams(*pdf);
    EXPECT_EQ(std::count(parts.begin(), parts.end(), colours), 1);
    EXPECT_EQ(std::count(parts.begin(), parts.end(), alphas), 1);
}

TEST(Export, PdfOffersNoPictureWithoutASize)
{
    auto doc = document();
    if (!doc) {
        GTEST_SKIP() << "no PDF backend in this build";
    }
    for (const char* size : { "0", "-4", "1e400" }) {
        EXPECT_FALSE(
            doc->add_page(page("<text font-size=\"" + std::string(size) + "\">订</text>")));
    }
    EXPECT_TRUE(doc->pictures().empty());
    EXPECT_TRUE(doc->add_page(page("", "width=\"" + std::string(400, '9') + "\" height=\"1\"")));
}

TEST(Export, PdfRefusesAFontItCannotRead)
{
    const auto writer = make_pdf_writer();
    if (!writer) {
        GTEST_SKIP() << "no PDF backend in this build";
    }
    const std::string font = inter();
    ASSERT_GT(font.size(), 1'000'000U);
    EXPECT_FALSE(writer->document("not a font"));
    EXPECT_FALSE(writer->document(font.substr(0, 40)));
    // Cut short, it is refused or its missing glyphs are blank; nothing reads past the end.
    for (std::size_t size = 100; size < font.size(); size += font.size() / 23) {
        auto cut = writer->document(font.substr(0, size));
        if (cut) {
            EXPECT_FALSE((*cut)->add_page(page(label("Замовлення é"))));
            EXPECT_TRUE((*cut)->file());
        }
    }
}

} // namespace export_test
