#include "host/diagram.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/export/export.hpp"
#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "host/files.hpp"
#include "host/libraries.hpp"

namespace dd::host {

namespace fs = std::filesystem;

namespace {

    /// A sentence as a list writes it after `owner: ` or `Rules, `: its first letter in lower case.
    [[nodiscard]] std::string lower_first(std::string s)
    {
        if (!s.empty()) {
            s[0] = ascii_lower(s[0]);
        }
        return s;
    }

    /// Local include resolution: relative to the including file; never the network. A folder
    /// includes every file under it, depth first with each folder's entries in name order (as
    /// Structurizr reads a folder), leaving out names that start with a dot. Reads no more than one
    /// file or byte past what an import takes: a document may name a disk's root or a device.
    std::optional<std::vector<io::IncludedFile>> include_from_disk(
        const std::string& path, const std::string& from)
    {
        std::error_code ec;
        fs::path target
            = fs::absolute(utf8_path(from).parent_path() / utf8_path(path), ec).lexically_normal();
        if (ec || !fs::exists(target, ec)) {
            return std::nullopt;
        }
        std::vector<std::string> files;
        if (fs::is_directory(target, ec)) {
            std::vector<fs::path> found;
            // Linked folders are not followed (two links back up the tree would never end), and a
            // folder that cannot be read fails the include rather than leaving part of it out.
            fs::recursive_directory_iterator it(target, ec);
            for (; !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
                std::error_code entry_ec;
                std::string name = path_utf8(it->path().filename());
                if (name.empty()) {
                    continue; // a Windows name with no UTF-8 spelling
                }
                if (name[0] == '.') {
                    if (it->is_directory(entry_ec)) {
                        it.disable_recursion_pending();
                    }
                    continue;
                }
                if (it->is_regular_file(entry_ec)) {
                    found.push_back(it->path());
                    if (found.size() > io::kMaxIncludedFiles) {
                        break;
                    }
                }
            }
            if (ec) {
                return std::nullopt; // a partial folder is not the folder
            }
            std::ranges::sort(found); // element by element: `people/u.dsl` before `people-rel.dsl`
            for (const auto& p : found) {
                files.push_back(path_utf8(p));
            }
        } else if (fs::is_regular_file(target, ec)) {
            files.push_back(path_utf8(target));
        } else {
            return std::nullopt;
        }
        std::vector<io::IncludedFile> out;
        std::size_t left = io::kMaxIncludedBytes + 1;
        for (const auto& f : files) {
            auto text = read_file(f, left);
            if (!text) {
                return std::nullopt;
            }
            left -= text->size();
            out.push_back({ f, std::move(*text) });
            if (left == 0) {
                break;
            }
        }
        return out;
    }

} // namespace

std::string format_diagnostic(const dsl::Diagnostic& d)
{
    return std::to_string(d.line) + ":" + std::to_string(d.column) + ": "
        + (d.severity == dsl::Severity::Error ? "error" : "warning") + ": " + d.message;
}

std::optional<io::Format> format_named(std::string_view name)
{
    static const std::map<std::string, io::Format, std::less<>> kFormats {
        { "mermaid", io::Format::Mermaid }, { "plantuml", io::Format::PlantUml },
        { "structurizr", io::Format::Structurizr }, { "drawio", io::Format::Drawio },
        { "bpmn", io::Format::Bpmn }, { "dmn", io::Format::Dmn }, { "cmmn", io::Format::Cmmn }
    };
    auto it = kFormats.find(name);
    return it == kFormats.end() ? std::nullopt : std::optional(it->second);
}

std::string print_imported(const Model& model)
{
    return dsl::print(model, dsl::kImportPrintOptions);
}

Result<io::ImportResult> import_text(std::string_view data, io::Format format,
    const std::string& file, bool keep_geometry, bool keep_drawio_properties)
{
    io::ImportOptions options;
    options.keep_geometry = keep_geometry;
    options.drawio.keep_geometry = keep_geometry;
    options.drawio.keep_properties = keep_drawio_properties;
    options.bpmn.keep_geometry = keep_geometry;
    options.file_name = file;
    if (!file.empty()) {
        options.resolve = [file](const std::string& path, const std::optional<std::string>& from) {
            return include_from_disk(path, from ? *from : file);
        };
    }
    // draw.io stencils draw with the artwork of the drawio-* libraries, as the TypeScript CLI does.
    std::optional<io::DrawioIndex> stencils;
    if (const Json* index = drawio_index()) {
        if (auto parsed = io::DrawioIndex::from_json(*index)) {
            stencils = std::move(*parsed);
        }
    }
    if (stencils) {
        options.drawio.stencils = &*stencils;
    }
    return io::import_diagram(data, format, options);
}

namespace {
    /// What to warn of in the libraries of a document: those not found, and the kinds, shapes,
    /// themes and notations they do not have. `with_errors` adds what is an error in a document's
    /// text, for a model that has none.
    std::vector<std::string> library_warnings(const Model& model,
        const library::Resolution& libraries, const std::vector<library::UnknownReference>& unknown,
        bool with_errors)
    {
        std::vector<std::string> out;
        for (const auto& u : libraries.unresolved) {
            out.push_back(u.message);
        }
        for (const auto& u : unknown) {
            if (u.error && !with_errors) {
                continue; // a diagnostic of the document (analyze)
            }
            out.push_back(u.owner() + ": " + lower_first(u.message()));
        }
        // A model without its source (loaded from JSON) has its facts checked here; `analyze` makes
        // them diagnostics of the document.
        if (with_errors) {
            const auto lookup = libraries.set.lookup();
            const auto bases = libraries.set.kind_bases();
            for (const auto& problem : library::fact_problems(model, lookup, bases)) {
                out.push_back(problem.owner + ": " + lower_first(problem.message));
            }
        }
        // Library themes the document picks or extends.
        std::vector<std::string> refs;
        if (model.theme) {
            refs.push_back(*model.theme);
        }
        for (const auto& v : model.views) {
            if (v.theme) {
                refs.push_back(*v.theme);
            }
        }
        for (const auto& t : model.themes) {
            if (t.base) {
                refs.push_back(*t.base);
            }
        }
        for (const auto& ref : refs) {
            if (auto problem = libraries.set.theme_problem(ref)) {
                out.push_back(lower_first(*problem));
            }
        }
        // Library notations the views pick.
        for (const auto& v : model.views) {
            if (v.notation) {
                if (auto problem = libraries.set.notation_problem(*v.notation)) {
                    out.push_back("view " + v.id + ": " + lower_first(*problem));
                }
            }
        }
        return out;
    }
} // namespace

std::vector<std::string> library_warnings(
    const Model& model, const library::Resolution& libraries, bool with_errors)
{
    return library_warnings(model, libraries,
        library::LibraryCheck(model, libraries.set).unknown_references(), with_errors);
}

std::string hint_warning(std::string_view hint)
{
    return "layout could not honour hint " + std::string(hint);
}

namespace {

    /// `source` parsed, with its libraries from `resolution` and what they could not supply.
    using Resolve = std::function<library::Resolution(const std::vector<LibraryUse>&)>;

    /// `source` parsed with the libraries `resolve` finds for its library imports, asked while it
    /// is parsed (once): `options` says whether lowering got any beyond the built-in ones. `file`
    /// is where it lives, which its imports are read from; empty for a text in no file.
    dsl::ParseResult parse_resolving(std::string_view source, const Resolve& resolve,
        std::optional<library::Resolution>& resolution, bool& options,
        const std::string& file = { })
    {
        options = false;
        dsl::ParseOptions base;
        if (!file.empty()) {
            base.file = file;
            base.imports = import_reader();
        }
        dsl::ParseResult parsed = dsl::parse(
            source,
            [&](const std::vector<LibraryUse>& uses) {
                resolution = resolve(uses);
                auto given = library::parse_options(
                    std::make_shared<const library::LibrarySet>(resolution->set));
                options = given.has_value();
                return given;
            },
            base);
        if (!resolution) {
            resolution = resolve({ }); // no library imports
        }
        return parsed;
    }

    /// Reads a document and checks it against the libraries that `resolve` finds. `file` is where
    /// it is, for its imports.
    Analysis analyze_with(
        std::string_view source, const Resolve& resolve, const std::string& file = { })
    {
        // Read with its libraries on disk, so lowering resolves and checks their facts as it does
        // the built-in libraries'.
        std::optional<library::Resolution> resolution;
        bool options = false;
        dsl::ParseResult parsed = parse_resolving(source, resolve, resolution, options, file);
        Analysis out { std::move(parsed), std::move(*resolution), { }, 0 };
        std::vector<dsl::Diagnostic> added;
        auto add = [&](dsl::Span span, dsl::Severity severity, std::string message) {
            added.push_back(dsl::Diagnostic { span, severity, std::move(message) });
        };
        // A mistake the core would report as an error had the library been built in, where it is
        // written. Less what lowering reported itself (the built-in libraries' element kinds).
        auto unknown
            = library::LibraryCheck(out.parse.model, out.libraries.set).unknown_references();
        std::erase_if(unknown, [&](const library::UnknownReference& u) {
            return dsl::reported_by_parse(out.parse, u);
        });
        for (const auto& u : unknown) {
            if (!u.error) {
                continue;
            }
            // An error is never dropped: one that cannot be placed goes at the start of the
            // document.
            add(dsl::reference_span(out.parse, u).value_or(dsl::Span { }), dsl::Severity::Error,
                u.message());
        }
        // Facts of the kinds of libraries on disk, at their clauses, when lowering did not know
        // those libraries (it checks the built-in libraries' facts itself).
        const auto fact_problems = options
            ? std::vector<library::FactProblem> { }
            : library::LibraryCheck(out.parse.model, out.libraries.set).fact_problems();
        const NameSet in_use = fact_problems.empty() ? NameSet { } : out.parse.model.kinds_in_use();
        for (const auto& problem : fact_problems) {
            if (auto at = dsl::fact_clause_span(
                    out.parse, problem.owner, problem.relationship, problem.fact, problem.value)) {
                auto [severity, message]
                    = dsl::fact_problem_message(source, out.parse, *at, problem, &in_use);
                add(*at, severity, std::move(message));
            }
        }
        library::keep_counted_values(out.parse.model, fact_problems);
        // Into the diagnostics, which are sorted by position: once, however many there are.
        std::ranges::stable_sort(added, { }, [](const dsl::Diagnostic& d) { return d.span.from; });
        dsl::place_diagnostics(added, source);
        dsl::merge_diagnostics(out.parse, std::move(added));
        out.errors = static_cast<int>(std::ranges::count(
            out.parse.diagnostics, dsl::Severity::Error, &dsl::Diagnostic::severity));
        out.library_warnings
            = library_warnings(out.parse.model, out.libraries, unknown, /*with_errors=*/false);
        return out;
    }

} // namespace

Analysis analyze(std::string_view source, const std::string& file)
{
    return analyze_with(
        source, [&](const std::vector<LibraryUse>& uses) { return resolve_for_file(uses, file); },
        file);
}

dsl::ParseResult parse_for_file(std::string_view source, const std::string& file)
{
    std::optional<library::Resolution> resolution;
    bool options = false;
    return parse_resolving(
        source, [&](const std::vector<LibraryUse>& uses) { return resolve_for_file(uses, file); },
        resolution, options, file);
}

Analysis analyze(std::string_view source)
{
    return analyze_with(source, [](const std::vector<LibraryUse>& uses) {
        return library::resolve_uses(uses, { builtin_source() });
    });
}

namespace {

    /// `no view "id" (views: a, b)`.
    std::string no_view_message(const Model& model, std::string_view id)
    {
        std::string list;
        for (const auto& k : model.views.keys()) {
            list += (list.empty() ? "" : ", ") + k;
        }
        return "no view \"" + std::string(id) + "\" (views: " + list + ")";
    }

} // namespace

Result<PreparedView> prepare_view(
    const Model& model, std::string_view view_id, const LibraryArt& library_art, bool in_notation)
{
    if (!model.views.contains(view_id)) {
        return Error { no_view_message(model, view_id) };
    }
    auto view = resolve_view(model, view_id, kind_bases(library_art.kinds));
    if (!view) {
        return view.error();
    }
    if (!in_notation) {
        view->view.notation.reset();
    }
    LibraryArt art = notation_art(library_art, view->view.notation);
    draw_in_notation(*view, art);
    Theme theme = theme_for(*view, art.themes);
    Measure measure = create_measure(theme, art.shapes, art.kinds);
    return PreparedView { std::move(*view), std::move(theme), std::move(measure) };
}

Result<LaidOut> layout_view(const Model& model, std::string_view view_id,
    const LibraryArt& library_art, bool in_notation, bool turned)
{
    auto prepared = prepare_view(model, view_id, library_art, in_notation);
    if (!prepared) {
        return prepared.error();
    }
    if (!turned) {
        drop_turns(prepared->view.view);
    }
    auto geometry = layout(prepared->view, prepared->measure);
    if (!geometry) {
        return geometry.error();
    }
    return LaidOut { std::move(prepared->view), std::move(prepared->theme), std::move(*geometry) };
}

Result<RenderedView> render_view(
    const Model& model, std::string_view view_id, const LibraryArt& library_art)
{
    auto laid = layout_view(model, view_id, library_art);
    if (!laid) {
        return laid.error();
    }
    LibraryArt art = notation_art(library_art, laid->view.view.notation);
    RenderedView out;
    for (const auto& hint : laid->geometry.ignored_hints) {
        out.ignored_hints.push_back(to_json(hint).dump());
    }
    RenderOptions options;
    options.shapes = art.shapes;
    options.kinds = art.kinds;
    options.relationships = art.relationships;
    options.line_notations = art.line_notations;
    options.kind_facts = art.kind_facts;
    options.relationship_ends = art.relationship_ends;
    options.theme = &laid->theme;
    out.svg = render_svg(laid->view, laid->geometry, options);
    return out;
}

std::variant<Exported, ExportError> export_diagram(
    const Model& model, ExportFormat format, const ExportOptions& options, const LibraryArt& art)
{
    using Kind = ExportError::Kind;
    if (options.view && !model.views.contains(*options.view)) {
        return ExportError { Kind::NotFound, no_view_message(model, *options.view) };
    }

    if (format == ExportFormat::Drawio || format == ExportFormat::Bpmn) {
        std::vector<io::DrawioPage> pages;
        std::vector<std::string> notes;
        std::vector<std::string> ids
            = options.view ? std::vector<std::string> { *options.view } : model.views.keys();
        for (const auto& id : ids) {
            // The export writes the model's elements and lines: a notation that draws others
            // (Chen's diamonds) is written in the library's own drawing, and the export says so.
            const View* view = model.views.find(id);
            const bool own_drawing = view && notation_redraws(art, view->notation);
            if (own_drawing && format == ExportFormat::Bpmn) { // export_drawio notes its own
                notes.push_back(io::own_drawing_note(*view));
            }
            auto laid = layout_view(model, id, art, !own_drawing, false); // written upright
            if (!laid) {
                return ExportError { Kind::Failed, laid.error().message };
            }
            pages.push_back({ id, std::move(laid->geometry.nodes), std::move(laid->geometry.edges),
                std::move(laid->geometry.lanes), own_drawing, std::move(laid->geometry.sequence),
                std::move(laid->geometry.decorations) });
        }
        std::string text = format == ExportFormat::Bpmn
            ? io::export_bpmn(model, pages)
            : io::export_drawio(model, pages, art, &notes);
        return Exported { std::move(text), { }, std::move(notes) };
    }

    std::unique_ptr<exporting::Rasterizer> rasterizer;
    std::unique_ptr<exporting::PdfWriter> pdf_writer;
    if (auto invalid = check_export_options(format, options)) {
        return *invalid;
    }
    if (format == ExportFormat::Png) {
        rasterizer = exporting::make_rasterizer();
        if (!rasterizer) {
            return ExportError { Kind::Unsupported, "this build has no PNG backend" };
        }
    } else if (format == ExportFormat::Pdf) {
        pdf_writer = exporting::make_pdf_writer();
        if (!pdf_writer) {
            return ExportError { Kind::Unsupported, "this build has no PDF backend" };
        }
    }

    if (model.views.keys().empty()) {
        return ExportError { Kind::NotFound, no_view_message(model, "") };
    }
    const std::string id = options.view ? *options.view : model.views.keys().front();
    auto rendered = render_view(model, id, art);
    if (!rendered) {
        return ExportError { Kind::Failed, rendered.error().message };
    }
    Exported out { std::move(rendered->svg), std::move(rendered->ignored_hints), { } };
    if (format == ExportFormat::Svg) {
        return out;
    }
    Result<std::string> bytes = rasterizer
        ? rasterizer->png(out.bytes, { options.scale, options.background })
        : pdf_writer->pdf(out.bytes);
    if (!bytes) {
        return ExportError { Kind::Failed, bytes.error().message };
    }
    out.bytes = std::move(*bytes);
    return out;
}

std::optional<ExportError> check_export_options(ExportFormat format, const ExportOptions& options)
{
    using Kind = ExportError::Kind;
    if (format != ExportFormat::Png) {
        return std::nullopt;
    }
    if (!std::isfinite(options.scale) || options.scale <= 0 || options.scale > kMaxPngScale) {
        return ExportError { Kind::InvalidArgument,
            "the PNG scale must be above 0 and at most " + js_number_string(kMaxPngScale) };
    }
    if (options.background) {
        if (auto colour = exporting::parse_png_background(*options.background); !colour) {
            return ExportError { Kind::InvalidArgument, colour.error().message };
        }
    }
    return std::nullopt;
}

std::optional<ExportFormat> export_format_named(std::string_view name)
{
    if (name == "svg") {
        return ExportFormat::Svg;
    }
    if (name == "png") {
        return ExportFormat::Png;
    }
    if (name == "pdf") {
        return ExportFormat::Pdf;
    }
    if (name == "drawio") {
        return ExportFormat::Drawio;
    }
    if (name == "bpmn") {
        return ExportFormat::Bpmn;
    }
    return std::nullopt;
}

library::Resolution resolve_for_model(const Model& model, const std::string& file)
{
    return resolve_for_file(model.libraries.value_or(std::vector<LibraryUse> { }), file);
}

std::string removed_properties_text(std::size_t removed)
{
    return removed == 0 ? "no import properties to remove"
                        : "removed " + std::to_string(removed)
            + (removed == 1 ? " import property" : " import properties");
}

} // namespace dd::host
