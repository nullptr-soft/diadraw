#pragma once

// draw.io / diagrams.net import, a port of packages/import/src/drawio.ts and drawio-shapes.ts.

#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/io/builder.hpp"
#include "diadraw/io/codec.hpp"
#include "diadraw/layout/types.hpp"
#include "diadraw/render/svg.hpp"

namespace dd::io {

/// Set to "1" on an element the draw.io importer made up for something draw.io draws as part of
/// another shape (an event sub-process's start event): the draw.io export leaves it out.
inline constexpr std::string_view kDrawioDerivedProperty = "drawio.derived";

/// The index of draw.io's stencil sets shipped as `drawio-*` libraries
/// (packages/library/drawio/index.json.gz): style name → library and shape.
struct DrawioIndex {
    struct Set {
        std::string name;
        std::string version;
    };
    std::vector<Set> sets;
    /// Lowercase draw.io style name → (index into `sets`, shape id).
    std::map<std::string, std::pair<std::size_t, std::string>, std::less<>> styles;

    /// Reads the index from the JSON that comes with draw.io's stencil sets.
    static Result<DrawioIndex> from_json(const Json& json);
};

struct DrawioOptions {
    /// Keep the drawing's positions, sizes and routes (a fixed-layout view per page); else lay out.
    bool keep_geometry = true;
    /// Draw stencils with the artwork of the `drawio-*` libraries, when an index is given.
    const DrawioIndex* stencils = nullptr;
    /// The most bytes one import may decompress: the file itself (`.drawio.svg`, `.drawio.png`)
    /// and its compressed pages together. Pages past it are dropped with a message; a file that
    /// passes it alone imports nothing and says why.
    std::size_t max_inflated = kMaxInflatedSize;
    /// Keep the draw.io properties (`drawio.id`, `drawio.style`…) the export reads back (the cell's
    /// id, draw.io's own style string, HTML label, layer, anchors and the like). Off, every one
    /// goes; the cell's own data stays. Its look is the drawio theme's either way; only a C4
    /// palette cell's type line still reads `drawio.style` (io::from_c4_palette).
    bool keep_properties = true;
};

/// Takes the `drawio.*` properties off every element and line.
void drop_drawio_properties(Model& model);

/// The draw.io XML in a file of any supported form (plain, compressed, `.drawio.svg`,
/// `.drawio.png`), or the reason there is none.
struct DrawioFile {
    std::optional<std::string> xml;
    std::optional<std::string> problem;
    /// Bytes decompressed to get `xml` (0 for a plain file), which count against the import's
    /// budget (`DrawioOptions::max_inflated`).
    std::size_t inflated = 0;
};
/// `limit` caps what a `.drawio.svg` or `.drawio.png` may decompress to.
DrawioFile read_drawio_file(std::string_view bytes, std::size_t limit = kMaxInflatedSize);

/// A compressed page: base64 of raw deflate of the URI-encoded XML. An error when it is not one,
/// or when it decompresses to more than `limit` bytes (see `is_too_large`). `inflated`, when
/// given, receives the decompressed size before URI decoding (written only on success).
Result<std::string> inflate_page(
    std::string_view text, std::size_t limit = kMaxInflatedSize, std::size_t* inflated = nullptr);

/// HTML labels to text: line breaks and blocks become newlines, tags go, entities decode.
std::string html_to_text(std::string_view html);

/// draw.io's fontStyle bits (bold 1, italic 2, underline 4, strike-through 8) of each line
/// html_to_text gives for `html`: `base` (the cell's fontStyle) with the bits of the
/// `<b>`/`<strong>`, `<i>`/`<em>`, `<u>` and `<s>`/`<strike>`/`<del>` elements around all of the
/// line's text. Empty when the lines cannot be matched up.
std::vector<int> html_line_font_styles(std::string_view html, int base);

/// A run of `count` code points of a label in the fontStyle bits `bits`.
struct FontRun {
    std::size_t count = 0;
    int bits = 0;
    friend bool operator==(const FontRun&, const FontRun&) = default;
};

/// The text html_to_text gives for `html` as runs of code points in one fontStyle (a line break is
/// one code point, in the style of the run before it): `base` with the bits of the font elements
/// around each. Empty when the text cannot be matched up.
std::vector<FontRun> html_font_runs(std::string_view html, int base);

struct ShapeInfo {
    std::string base;
    std::string kind;
    /// The draw.io shape name, when there was one.
    std::optional<std::string> name;
    /// The name was not recognised and `base` is a guess.
    bool unknown = false;
    /// A library stencil (icon), drawn as a plain icon box unless artwork is found.
    bool stencil = false;
};

/// Maps a parsed draw.io style (bare names, key=value pairs) to the nearest base shape and kind.
ShapeInfo shape_for(const std::vector<std::string>& names,
    const std::vector<std::pair<std::string, std::string>>& values);

/// Style keys DiaDraw understands or deliberately passes through; others are reported.
bool is_known_style_key(std::string_view key);

/// Whether an element imported from draw.io was read from draw.io's C4 palette into a C4 kind: its
/// name and classifiers are the model's, so it is drawn and exported as any C4 element (its type
/// line, the palette's cell). It kept no `c4Type` (a label of its own keeps it), and it is a c4
/// library kind (`c4_library_kind`) or its `drawio.style` is the palette's (`metaEdit=1`), not a
/// swimlane. `metaEdit=1` is any draw.io cell's "Edit Data" too, which is accepted: such a cell
/// without C4 data is rare. See docs/decisions/drawios-c4-palette-is-read-as-the-c4-kinds.md.
bool from_c4_palette(const Properties& properties, bool c4_library_kind);

/// Reads a draw.io file, plain or compressed: each page becomes a view.
ImportResult import_drawio(std::string_view bytes, const DrawioOptions& options = { });

/// One page to export: a view and its layout.
struct DrawioPage {
    ViewId view;
    OrderedMap<Box> nodes;
    OrderedMap<EdgeRoute> edges;
    /// The lanes the layout placed (Geometry::lanes): whether each has its name down its side. A
    /// lane's orientation is the layout's, whatever its kind's style says.
    std::map<std::string, bool, std::less<>> lanes = { };
    /// Drawn in its libraries' own drawing, whatever its view's `notation`: one that draws other
    /// elements and lines than the model's (draw_in_notation) cannot be written as the model's.
    bool own_drawing = false;
    /// A view of a scenario (Geometry::sequence): its lifelines, bars, messages, destructions,
    /// frames, notes and refs, written as draw.io draws a UML sequence diagram.
    std::optional<SequenceGeometry> sequence = { };
    /// Where the view's notes, texts and boxes landed (Geometry::decorations), written as draw.io
    /// cells: a box behind the elements, a note (with its dashed line to the element it is
    /// attached to) and a text above them. A legend is left out, since draw.io has no shape that
    /// lists what a page draws. A scenario's view (with `sequence`) is written without them, since
    /// the import would no longer read it back as the scenario.
    std::vector<DecorationGeometry> decorations = { };
};

/// Exports views as a draw.io file, one page per view (a port of drawio-export.ts). Elements and
/// relationships that came from draw.io get their original style, label HTML, custom data and
/// cell id back, so a draw.io → DiaDraw → draw.io round trip keeps what DiaDraw does not use.
/// Each page draws its view's `notation` (see notation_art), unless it is drawn in its libraries'
/// own drawing (DrawioPage::own_drawing).
/// Kinds draw with their notation: async's dash, a declared kind's style and, through `art`, a
/// library kind's outline and style (a UML final node's ring) and a library relationship kind's.
/// `notes`, if given, gets a sentence for each thing the file leaves out that a reader would miss,
/// for the host to show: a view written in its library's own drawing (own_drawing_note), and the
/// interfaces listed by a component that holds other elements.
std::string export_drawio(const Model& model, const std::vector<DrawioPage>& pages,
    const LibraryArt& art = { }, std::vector<std::string>* notes = nullptr);

/// The note for a view an export writes without its `notation` (DrawioPage::own_drawing).
[[nodiscard]] std::string own_drawing_note(const View& view);

} // namespace dd::io
