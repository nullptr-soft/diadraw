#pragma once

// Checking and rendering a document the way the `diadraw` command line does, for every host that
// works on files outside an editor: the CLI's `check` and `render`, its MCP server
// (host/mcp.hpp), the C ABI, the Python package (bindings/python) and the Node.js addon
// (bindings/node). Libraries resolve offline, as in host/libraries.hpp.

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "diadraw/base/result.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/layout/types.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/render/svg.hpp"

namespace dd::host {

/// A parsed document with its libraries.
struct Analysis {
    dsl::ParseResult parse;
    library::Resolution libraries;
    /// What the libraries could not supply: unresolved library imports, unknown library kinds,
    /// shapes and themes. Messages only, without a file or a severity (they are all warnings). A
    /// built-in library's unknown kind is not here: `parse` reports it, where it is written.
    std::vector<std::string> library_warnings;
    /// Diagnostics of severity error in `parse`.
    int errors = 0;
};

/// `line:column: error|warning: message`, without a newline.
[[nodiscard]] std::string format_diagnostic(const dsl::Diagnostic& d);

/// Parses `source` and resolves its libraries for `file` (whose folder is where the lockfile is
/// looked for; it need not exist).
[[nodiscard]] Analysis analyze(std::string_view source, const std::string& file);

/// Parses `source` of a document that is not in a file: its libraries resolve from the built-in
/// ones and draw.io's stencil sets only (no lockfile, no cache).
[[nodiscard]] Analysis analyze(std::string_view source);

/// `source` parsed as `analyze` reads it: with the libraries it uses resolved offline for `file`,
/// so the facts of a library on disk are read as facts.
[[nodiscard]] dsl::ParseResult parse_for_file(std::string_view source, const std::string& file);

/// A view made ready to lay out as every host draws it: resolved with the libraries' kinds, drawn
/// in its notation, with its theme and the measure that goes with them.
struct PreparedView {
    ResolvedView view;
    Theme theme;
    Measure measure;
};

/// Resolves view `view_id` of `model` and prepares it as layout_view does before it lays it out.
/// Without `in_notation`, as its libraries' own drawing. An unknown view's error lists the views.
[[nodiscard]] Result<PreparedView> prepare_view(
    const Model& model, std::string_view view_id, const LibraryArt& art, bool in_notation = true);

/// One view resolved and laid out with the theme it draws in.
struct LaidOut {
    ResolvedView view;
    Theme theme;
    Geometry geometry;
};

/// Resolves and lays out view `view_id` of `model` with the libraries' measure and theme. An
/// unknown view's error lists the views there are. Without `in_notation`, the view is drawn in
/// its libraries' own drawing, whatever its `notation` (the draw.io export of a notation that
/// changes which elements and lines there are). Without `turned`, its elements are upright,
/// whatever it rotates (drop_turns).
[[nodiscard]] Result<LaidOut> layout_view(const Model& model, std::string_view view_id,
    const LibraryArt& art, bool in_notation = true, bool turned = true);

/// One view laid out and drawn as SVG.
struct RenderedView {
    std::string svg;
    /// Layout hints the layout could not honour, each as its JSON.
    std::vector<std::string> ignored_hints;
};

/// Renders view `view_id` of `model` (which should already have a default view, see
/// `with_default_view`). An unknown view's error lists the views there are.
[[nodiscard]] Result<RenderedView> render_view(
    const Model& model, std::string_view view_id, const LibraryArt& art);

/// What `export_diagram` writes.
enum class ExportFormat { Svg, Png, Pdf, Drawio, Bpmn };

/// The largest PNG scale `export_diagram` takes.
inline constexpr double kMaxPngScale = 8;

struct ExportOptions {
    /// The view to draw. SVG, PNG and PDF draw the first view without one; draw.io and BPMN write
    /// every view.
    std::optional<std::string> view;
    /// PNG pixel density, above 0 and at most `kMaxPngScale`.
    double scale = 2;
    /// PNG background, `#rgb` or `#rrggbb`; transparent without one. Other formats ignore it.
    std::optional<std::string> background;
};

/// A file's bytes, with the layout hints that could not be honoured (SVG, PNG and PDF).
struct Exported {
    std::string bytes;
    std::vector<std::string> ignored_hints;
    /// What the export wrote otherwise than the view draws: a draw.io page in the library's own
    /// drawing, as its notation draws other elements and lines than the model's.
    std::vector<std::string> notes;
};

struct ExportError {
    enum class Kind { InvalidArgument, NotFound, Unsupported, Failed };
    Kind kind = Kind::Failed;
    std::string message;
};

/// Lays out and writes views of `model` (which should already have a default view, see
/// `with_default_view`) as the `diadraw render` command does. Fails with `NotFound` for an unknown
/// view, `Unsupported` when the build has no backend for the format and `InvalidArgument` for a
/// PNG scale out of range or a PNG background that is not a colour.
[[nodiscard]] std::variant<Exported, ExportError> export_diagram(
    const Model& model, ExportFormat format, const ExportOptions& options, const LibraryArt& art);

/// The options `export_diagram` would refuse for `format` before drawing anything (a PNG scale
/// out of range, a PNG background that is not a colour), as an `InvalidArgument` error; bindings
/// check them before loading a document.
[[nodiscard]] std::optional<ExportError> check_export_options(
    ExportFormat format, const ExportOptions& options);

/// The export format called `name`: `svg`, `png`, `pdf`, `drawio` or `bpmn`.
[[nodiscard]] std::optional<ExportFormat> export_format_named(std::string_view name);

/// The libraries `model` uses, resolved offline for `file` as `analyze` resolves a source's.
[[nodiscard]] library::Resolution resolve_for_model(const Model& model, const std::string& file);

/// What `libraries` could not supply for `model`: unresolved library imports, unknown library
/// kinds, shapes and themes. With `with_errors`, for a model without its source (loaded from JSON),
/// it also lists the mistakes a source reports as errors; `analyze` passes false, having made them
/// diagnostics.
[[nodiscard]] std::vector<std::string> library_warnings(
    const Model& model, const library::Resolution& libraries, bool with_errors = true);

/// The warning for a layout hint the layout could not honour (`Exported::ignored_hints`), worded
/// the same in every host.
[[nodiscard]] std::string hint_warning(std::string_view hint);

/// The import format called `name`: `mermaid`, `plantuml`, `structurizr`, `drawio`, `bpmn`,
/// `dmn` or `cmmn`.
[[nodiscard]] std::optional<io::Format> format_named(std::string_view name);

/// Imports a diagram in another format. Includes resolve on disk relative to `file` (never the
/// network); with `file` empty, includes are not read at all and the importer reports them.
/// draw.io stencils draw with the artwork of the drawio-* libraries.
/// `keep_geometry` keeps the positions of formats that have them; `keep_drawio_properties` off
/// leaves out the `drawio.*` properties (io::DrawioOptions::keep_properties).
[[nodiscard]] Result<io::ImportResult> import_text(std::string_view data, io::Format format,
    const std::string& file, bool keep_geometry, bool keep_drawio_properties = true);

/// An import's model as DiaDraw text: the printer's canonical order, with the style blocks
/// written last, after the model and its views (dsl::PrintOptions::styles_last).
[[nodiscard]] std::string print_imported(const Model& model);

/// What removing the import properties did (dsl::remove_import_properties), as the command line
/// and the MCP server say it: `removed 3 import properties`.
[[nodiscard]] std::string removed_properties_text(std::size_t removed);

} // namespace dd::host
