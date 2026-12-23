#include "painter.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/text.hpp"

namespace dd::winui {

namespace {

    namespace canvas = winrt::Microsoft::Graphics::Canvas;
    using winrt::Windows::Foundation::Numerics::float2;
    using winrt::Windows::Foundation::Numerics::float3x2;

    float3x2 to_matrix(const draw::Matrix& m)
    {
        return float3x2(float(m.a), float(m.b), float(m.c), float(m.d), float(m.e), float(m.f));
    }

    winrt::Windows::UI::Color colour(const draw::Rgb& c, double alpha)
    {
        auto byte
            = [](double v) { return static_cast<uint8_t>(std::clamp(v, 0.0, 1.0) * 255 + 0.5); };
        return { byte(alpha), byte(c.r), byte(c.g), byte(c.b) };
    }

    float2 pt(const dd::Point& p) { return { float(p.x), float(p.y) }; }

    canvas::Geometry::CanvasGeometry geometry(canvas::CanvasDrawingSession const& ds,
        const std::vector<draw::Segment>& path, bool even_odd)
    {
        canvas::Geometry::CanvasPathBuilder builder(ds);
        if (even_odd) {
            builder.SetFilledRegionDetermination(
                canvas::Geometry::CanvasFilledRegionDetermination::Alternate);
        }
        bool open = false;
        dd::Point start, current;
        // SVG continues after a close from the figure's start; Direct2D needs a new figure there.
        auto ensure_open = [&] {
            if (!open) {
                builder.BeginFigure(pt(current));
                open = true;
            }
        };
        for (const auto& s : path) {
            switch (s.op) {
            case draw::Segment::Move:
                if (open) {
                    builder.EndFigure(canvas::Geometry::CanvasFigureLoop::Open);
                }
                start = current = s.p[0];
                builder.BeginFigure(pt(start));
                open = true;
                break;
            case draw::Segment::Line:
                ensure_open();
                builder.AddLine(pt(s.p[0]));
                current = s.p[0];
                break;
            case draw::Segment::Cubic:
                ensure_open();
                builder.AddCubicBezier(pt(s.p[0]), pt(s.p[1]), pt(s.p[2]));
                current = s.p[2];
                break;
            case draw::Segment::Close:
                if (open) {
                    builder.EndFigure(canvas::Geometry::CanvasFigureLoop::Closed);
                }
                open = false;
                current = start;
                break;
            }
        }
        if (open) {
            builder.EndFigure(canvas::Geometry::CanvasFigureLoop::Open);
        }
        return canvas::Geometry::CanvasGeometry::CreatePath(builder);
    }

    void draw_path(canvas::CanvasDrawingSession const& ds, const draw::Item& item)
    {
        if (item.path.empty()) {
            return;
        }
        const draw::Paint& p = item.paint;
        auto geom = geometry(ds, item.path, p.even_odd);
        if (p.fill) {
            ds.FillGeometry(geom, colour(*p.fill, p.fill_alpha));
        }
        if (p.stroke && p.stroke_width > 0) {
            canvas::Geometry::CanvasStrokeStyle style;
            auto cap = p.cap == draw::LineCap::Round ? canvas::Geometry::CanvasCapStyle::Round
                : p.cap == draw::LineCap::Square     ? canvas::Geometry::CanvasCapStyle::Square
                                                     : canvas::Geometry::CanvasCapStyle::Flat;
            style.StartCap(cap);
            style.EndCap(cap);
            style.DashCap(cap);
            style.LineJoin(p.join == draw::LineJoin::Round ? canvas::Geometry::CanvasLineJoin::Round
                    : p.join == draw::LineJoin::Bevel      ? canvas::Geometry::CanvasLineJoin::Bevel
                                                      : canvas::Geometry::CanvasLineJoin::Miter);
            style.MiterLimit(float(p.miter));
            if (!p.dash.empty()) {
                // Win2D measures dashes in stroke widths; SVG in user units.
                std::vector<float> dashes;
                for (double d : p.dash) {
                    dashes.push_back(float(d / p.stroke_width));
                }
                style.CustomDashStyle(dashes);
            }
            ds.DrawGeometry(geom, colour(*p.stroke, p.stroke_alpha), float(p.stroke_width), style);
        }
    }

    /// Inter, which layout measures text in, as Win2D loads it from the file installed beside the
    /// app (fonts\Inter.ttc, all four faces in one collection): a file URI and the family. Empty
    /// when the file is missing or its path has a '#'; then "Inter" is looked up among the
    /// installed fonts.
    const winrt::hstring& bundled_inter()
    {
        static const winrt::hstring uri = [] {
            std::wstring exe(MAX_PATH, L'\0');
            for (;;) {
                const DWORD n
                    = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
                if (n == 0) {
                    return winrt::hstring { };
                }
                if (n < exe.size()) {
                    exe.resize(n);
                    break;
                }
                exe.resize(exe.size() * 2);
            }
            std::wstring path = exe.substr(0, exe.find_last_of(L'\\') + 1) + L"fonts\\Inter.ttc";
            if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
                return winrt::hstring { };
            }
            // Win2D fails to load a font file URI whose path has a '#', escaped as %23 or not, and
            // throws on the first text layout: the installed fonts serve then.
            if (path.find(L'#') != std::wstring::npos) {
                return winrt::hstring { };
            }
            // As a URI: forward slashes, and escaped what a URI or FontFamily reads otherwise (a
            // space in "Program Files", a '%', a ',').
            std::wstring out = L"file:///";
            for (wchar_t c : path) {
                if (c == L'\\') {
                    out += L'/';
                } else if (c == L' ') {
                    out += L"%20";
                } else if (c == L'%') {
                    out += L"%25";
                } else if (c == L',') {
                    out += L"%2C"; // FontFamily's list separator
                } else {
                    out += c;
                }
            }
            return winrt::hstring(out + L"#Inter");
        }();
        return uri;
    }

    /// The first concrete family of a CSS font-family list; generic names become Windows fonts, and
    /// Inter the bundled one.
    winrt::hstring family(const std::string& css)
    {
        std::size_t start = 0;
        while (start <= css.size()) {
            std::size_t comma = css.find(',', start);
            if (comma == std::string::npos) {
                comma = css.size();
            }
            std::string f = css.substr(start, comma - start);
            f.erase(0, f.find_first_not_of(" \t\"'"));
            f.erase(f.find_last_not_of(" \t\"'") + 1);
            if (f == "system-ui" || f == "-apple-system" || f == "sans-serif"
                || f == "BlinkMacSystemFont") {
                return L"Segoe UI";
            }
            if (f == "monospace" || f == "ui-monospace") {
                return L"Consolas";
            }
            if (f == "serif") {
                return L"Times New Roman";
            }
            if (_stricmp(f.c_str(), "Inter") == 0 && !bundled_inter().empty()) {
                return bundled_inter();
            }
            if (!f.empty()) {
                return wide(f);
            }
            start = comma + 1;
        }
        return L"Segoe UI";
    }

    void draw_text(canvas::CanvasDrawingSession const& ds, const draw::Text& t)
    {
        canvas::Text::CanvasTextFormat format;
        format.FontFamily(family(t.font_family));
        format.FontSize(float(t.font_size));
        format.FontWeight(t.bold ? winrt::Microsoft::UI::Text::FontWeights::SemiBold()
                                 : winrt::Microsoft::UI::Text::FontWeights::Normal());
        format.WordWrapping(canvas::Text::CanvasWordWrapping::NoWrap);
        canvas::Text::CanvasTextLayout layout(ds, wide(t.content), format, 0.0f, 0.0f);
        // Each run's weight, slant and lines, by its range of UTF-16 code units; a label in one
        // style sets only what the format does not.
        int32_t at = 0;
        for_each_span(
            t, [&](std::string_view run, bool bold, bool italic, bool underline, bool strike) {
                const auto count = static_cast<int32_t>(dd::utf16_length(run));
                if (bold != t.bold) {
                    layout.SetFontWeight(at, count,
                        bold ? winrt::Microsoft::UI::Text::FontWeights::SemiBold()
                             : winrt::Microsoft::UI::Text::FontWeights::Normal());
                }
                if (italic) {
                    layout.SetFontStyle(at, count, winrt::Windows::UI::Text::FontStyle::Italic);
                }
                if (underline) {
                    layout.SetUnderline(at, count, true);
                }
                if (strike) {
                    layout.SetStrikethrough(at, count, true);
                }
                at += count;
            });
        auto lines = layout.LineMetrics();
        if (lines.size() == 0) {
            return;
        }
        double width = layout.LayoutBounds().Width;
        double ascent = lines[0].Baseline;
        double descent = lines[0].Height - lines[0].Baseline;
        double x = t.x, baseline = t.y;
        if (t.anchor == "middle") {
            x -= width / 2;
        } else if (t.anchor == "end") {
            x -= width;
        }
        if (t.baseline == "central" || t.baseline == "middle") {
            baseline += (ascent - descent) / 2;
        } else if (t.baseline == "hanging" || t.baseline == "text-before-edge") {
            baseline += ascent;
        } else if (t.baseline == "text-after-edge" || t.baseline == "ideographic") {
            baseline -= descent;
        }
        ds.DrawTextLayout(layout, float(x), float(baseline - ascent), colour(t.color, t.alpha));
    }

} // namespace

void paint(canvas::CanvasDrawingSession const& ds, const draw::DisplayList& list)
{
    struct Saved {
        float3x2 transform;
        std::size_t layers;
    };
    float3x2 outer = ds.Transform();
    std::vector<Saved> stack;
    std::vector<canvas::CanvasActiveLayer> layers;
    // Row-vector matrices: the item's transform applies first, then what is already set.
    ds.Transform(to_matrix(list.root) * outer);
    for (const auto& item : list.items) {
        switch (item.kind) {
        case draw::Item::Save:
            stack.push_back({ ds.Transform(), layers.size() });
            break;
        case draw::Item::Restore:
            if (!stack.empty()) {
                while (layers.size() > stack.back().layers) {
                    layers.back().Close();
                    layers.pop_back();
                }
                ds.Transform(stack.back().transform);
                stack.pop_back();
            }
            break;
        case draw::Item::Transform:
            ds.Transform(to_matrix(item.matrix) * ds.Transform());
            break;
        case draw::Item::Clip:
            layers.push_back(ds.CreateLayer(1.0f,
                winrt::Windows::Foundation::Rect { float(item.rect[0]), float(item.rect[1]),
                    float(item.rect[2]), float(item.rect[3]) }));
            break;
        case draw::Item::Path:
            draw_path(ds, item);
            break;
        case draw::Item::Label:
            draw_text(ds, item.text);
            break;
        }
    }
    while (!layers.empty()) {
        layers.back().Close();
        layers.pop_back();
    }
    ds.Transform(outer);
}

} // namespace dd::winui
