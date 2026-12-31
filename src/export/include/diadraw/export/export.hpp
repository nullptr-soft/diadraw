#pragma once

// PNG and PDF export of rendered diagrams (the SVG `render_svg` writes), for the native hosts
// and, PDF only, the WebAssembly module.
//
// Both formats sit behind small interfaces, so a backend can be replaced without touching callers:
// a backend is one source file that implements `Rasterizer` or `PdfWriter` and its factory, chosen
// at build time with the CMake options DIADRAW_PNG_BACKEND and DIADRAW_PDF_BACKEND.
//
//   - PNG: `lunasvg` (MIT; SVG rasteriser on plutovg, system fonts), or `none`.
//   - PDF: `builtin`, a vector writer for the SVG DiaDraw renders (shapes, paths, markers, nested
//     drawings, text in Inter, embedded, when the host gives its font file, else in the standard
//     Helvetica faces), or `none`.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/result.hpp"

namespace dd::exporting {

/// The `width` and `height` attributes of a rendered DiaDraw SVG.
struct SvgSize {
    double width = 0;
    double height = 0;
};
/// The size an SVG says it has: the first `width` and the first `height` of an `<svg` tag that are
/// plain numbers in double quotes. It fails when either is missing, has a unit or is not above
/// zero.
Result<SvgSize> svg_size(std::string_view svg);

struct PngOptions {
    /// Pixel density; 2 gives a sharp image on high-DPI screens.
    double scale = 2;
    /// A colour behind the drawing, `#rgb` or `#rrggbb`; transparent when unset.
    std::optional<std::string> background;
};

/// The largest width or height, in pixels, a PNG may have.
inline constexpr int kMaxPngSide = 16384;
/// The most pixels a PNG may have (a 1 GB bitmap while it is drawn; plutovg sizes its buffer in
/// int arithmetic, which this keeps well inside). With today's side limit it is the side that
/// binds; this guards the total if `kMaxPngSide` grows.
inline constexpr double kMaxPngPixels = 1 << 28;

/// The PNG's pixel size for an SVG of `size` at `scale`; fails for a size or scale that is not a
/// positive finite number, an image smaller than a pixel, or one over `kMaxPngSide` on a side or
/// `kMaxPngPixels` in all.
Result<std::pair<int, int>> png_pixels(const SvgSize& size, double scale);

/// `#rgb` or `#rrggbb` as 0xRRGGBBAA, opaque; fails for anything else.
Result<std::uint32_t> parse_png_background(std::string_view colour);

class Rasterizer {
public:
    virtual ~Rasterizer() = default;
    [[nodiscard]] virtual std::string name() const = 0;
    /// The PNG file bytes.
    [[nodiscard]] virtual Result<std::string> png(
        std::string_view svg, const PngOptions& options) const = 0;
};

/// The widest or highest a picture in a PDF may be, in pixels.
inline constexpr std::uint32_t kMaxPdfPictureSide = 4096;
/// The most pixels all the pictures of a PDF may have together: up to 128 MB in the file when they
/// do not compress. The WebAssembly module holds them in memory it never gives back.
inline constexpr std::uint64_t kMaxPdfPicturePixels = 1U << 25;

/// Something a PDF writer cannot draw as it looks: library art with a gradient, a filter or an
/// image, or a label in a font the document has not (Chinese, Arabic, emoji, a `fontFamily`). A
/// host that has an SVG renderer and the system's fonts draws it.
struct PdfPicture {
    /// An SVG document of its own.
    std::string svg;
    /// Its size in SVG units.
    double width = 0, height = 0;
};

/// A PDF being written, a page for each diagram. Add the pages, give the pictures if the host can
/// draw them, then take the file.
class PdfDocument {
public:
    PdfDocument() = default;
    PdfDocument(const PdfDocument&) = delete;
    PdfDocument& operator=(const PdfDocument&) = delete;
    PdfDocument(PdfDocument&&) = delete;
    PdfDocument& operator=(PdfDocument&&) = delete;
    virtual ~PdfDocument() = default;

    /// A page the size of the diagram `svg`. The error is why it cannot be read.
    [[nodiscard]] virtual std::optional<Error> add_page(std::string_view svg) = 0;
    /// What the pages added so far need pictures of, each once however often it is drawn.
    [[nodiscard]] virtual const std::vector<PdfPicture>& pictures() const = 0;
    /// The pixels to an SVG unit to draw every picture at: 4, which is 288 to the inch, or less
    /// where that would pass a limit above. Ask once all pages are added.
    [[nodiscard]] virtual double picture_scale(std::size_t index) const = 0;
    /// Gives picture `index` as `width` × `height` pixels, four bytes each: red, green, blue and
    /// alpha, not premultiplied. Without it the writer draws the nearest it can. The error is why
    /// the pixels cannot be that picture.
    [[nodiscard]] virtual std::optional<Error> set_picture(
        std::size_t index, std::uint32_t width, std::uint32_t height, std::string_view rgba) = 0;
    /// The file's bytes. Fails without a page.
    [[nodiscard]] virtual Result<std::string> file() const = 0;
};

class PdfWriter {
public:
    virtual ~PdfWriter() = default;
    [[nodiscard]] virtual std::string name() const = 0;
    /// An empty document. `inter` is a font collection of Inter's Regular, SemiBold, Italic and
    /// SemiBold Italic, in that order (assets/fonts/Inter.ttc), whose glyphs it embeds; with none,
    /// text is in Helvetica, and a character Helvetica lacks is a question mark.
    [[nodiscard]] virtual Result<std::unique_ptr<PdfDocument>> document(std::string inter) const
        = 0;
    /// A one-page PDF the size of the diagram.
    [[nodiscard]] virtual Result<std::string> pdf(std::string_view svg) const = 0;
};

/// The PNG backend this build was configured with; nullptr when it has none.
std::unique_ptr<Rasterizer> make_rasterizer();
/// The PDF backend this build was configured with; nullptr when it has none.
std::unique_ptr<PdfWriter> make_pdf_writer();

} // namespace dd::exporting
