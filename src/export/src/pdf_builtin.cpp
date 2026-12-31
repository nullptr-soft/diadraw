// The built-in PDF backend: a vector PDF of a rendered diagram, one page the size of the diagram,
// drawn from the display list (render/display_list.hpp). Text is in Inter, embedded with the glyphs
// the document uses, when the host gives the font; in the standard Helvetica faces (WinAnsi;
// characters outside it become "?") when it does not, and for draw.io's looks, which name
// Helvetica.

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/color.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/base/text_metrics.hpp"
#include "diadraw/export/export.hpp"
#include "diadraw/render/display_list.hpp"
#include "miniz.h"
#include "truetype.hpp"

namespace dd::exporting {

namespace {

    using namespace dd::draw;

    /// A number as short text: at most four decimals, with no zeros at the end.
    std::string fmt(double v)
    {
        if (std::fabs(v) < 1e-9) {
            return "0";
        }
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.4f", v);
        std::string s(buf);
        while (s.back() == '0') {
            s.pop_back();
        }
        if (s.back() == '.') {
            s.pop_back();
        }
        return s;
    }

    // ── Text ────────────────────────────────────────────────────────────────────────────────────

    /// UTF-8 to WinAnsi bytes; characters outside it become "?", and clear `all_there`.
    std::string to_win_ansi(std::string_view text, bool& all_there)
    {
        static const std::map<std::uint32_t, int> kHigh { { 0x20AC, 0x80 }, { 0x201A, 0x82 },
            { 0x0192, 0x83 }, { 0x201E, 0x84 }, { 0x2026, 0x85 }, { 0x2020, 0x86 },
            { 0x2021, 0x87 }, { 0x02C6, 0x88 }, { 0x2030, 0x89 }, { 0x0160, 0x8A },
            { 0x2039, 0x8B }, { 0x0152, 0x8C }, { 0x017D, 0x8E }, { 0x2018, 0x91 },
            { 0x2019, 0x92 }, { 0x201C, 0x93 }, { 0x201D, 0x94 }, { 0x2022, 0x95 },
            { 0x2013, 0x96 }, { 0x2014, 0x97 }, { 0x02DC, 0x98 }, { 0x2122, 0x99 },
            { 0x0161, 0x9A }, { 0x203A, 0x9B }, { 0x0153, 0x9C }, { 0x017E, 0x9E },
            { 0x0178, 0x9F } };
        std::string out;
        for (std::size_t i = 0; i < text.size();) {
            std::uint32_t cp = next_code_point(text, i);
            if (cp == '\n' || cp == '\t') {
                cp = ' ';
            }
            if ((cp >= 0x20 && cp < 0x7F) || (cp >= 0xA0 && cp <= 0xFF)) {
                out.push_back(static_cast<char>(cp));
            } else if (auto it = kHigh.find(cp); it != kHigh.end()) {
                out.push_back(static_cast<char>(it->second));
            } else {
                out.push_back('?');
                all_there = false;
            }
        }
        return out;
    }

    /// In thousandths of the font size.
    double win_ansi_width(const std::string& win_ansi, bool bold)
    {
        double w = 0;
        for (char ch : win_ansi) {
            auto c = static_cast<unsigned char>(ch);
            w += helvetica_win_ansi_width(c, bold);
        }
        return w;
    }

    /// Four hexadecimal digits, as PDF names glyphs and characters.
    std::string hex16(std::uint16_t v)
    {
        char buf[8];
        std::snprintf(buf, sizeof buf, "%04X", static_cast<unsigned>(v));
        return buf;
    }

    /// A PDF string in parentheses, with the bytes that need it escaped.
    std::string pdf_string(const std::string& bytes)
    {
        std::string out = "(";
        for (char ch : bytes) {
            auto c = static_cast<unsigned char>(ch);
            if (c == '(' || c == ')' || c == '\\') {
                out.push_back('\\');
                out.push_back(static_cast<char>(c));
            } else if (c < 0x20 || c >= 0x7F) {
                char buf[8];
                std::snprintf(buf, sizeof buf, "\\%03o", c);
                out += buf;
            } else {
                out.push_back(static_cast<char>(c));
            }
        }
        return out + ")";
    }

    /// The font a `font-family` asks for: its first name.
    enum class Family { Inter, Helvetica, Other };

    /// Which family a list of font families asks for, by its first name.
    Family family_of(std::string_view families)
    {
        std::string first(js_trim(families.substr(0, families.find(','))));
        std::erase_if(first, [](char c) { return c == '"' || c == '\''; });
        std::transform(first.begin(), first.end(), first.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (first.empty() || first == "inter") {
            return Family::Inter;
        }
        return first == "helvetica" || first == "arial" || first == "sans-serif" ? Family::Helvetica
                                                                                 : Family::Other;
    }

    /// A mark drawn on the letter before it. The font's tables that place it are not read, so a
    /// label with one is a picture.
    bool is_combining_mark(std::uint32_t cp) { return cp >= 0x300 && cp <= 0x36F; }

    /// Plain, bold, italic and bold italic, in the order of the font collection and of the names
    /// below.
    std::size_t face_index(bool bold, bool italic) { return (bold ? 1U : 0U) + (italic ? 2U : 0U); }

    constexpr std::array<const char*, 4> kInterNames { "Inter-Regular", "Inter-SemiBold",
        "Inter-Italic", "Inter-SemiBoldItalic" };
    constexpr std::array<const char*, 4> kHelveticaNames { "Helvetica", "Helvetica-Bold",
        "Helvetica-Oblique", "Helvetica-BoldOblique" };

    /// Inter's faces by `face_index`, or none when text is in Helvetica alone.
    using Faces = std::vector<TrueTypeFace>;

    /// Whether `faces` has every character of `text`, and draws it right one glyph after another.
    bool draws(const Faces& faces, const Text& text)
    {
        bool all = !faces.empty();
        for_each_span(text, [&](std::string_view run, bool bold, bool italic, bool, bool) {
            for (std::size_t i = 0; all && i < run.size();) {
                const std::uint32_t cp = next_code_point(run, i);
                all = cp == '\n' || cp == '\t'
                    || (!is_combining_mark(cp) && faces[face_index(bold, italic)].glyph(cp) != 0);
            }
        });
        return all;
    }

    /// Whether Helvetica has every character of a label.
    bool draws_in_helvetica(const Text& text)
    {
        bool all = true;
        for_each_span(text, [&](std::string_view run, bool, bool, bool, bool) {
            static_cast<void>(to_win_ansi(run, all));
        });
        return all;
    }

    /// How a label is drawn: in one of the document's fonts, whole or with characters missing.
    struct LabelFont {
        bool inter = false;
        bool faithful = true;
    };

    /// Whether to draw a label in Inter or in Helvetica, and whether that draws it faithfully: with
    /// every character, in a family the PDF has. That is Inter, or Helvetica, which also stands in
    /// for Inter when the document has none.
    LabelFont label_font(const Faces& faces, const Text& text)
    {
        const Family family = family_of(text.font_family);
        const bool in_inter = draws(faces, text);
        const bool in_helvetica = (faces.empty() || family == Family::Helvetica || !in_inter)
            && draws_in_helvetica(text);
        // A document without Inter takes Helvetica for it.
        const bool inter = in_inter && !(family == Family::Helvetica && in_helvetica);
        return { inter, family != Family::Other && (inter || in_helvetica) };
    }

    /// Where a picture of `text` goes, with room for a font that runs wider than Inter.
    Box label_box(const Text& text)
    {
        const double size = text.font_size;
        const double width = 1.5 * text_ems(text.content, face_of(text.bold)) * size + 2 * size;
        const double x = text.anchor == "middle" ? text.x - width / 2
            : text.anchor == "end"               ? text.x - width + size
                                                 : text.x - size;
        return { x, text.y - 1.75 * size, width, 3.5 * size };
    }

    /// `text` as an SVG document the size of `box`. The anchor is given from the box, so the same
    /// label elsewhere is the same picture.
    std::string label_svg(const Text& text, const Box& box)
    {
        std::string out = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + fmt(box.width)
            + "\" height=\"" + fmt(box.height) + "\"><text x=\"" + fmt(text.x - box.x) + "\" y=\""
            + fmt(text.y - box.y) + "\" text-anchor=\"" + escape_xml(text.anchor)
            + "\" font-family=\"" + escape_xml(text.font_family) + "\" font-size=\""
            + fmt(text.font_size) + "\" fill=\"" + svg_color(text.color) + "\" fill-opacity=\""
            + fmt(text.alpha) + "\"";
        if (!text.baseline.empty()) {
            out += " dominant-baseline=\"" + escape_xml(text.baseline) + "\"";
        }
        out += ">";
        for_each_span(
            text, [&](std::string_view run, bool bold, bool italic, bool underline, bool strike) {
                out += std::string("<tspan font-weight=\"") + (bold ? "600" : "400")
                    + "\" font-style=\"" + (italic ? "italic" : "normal") + "\" text-decoration=\""
                    + (underline     ? (strike ? "underline line-through" : "underline")
                            : strike ? "line-through"
                                     : "none")
                    + "\">" + escape_xml(run) + "</tspan>";
            });
        return out + "</text></svg>";
    }

    // ── Drawing ─────────────────────────────────────────────────────────────────────────────────

    /// A picture's pixels, compressed as the file holds them.
    struct Image {
        std::uint32_t width, height;
        std::string rgb;
        std::string alpha; ///< empty when every pixel is opaque
    };

    /// Where a page draws a picture.
    struct PlacedPicture {
        std::size_t index;
        Box box;
    };

    struct Page {
        DisplayList list;
        std::map<std::size_t, PlacedPicture> pictures; ///< by the index of the item it stands for
    };

    /// In thousandths of the font size. A browser puts `central` halfway between the ascent and the
    /// descent, so these are the ones it reads: Inter's, and Arial's for Helvetica.
    struct Metrics {
        double ascent, descent, x_height;
    };
    constexpr Metrics kInterMetrics { 969, -241, 546 };
    constexpr Metrics kHelveticaMetrics { 905, -212, 523 };

    /// The resource name of a face: F1 to F4 are Helvetica's, F5 to F8 Inter's.
    std::string font_name(bool inter, std::size_t face)
    {
        return "F" + std::to_string(face + (inter ? 5 : 1));
    }

    class Writer {
    public:
        /// `faces` and `images` are read as the pages are drawn, and must outlive this.
        Writer(const Faces& faces, const std::vector<std::optional<Image>>& images)
            : faces_(faces)
            , images_(images)
        {
        }

        std::string content; ///< of the page being drawn
        // What the pages drawn so far use.
        std::map<std::string, std::string> states; ///< "ca CA" → name
        std::set<std::size_t> pictures; ///< by index
        std::array<std::map<std::uint16_t, std::uint32_t>, 4> glyphs; ///< by face → a character

        /// Writes the content of one page. A picture that could be made takes the place of the
        /// items it was made from.
        void draw(const Page& page, double scale)
        {
            const DisplayList& list = page.list;
            content.clear();
            // SVG y grows down; PDF y grows up.
            Matrix flip { scale, 0, 0, -scale, 0, list.height * scale };
            content += "q " + cm(flip * list.root);
            for (std::size_t i = 0; i < list.items.size(); ++i) {
                const Item& item = list.items[i];
                if (auto placed = page.pictures.find(i);
                    placed != page.pictures.end() && images_[placed->second.index]) {
                    picture(placed->second);
                    i += item.replaces;
                    continue;
                }
                switch (item.kind) {
                case Item::Save:
                    content += "q\n";
                    break;
                case Item::Restore:
                    content += "Q\n";
                    break;
                case Item::Transform:
                    content += cm(item.matrix);
                    break;
                case Item::Clip:
                    content += fmt(item.rect[0]) + " " + fmt(item.rect[1]) + " " + fmt(item.rect[2])
                        + " " + fmt(item.rect[3]) + " re W n\n";
                    break;
                case Item::Path:
                    path(item);
                    break;
                case Item::Label:
                    label(item.text);
                    break;
                case Item::Picture: // not given: the items after it draw the art
                    break;
                }
            }
            content += "Q\n";
        }

    private:
        const Faces& faces_;
        const std::vector<std::optional<Image>>& images_;

        /// Places an image on the page.
        void picture(const PlacedPicture& placed)
        {
            pictures.insert(placed.index);
            const Box& box = placed.box;
            // An image fills the unit square, its first row at the top.
            content += "q " + cm({ box.width, 0, 0, -box.height, box.x, box.y + box.height }) + "/P"
                + std::to_string(placed.index) + " Do Q\n";
        }

        /// The operator that changes the coordinates by a matrix.
        static std::string cm(const Matrix& m)
        {
            return fmt(m.a) + " " + fmt(m.b) + " " + fmt(m.c) + " " + fmt(m.d) + " " + fmt(m.e)
                + " " + fmt(m.f) + " cm\n";
        }

        /// The operator that sets the opacity. Each pair of values becomes one graphics state of
        /// the document.
        std::string state(double fill_alpha, double stroke_alpha)
        {
            std::string key = fmt(fill_alpha) + " " + fmt(stroke_alpha);
            auto it = states.find(key);
            if (it == states.end()) {
                it = states.emplace(key, "GS" + std::to_string(states.size() + 1)).first;
            }
            return "/" + it->second + " gs\n";
        }

        /// Writes a shape with its fill, line and dashes.
        void path(const Item& item)
        {
            const Paint& p = item.paint;
            content += "q\n";
            if (p.fill) {
                content += fmt(p.fill->r) + " " + fmt(p.fill->g) + " " + fmt(p.fill->b) + " rg\n";
            }
            if (p.stroke) {
                content
                    += fmt(p.stroke->r) + " " + fmt(p.stroke->g) + " " + fmt(p.stroke->b) + " RG\n";
                content += fmt(p.stroke_width) + " w\n";
                if (!p.dash.empty()) {
                    content += "[";
                    for (std::size_t i = 0; i < p.dash.size(); ++i) {
                        content += (i ? " " : "") + fmt(p.dash[i]);
                    }
                    content += "] 0 d\n";
                }
                if (p.cap == LineCap::Round) {
                    content += "1 J\n";
                } else if (p.cap == LineCap::Square) {
                    content += "2 J\n";
                }
                if (p.join == LineJoin::Round) {
                    content += "1 j\n";
                } else if (p.join == LineJoin::Bevel) {
                    content += "2 j\n";
                }
                if (p.miter != 4) {
                    content += fmt(std::max(1.0, p.miter)) + " M\n";
                }
            }
            if (p.fill_alpha < 1 || p.stroke_alpha < 1) {
                content += state(p.fill_alpha, p.stroke_alpha);
            }
            for (const auto& seg : item.path) {
                switch (seg.op) {
                case Segment::Move:
                    content += fmt(seg.p[0].x) + " " + fmt(seg.p[0].y) + " m\n";
                    break;
                case Segment::Line:
                    content += fmt(seg.p[0].x) + " " + fmt(seg.p[0].y) + " l\n";
                    break;
                case Segment::Cubic:
                    content += fmt(seg.p[0].x) + " " + fmt(seg.p[0].y) + " " + fmt(seg.p[1].x) + " "
                        + fmt(seg.p[1].y) + " " + fmt(seg.p[2].x) + " " + fmt(seg.p[2].y) + " c\n";
                    break;
                case Segment::Close:
                    content += "h\n";
                    break;
                }
            }
            const char* op = p.fill && p.stroke ? (p.even_odd ? "B*" : "B")
                : p.fill                        ? (p.even_odd ? "f*" : "f")
                                                : "S";
            content += std::string(op) + "\nQ\n";
        }

        /// The operand of Tj for `text` in the face, and its width in thousandths of the font size.
        std::pair<std::string, double> shown(std::string_view text, bool inter, std::size_t face)
        {
            if (!inter) {
                bool all = true;
                const std::string bytes = to_win_ansi(text, all);
                return { pdf_string(bytes), win_ansi_width(bytes, (face & 1U) != 0) };
            }
            std::string hex = "<";
            hex.reserve(4 * text.size() + 2);
            double width = 0;
            for (std::size_t i = 0; i < text.size();) {
                std::uint32_t cp = next_code_point(text, i);
                if (cp == '\n' || cp == '\t') {
                    cp = ' ';
                }
                const std::uint16_t glyph = faces_[face].glyph(cp);
                glyphs[face].emplace(glyph, cp);
                hex += hex16(glyph);
                width += faces_[face].advance(glyph);
            }
            return { hex + ">", width };
        }

        /// Writes a label on one line, run by run, with the lines under and through it.
        void label(const Text& t)
        {
            const bool inter = label_font(faces_, t).inter;
            const Metrics& m = inter ? kInterMetrics : kHelveticaMetrics;
            const double em = t.font_size / 1000;
            // Each run in its face, laid out left to right.
            struct Run {
                std::string operand;
                std::size_t face;
                bool underline, strike;
                double width;
            };
            std::vector<Run> runs;
            double width = 0;
            for_each_span(
                t, [&](std::string_view run, bool bold, bool italic, bool underline, bool strike) {
                    if (run.empty()) {
                        return;
                    }
                    const std::size_t face = face_index(bold, italic);
                    auto [operand, run_width] = shown(run, inter, face);
                    runs.push_back({ std::move(operand), face, underline, strike, run_width * em });
                    width += runs.back().width;
                });
            if (runs.empty()) {
                return;
            }
            double x = t.x, y = t.y;
            if (t.anchor == "middle") {
                x -= width / 2;
            } else if (t.anchor == "end") {
                x -= width;
            }
            if (t.baseline == "central") {
                y += (m.ascent + m.descent) / 2 * em;
            } else if (t.baseline == "middle") {
                y += m.x_height / 2 * em;
            } else if (t.baseline == "hanging" || t.baseline == "text-before-edge") {
                y += m.ascent * em;
            } else if (t.baseline == "text-after-edge" || t.baseline == "ideographic") {
                y += m.descent * em;
            }
            content
                += "q\n" + fmt(t.color.r) + " " + fmt(t.color.g) + " " + fmt(t.color.b) + " rg\n";
            if (t.alpha < 1) {
                content += state(t.alpha, 1);
            }
            // The underline is 100 below the baseline and 50 thick; a strike-through goes through
            // the middle of the lower-case letters.
            const double thickness = 50 * em;
            const auto bar = [&](double at, double bar_width) {
                content += fmt(x) + " " + fmt(at - thickness / 2) + " " + fmt(bar_width) + " "
                    + fmt(thickness) + " re f\n";
            };
            for (const auto& r : runs) {
                content += "BT /" + font_name(inter, r.face) + " " + fmt(t.font_size)
                    + " Tf 1 0 0 -1 " + fmt(x) + " " + fmt(y) + " Tm " + r.operand + " Tj ET\n";
                if (r.underline) {
                    bar(y + 100 * em, r.width);
                }
                if (r.strike) {
                    bar(y - m.x_height / 2 * em, r.width);
                }
                x += r.width;
            }
            content += "Q\n";
        }
    };

    /// Compresses bytes as they come into a zlib stream.
    class Deflater {
    public:
        /// Starts a zlib stream.
        Deflater()
            : state_(std::make_unique<tdefl_compressor>())
        {
            tdefl_init(state_.get(), nullptr, nullptr,
                static_cast<int>(TDEFL_WRITE_ZLIB_HEADER)
                    | static_cast<int>(TDEFL_DEFAULT_MAX_PROBES));
        }
        /// Compresses more bytes.
        void add(std::string_view bytes) { run(bytes, TDEFL_NO_FLUSH); }
        /// Ends the stream, and gives all of it.
        [[nodiscard]] std::string finish() &&
        {
            run({ }, TDEFL_FINISH);
            return std::move(out_);
        }

    private:
        /// Feeds the compressor until it has taken the bytes and written what it has ready.
        void run(std::string_view bytes, tdefl_flush flush)
        {
            tdefl_status status = TDEFL_STATUS_OKAY;
            std::array<char, 16384> chunk;
            std::size_t written = 0;
            do {
                std::size_t read = bytes.size();
                written = chunk.size();
                status = tdefl_compress(
                    state_.get(), bytes.data(), &read, chunk.data(), &written, flush);
                bytes.remove_prefix(read);
                out_.append(chunk.data(), written);
            } while (status == TDEFL_STATUS_OKAY
                && (!bytes.empty() || written == chunk.size() || flush == TDEFL_FINISH));
        }

        std::unique_ptr<tdefl_compressor> state_; // 300 KB, too much for the stack
        std::string out_;
    };

    /// Compresses bytes in one go.
    std::string deflate_zlib(std::string_view bytes)
    {
        Deflater deflater;
        deflater.add(bytes);
        return std::move(deflater).finish();
    }

    // ── The file ────────────────────────────────────────────────────────────────────────────────

    /// The numbered objects of a file. One is reserved before it is written when others refer to it
    /// first.
    class Objects {
    public:
        /// Takes a number for an object whose body is set later, so that others can point to it.
        std::size_t reserve()
        {
            bodies_.emplace_back();
            return bodies_.size();
        }
        /// Sets the body of an object that was reserved.
        void set(std::size_t number, std::string body)
        {
            bodies_[number - 1].text = std::move(body);
        }
        /// Adds an object, and gives its number.
        std::size_t add(std::string body)
        {
            bodies_.push_back({ std::move(body), { } });
            return bodies_.size();
        }
        /// A stream of bytes already compressed; `entries` are its dictionary's own.
        std::size_t add_stream(std::string_view bytes, const std::string& entries = { })
        {
            return add(stream_head(bytes, entries).append(bytes).append(kStreamEnd));
        }
        /// The same without a copy of `bytes`, which must last until `file`.
        std::size_t add_kept_stream(std::string_view bytes, const std::string& entries)
        {
            bodies_.push_back({ stream_head(bytes, entries), bytes });
            return bodies_.size();
        }

        /// The whole file: the header, the objects, the table of their offsets and the trailer.
        [[nodiscard]] std::string file(
            const char* version, std::size_t root, std::size_t info) const
        {
            std::string out = "%PDF-" + std::string(version) + "\n%\xE2\xE3\xCF\xD3\n";
            std::size_t size = 256; // the header and the trailer
            for (const Body& body : bodies_) {
                size += body.text.size() + body.stream.size() + 64; // and its number and offset
            }
            out.reserve(size);
            std::vector<std::size_t> offsets;
            for (const Body& body : bodies_) {
                offsets.push_back(out.size());
                out += std::to_string(offsets.size());
                out += " 0 obj\n";
                out += body.text;
                if (!body.stream.empty()) {
                    out += body.stream;
                    out += kStreamEnd;
                }
                out += "\nendobj\n";
            }
            const std::size_t xref = out.size();
            out += "xref\n0 " + std::to_string(bodies_.size() + 1) + "\n0000000000 65535 f \n";
            for (auto o : offsets) {
                char buf[24];
                std::snprintf(buf, sizeof buf, "%010zu 00000 n \n", o);
                out += buf;
            }
            out += "trailer\n<< /Size " + std::to_string(bodies_.size() + 1) + " /Root " + ref(root)
                + " /Info " + ref(info) + " >>\nstartxref\n" + std::to_string(xref) + "\n%%EOF\n";
            return out;
        }

        /// A reference to an object, as others write it.
        static std::string ref(std::size_t number) { return std::to_string(number) + " 0 R"; }

    private:
        struct Body {
            std::string text;
            std::string_view stream; ///< a kept stream's bytes, after `text`
        };
        static constexpr std::string_view kStreamEnd = "\nendstream";

        /// The dictionary before a compressed stream of these bytes. `entries` go first in it.
        static std::string stream_head(std::string_view bytes, const std::string& entries)
        {
            return "<< " + entries + "/Length " + std::to_string(bytes.size())
                + " /Filter /FlateDecode >>\nstream\n";
        }

        std::vector<Body> bodies_;
    };

    /// Six letters that tell this subset of a font from another, from the glyphs in it.
    std::string subset_tag(const std::map<std::uint16_t, std::uint32_t>& glyphs)
    {
        std::uint32_t hash = 2166136261U; // FNV-1a
        for (const auto& [glyph, cp] : glyphs) {
            hash = (hash ^ glyph) * 16777619U;
        }
        std::string tag;
        for (int i = 0; i < 6; ++i) {
            tag.push_back(static_cast<char>('A' + hash % 26));
            hash /= 26;
        }
        return tag;
    }

    /// The characters `glyphs` draw, for a reader that searches or copies the text.
    std::string to_unicode_map(const std::map<std::uint16_t, std::uint32_t>& glyphs)
    {
        std::string out = "/CIDInit /ProcSet findresource begin\n12 dict begin\nbegincmap\n"
                          "/CIDSystemInfo << /Registry (Adobe) /Ordering (UCS) /Supplement 0 >> "
                          "def\n/CMapName /Adobe-Identity-UCS def\n/CMapType 2 def\n"
                          "1 begincodespacerange\n<0000> <FFFF>\nendcodespacerange\n";
        constexpr std::size_t kBlock = 100; // the most entries a block may have
        std::size_t left = glyphs.size(), in_block = 0;
        for (const auto& [glyph, cp] : glyphs) {
            if (in_block == 0) {
                in_block = std::min(left, kBlock);
                left -= in_block;
                out += std::to_string(in_block) + " beginbfchar\n";
            }
            out += "<" + hex16(glyph) + "> <";
            if (cp >= 0x10000) {
                out += hex16(static_cast<std::uint16_t>(0xD800 + ((cp - 0x10000) >> 10)))
                    + hex16(static_cast<std::uint16_t>(0xDC00 + ((cp - 0x10000) & 0x3FF)));
            } else {
                out += hex16(static_cast<std::uint16_t>(cp));
            }
            out += ">\n";
            if (--in_block == 0) {
                out += "endbfchar\n";
            }
        }
        return out + "endcmap\nCMapName currentdict /CMap defineresource pop\nend\nend\n";
    }

    /// Embeds the glyphs of a face, and returns the number of the font.
    std::size_t add_font(Objects& objects, const TrueTypeFace& face, bool italic,
        const char* base_name, const std::map<std::uint16_t, std::uint32_t>& glyphs)
    {
        std::set<std::uint16_t> numbers;
        std::string widths;
        for (const auto& [glyph, cp] : glyphs) {
            numbers.insert(glyph);
            widths += std::to_string(glyph) + " [" + fmt(face.advance(glyph)) + "] ";
        }
        const std::string file = face.subset(numbers);
        const std::size_t program = objects.add_stream(
            deflate_zlib(file), "/Length1 " + std::to_string(file.size()) + " ");
        const std::string name = "/" + subset_tag(glyphs) + "+" + base_name;
        const auto& box = face.bounds();
        const std::size_t descriptor = objects.add("<< /Type /FontDescriptor /FontName " + name
            + " /Flags 32 /FontBBox [" + fmt(box[0]) + " " + fmt(box[1]) + " " + fmt(box[2]) + " "
            + fmt(box[3]) + "] /ItalicAngle " + (italic ? "-9.4" : "0") + " /Ascent "
            + fmt(face.ascent()) + " /Descent " + fmt(face.descent())
            + " /CapHeight 727 /StemV 80 /FontFile2 " + Objects::ref(program) + " >>");
        const std::size_t descendant = objects.add(
            "<< /Type /Font /Subtype /CIDFontType2 /BaseFont " + name
            + " /CIDSystemInfo << /Registry (Adobe) /Ordering (Identity) /Supplement 0 >>"
              " /FontDescriptor "
            + Objects::ref(descriptor) + " /DW 0 /W [" + widths + "] /CIDToGIDMap /Identity >>");
        const std::size_t to_unicode = objects.add_stream(deflate_zlib(to_unicode_map(glyphs)));
        return objects.add("<< /Type /Font /Subtype /Type0 /BaseFont " + name
            + " /Encoding /Identity-H /DescendantFonts [" + Objects::ref(descendant)
            + "] /ToUnicode " + Objects::ref(to_unicode) + " >>");
    }

    /// Adds an image, with its opacity as a second one when it has any, and gives its number.
    std::size_t add_image(Objects& objects, const Image& image)
    {
        const std::string entries = "/Type /XObject /Subtype /Image /Width "
            + std::to_string(image.width) + " /Height " + std::to_string(image.height)
            + " /BitsPerComponent 8 ";
        std::string mask;
        if (!image.alpha.empty()) {
            mask = "/SMask "
                + Objects::ref(
                    objects.add_kept_stream(image.alpha, entries + "/ColorSpace /DeviceGray "))
                + " ";
        }
        return objects.add_kept_stream(image.rgb, entries + "/ColorSpace /DeviceRGB " + mask);
    }

    /// The longest side a page may have, in PDF units (Acrobat's limit). A larger diagram is drawn
    /// smaller, on a page whose unit is larger (UserUnit).
    constexpr double kMaxPageSide = 14400;

    class BuiltinPdfDocument final : public PdfDocument {
    public:
        /// Fails when `inter` is neither empty nor a collection with the four faces.
        static Result<std::unique_ptr<PdfDocument>> make(std::string inter)
        {
            auto document = std::make_unique<BuiltinPdfDocument>();
            document->font_file_ = std::move(inter);
            for (std::size_t i = 0; !document->font_file_.empty() && i < 4; ++i) {
                auto face = TrueTypeFace::read(document->font_file_, i);
                if (!face) {
                    return fail("The font for the PDF cannot be read");
                }
                document->faces_.push_back(*std::move(face));
            }
            return std::unique_ptr<PdfDocument>(std::move(document));
        }

        std::optional<Error> add_page(std::string_view svg) override
        {
            auto size = svg_size(svg);
            if (!size) {
                return size.error();
            }
            if (!std::isfinite(size->width) || !std::isfinite(size->height)) {
                return fail("The SVG has no size");
            }
            auto list = display_list_from_svg(svg);
            if (!list) {
                return fail("No <svg> element");
            }
            list->width = size->width;
            list->height = size->height;
            Page page { std::move(*list), { } };
            const auto& items = page.list.items;
            // Of each of the list's pictures, once: a marker draws its own for every line.
            std::vector<std::optional<PlacedPicture>> art(page.list.pictures.size());
            for (std::size_t i = 0; i < items.size(); ++i) {
                const Item& item = items[i];
                std::optional<PlacedPicture> placed;
                if (item.kind == Item::Picture) {
                    const Box box { item.rect[0], item.rect[1], item.rect[2], item.rect[3] };
                    auto& known = art[item.picture];
                    if (!known) {
                        known = offer(std::move(page.list.pictures[item.picture]), box);
                    }
                    placed = known;
                } else if (item.kind == Item::Label && !label_font(faces_, item.text).faithful) {
                    const Box box = label_box(item.text);
                    placed = offer(label_svg(item.text, box), box);
                }
                if (placed) {
                    page.pictures.emplace(i, *placed);
                    i += item.replaces;
                }
            }
            page.list.pictures.clear(); // pictures_ has them
            pages_.push_back(std::move(page));
            return std::nullopt;
        }

        [[nodiscard]] const std::vector<PdfPicture>& pictures() const override { return pictures_; }

        [[nodiscard]] double picture_scale(std::size_t index) const override
        {
            if (index >= pictures_.size()) {
                return 0;
            }
            const PdfPicture& p = pictures_[index];
            // A little below the limit, for a host that rounds each picture up to whole pixels.
            const double room = 0.9 * static_cast<double>(kMaxPdfPicturePixels);
            return full_scale(p) * std::min(1.0, std::sqrt(room / wanted_));
        }

        std::optional<Error> set_picture(std::size_t index, std::uint32_t width,
            std::uint32_t height, std::string_view rgba) override
        {
            if (index >= pictures_.size()) {
                return fail("The PDF has no such picture");
            }
            if (width == 0 || height == 0 || width > kMaxPdfPictureSide
                || height > kMaxPdfPictureSide
                || rgba.size() != std::size_t { 4 } * width * height) {
                return fail("The pixels of a picture in the PDF do not fit its size");
            }
            const std::optional<Image>& old = images_[index];
            const std::uint64_t others
                = pixels_ - (old ? std::uint64_t { old->width } * old->height : 0);
            const std::uint64_t pixels = std::uint64_t { width } * height;
            if (pixels > kMaxPdfPicturePixels - others) {
                return fail("The pictures in the PDF are too large together");
            }
            // The colours and the alpha apart, a chunk at a time: a copy of all the pixels would
            // take as much memory again.
            constexpr std::size_t kChunk = std::size_t { 4 } * 16384;
            Deflater rgb, alpha;
            bool opaque = true;
            std::string colours, alphas;
            for (std::size_t at = 0; at < rgba.size(); at += kChunk) {
                const std::string_view chunk = rgba.substr(at, kChunk);
                colours.clear();
                alphas.clear();
                for (std::size_t i = 0; i < chunk.size(); i += 4) {
                    colours.append(chunk, i, 3);
                    alphas.push_back(chunk[i + 3]);
                    opaque = opaque && chunk[i + 3] == static_cast<char>(0xFF);
                }
                rgb.add(colours);
                alpha.add(alphas);
            }
            images_[index] = Image { width, height, std::move(rgb).finish(),
                opaque ? std::string() : std::move(alpha).finish() };
            pixels_ = others + pixels;
            return std::nullopt;
        }

        [[nodiscard]] Result<std::string> file() const override
        {
            if (pages_.empty()) {
                return fail("The PDF has no page");
            }
            Objects objects;
            const std::size_t catalog = objects.reserve(), tree = objects.reserve(),
                              resources = objects.reserve();
            Writer writer(faces_, images_);
            std::string kids;
            bool enlarged = false;
            for (const Page& page : pages_) {
                const double side = std::max(page.list.width, page.list.height);
                const double unit = std::max(1.0, side / kMaxPageSide);
                enlarged = enlarged || unit > 1;
                writer.draw(page, 1 / unit);
                const std::size_t content = objects.add_stream(deflate_zlib(writer.content));
                kids += Objects::ref(objects.add("<< /Type /Page /Parent " + Objects::ref(tree)
                            + " /MediaBox [0 0 " + fmt(page.list.width / unit) + " "
                            + fmt(page.list.height / unit) + "]"
                            + (unit > 1 ? " /UserUnit " + fmt(unit) : "") + " /Resources "
                            + Objects::ref(resources) + " /Contents " + Objects::ref(content)
                            + " >>"))
                    + " ";
            }
            objects.set(catalog, "<< /Type /Catalog /Pages " + Objects::ref(tree) + " >>");
            objects.set(tree,
                "<< /Type /Pages /Kids [" + kids + "] /Count " + std::to_string(pages_.size())
                    + " >>");
            objects.set(resources, resources_of(objects, writer));
            const std::size_t info = objects.add(
                "<< /Title (DiaDraw diagram) /Creator (DiaDraw) /Producer (DiaDraw) >>");
            return objects.file(enlarged ? "1.6" : "1.4", catalog, info); // 1.6 has UserUnit
        }

    private:
        std::string font_file_; ///< what faces_ reads
        Faces faces_;
        std::vector<Page> pages_;
        std::vector<PdfPicture> pictures_;
        std::vector<std::optional<Image>> images_; ///< of pictures_, by index
        std::uint64_t pixels_ = 0; ///< in images_
        double wanted_ = 0; ///< pixels of pictures_, each at its full_scale
        std::multimap<std::size_t, std::size_t> by_hash_; ///< pictures_ by the hash of their SVG

        /// The scale for `p` when it is the only picture.
        static double full_scale(const PdfPicture& p)
        {
            return std::min(4.0, kMaxPdfPictureSide / std::max(p.width, p.height));
        }

        /// Offers the host `svg` as a picture, once however often it comes, unless it has no size
        /// to draw it at.
        std::optional<PlacedPicture> offer(std::string svg, const Box& box)
        {
            if (!(box.width > 0 && box.height > 0) || !std::isfinite(box.width)
                || !std::isfinite(box.height)) {
                return std::nullopt;
            }
            const std::size_t hash = std::hash<std::string> { }(svg);
            auto [it, end] = by_hash_.equal_range(hash);
            it = std::find_if(
                it, end, [&](const auto& e) { return pictures_[e.second].svg == svg; });
            if (it != end) {
                return PlacedPicture { it->second, box };
            }
            by_hash_.emplace(hash, pictures_.size());
            pictures_.push_back({ std::move(svg), box.width, box.height });
            images_.emplace_back();
            const double scale = full_scale(pictures_.back());
            wanted_ += std::max(1.0, box.width * scale) * std::max(1.0, box.height * scale);
            return PlacedPicture { pictures_.size() - 1, box };
        }

        /// The resource dictionary all pages share: what `writer` drew them with.
        [[nodiscard]] std::string resources_of(Objects& objects, const Writer& writer) const
        {
            std::string fonts, states, images;
            for (std::size_t face = 0; face < kHelveticaNames.size(); ++face) {
                fonts += "/" + font_name(false, face) + " "
                    + Objects::ref(objects.add("<< /Type /Font /Subtype /Type1 /BaseFont /"
                        + std::string(kHelveticaNames[face]) + " /Encoding /WinAnsiEncoding >>"))
                    + " ";
            }
            for (std::size_t face = 0; face < faces_.size(); ++face) {
                if (!writer.glyphs[face].empty()) {
                    fonts += "/" + font_name(true, face) + " "
                        + Objects::ref(add_font(objects, faces_[face], (face & 2U) != 0,
                            kInterNames[face], writer.glyphs[face]))
                        + " ";
                }
            }
            for (const auto& [key, name] : writer.states) {
                const auto space = key.find(' ');
                states += "/" + name + " "
                    + Objects::ref(objects.add("<< /Type /ExtGState /ca " + key.substr(0, space)
                        + " /CA " + key.substr(space + 1) + " >>"))
                    + " ";
            }
            for (const std::size_t index : writer.pictures) {
                images += "/P" + std::to_string(index) + " "
                    + Objects::ref(add_image(objects, *images_[index])) + " ";
            }
            return "<< /Font << " + fonts + ">>"
                + (states.empty() ? "" : " /ExtGState << " + states + ">>")
                + (images.empty() ? "" : " /XObject << " + images + ">>") + " >>";
        }
    };

    class BuiltinPdfWriter final : public PdfWriter {
    public:
        /// Its name, for messages and tests.
        [[nodiscard]] std::string name() const override { return "builtin"; }

        [[nodiscard]] Result<std::unique_ptr<PdfDocument>> document(
            std::string inter) const override
        {
            return BuiltinPdfDocument::make(std::move(inter));
        }

        [[nodiscard]] Result<std::string> pdf(std::string_view svg) const override
        {
            BuiltinPdfDocument document;
            if (auto error = document.add_page(svg)) {
                return *std::move(error);
            }
            return document.file();
        }
    };

} // namespace

std::unique_ptr<PdfWriter> make_pdf_writer() { return std::make_unique<BuiltinPdfWriter>(); }

} // namespace dd::exporting
