// embind bindings: the `@diadraw/wasm` surface.
//
// Structured values cross as JSON strings for now, in the same shape as the TypeScript objects, so
// the existing TypeScript types describe them. Scenes and geometry will cross as typed arrays once
// they exist, since those are large and drawn every frame. The Session class is bound in
// session_bindings.cpp, and the gesture scripts in script.cpp. A PDF, its font and its pictures
// cross as bytes.

#include <emscripten/bind.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "bindings_detail.hpp"
#include "diadraw/base/color.hpp"
#include "diadraw/base/json.hpp"
#include "diadraw/canvas/guides.hpp"
#include "diadraw/diadraw.h"
#include "diadraw/dsl/format.hpp"
#include "diadraw/dsl/import_properties.hpp"
#include "diadraw/dsl/json.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/export/export.hpp"
#include "diadraw/io/drawio_stencil.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/layout/json.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/disk.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/lsp/server.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/render/svg.hpp"

namespace {

using dd::wasm::detail::added_libraries;
using dd::wasm::detail::disk_import_reader;
using dd::wasm::detail::error_json;
using dd::wasm::detail::pages_to_json;

std::string version() { return dd_version(); }

dd::library::Resolution resolve_libraries(const dd::Model& model);

/// `source` parsed with the libraries it uses that were added (addLibrary), so their facts are
/// read as facts.
dd::dsl::ParseResult parse_with_libraries(
    const std::string& source, const dd::dsl::ParseOptions& base = { })
{
    // Asked once its library imports are read (only when it has any): one parse either way.
    return dd::dsl::parse(
        source,
        [](const std::vector<dd::LibraryUse>& uses) {
            dd::Model model;
            model.libraries = uses;
            return dd::library::parse_options(
                std::make_shared<const dd::library::LibrarySet>(resolve_libraries(model).set));
        },
        base);
}

/// `parse(source)`: `{ model, diagnostics, sourceMap, operations }` with UTF-16 offsets.
std::string parse(const std::string& source)
{
    dd::dsl::ParseOptions options;
    options.keep_operations = true;
    return dd::dsl::to_json(parse_with_libraries(source, options), source).dump();
}

/// `print(modelJson)`: canonical source, or `{"error": …}` JSON when the model is malformed.
std::string print(const std::string& model_json)
{
    auto json = dd::Json::parse(model_json);
    if (!json) {
        return error_json(json.error().message);
    }
    auto model = dd::model_from_json(*json);
    if (!model) {
        return error_json(model.error().message);
    }
    return dd::dsl::print(*model);
}

/// `updateSource(source, operationJson)`: `{ source, edits, model, minimal, diagnostics }`.
std::string update_source(const std::string& source, const std::string& operation_json)
{
    auto json = dd::Json::parse(operation_json);
    if (!json) {
        return error_json(json.error().message);
    }
    auto op = dd::operation_from_json(*json);
    if (!op) {
        return error_json(op.error().message);
    }
    const dd::dsl::ParseResult parsed = parse_with_libraries(source);
    auto update = dd::dsl::update_source(source, *op, &parsed);
    if (!update) {
        return error_json(update.error().message);
    }
    return dd::dsl::to_json(*update, source).dump();
}

// ── Libraries ─────────────────────────────────────────────────────────────────────────────────

/// The added bundles as a source that sees bundles added later too.
dd::library::LibrarySource added_source()
{
    dd::library::LibrarySource s;
    s.versions = [](const std::string& name) {
        return dd::library::memory_source(added_libraries()).versions(name);
    };
    s.load = [](const std::string& name, const std::string& version) {
        return dd::library::memory_source(added_libraries()).load(name, version);
    };
    return s;
}

// ── The host's file system ────────────────────────────────────────────────────────────────────

/// A file system the JavaScript host provides (Node's fs in the VS Code extension), for libraries
/// on disk: `{ read(path) → Uint8Array | undefined, list(dir) → string[], join(dir, name),
/// parent(path), env(name) → string | undefined }`.
class JsFileSystem final : public dd::library::FileSystem {
public:
    /// `host` is the JavaScript object with the functions that read files.
    explicit JsFileSystem(emscripten::val host)
        : host_(std::move(host))
    {
    }

    std::optional<std::string> read(const std::string& path) const override
    {
        emscripten::val bytes = host_.call<emscripten::val>("read", path);
        if (bytes.isUndefined() || bytes.isNull()) {
            return std::nullopt;
        }
        if (bytes.isString()) {
            return bytes.as<std::string>();
        }
        std::string out(bytes["length"].as<std::size_t>(), '\0');
        emscripten::val(
            emscripten::typed_memory_view(out.size(), reinterpret_cast<std::uint8_t*>(out.data())))
            .call<void>("set", bytes);
        return out;
    }
    std::vector<std::string> list(const std::string& dir) const override
    {
        emscripten::val names = host_.call<emscripten::val>("list", dir);
        std::vector<std::string> out;
        if (names.isUndefined() || names.isNull()) {
            return out;
        }
        for (unsigned i = 0, n = names["length"].as<unsigned>(); i < n; ++i) {
            out.push_back(names[i].as<std::string>());
        }
        return out;
    }
    std::string join(const std::string& dir, const std::string& name) const override
    {
        return host_.call<std::string>("join", dir, name);
    }
    std::string parent(const std::string& path) const override
    {
        return host_.call<std::string>("parent", path);
    }
    std::string env(const std::string& name) const override
    {
        emscripten::val v = host_.call<emscripten::val>("env", name);
        return v.isString() ? v.as<std::string>() : "";
    }

private:
    emscripten::val host_;
};

/// The libraries on disk, or null until the host gives a file system (setFileSystem), which a
/// browser does not.
std::shared_ptr<const dd::library::DiskLibraries>& disk()
{
    static std::shared_ptr<const dd::library::DiskLibraries> libraries;
    return libraries;
}

/// `setFileSystem(host, drawioDir)`: libraries on disk (lockfile, cache, draw.io sets) for the
/// language server and sessions of saved files; `setFileSystem(undefined, "")` forgets it.
void set_file_system(emscripten::val host, const std::string& drawio_dir)
{
    if (host.isUndefined() || host.isNull()) {
        disk().reset();
    } else {
        disk() = std::make_shared<dd::library::DiskLibraries>(
            std::make_shared<JsFileSystem>(std::move(host)), drawio_dir);
    }
}

/// The libraries a model uses, resolved against the added bundles and the built-in ones.
dd::library::Resolution resolve_libraries(const dd::Model& model)
{
    std::vector<dd::library::LibrarySource> sources { dd::library::memory_source(added_libraries()),
        dd::library::builtin_source() };
    return dd::library::resolve_uses(
        model.libraries.value_or(std::vector<dd::LibraryUse> { }), sources);
}

/// `addLibrary(bundleJson)`: makes a built library available to documents; `{}` or `{ error }`.
std::string add_library(const std::string& bundle_json)
{
    auto bundle = dd::library::parse_bundle(bundle_json);
    if (!bundle) {
        return error_json("Not a DiaDraw library");
    }
    added_libraries().push_back(std::make_shared<const dd::Json>(std::move(*bundle)));
    return "{}";
}

/// The libraries that were not found, as JSON.
dd::Json unresolved_json(const std::vector<dd::library::UnresolvedLibrary>& unresolved)
{
    dd::Json::Array out;
    for (const auto& u : unresolved) {
        out.emplace_back(dd::Json::Object {
            { "spec", dd::Json(u.use.spec()) }, { "message", dd::Json(u.message) } });
    }
    return dd::Json(std::move(out));
}

/// `libraryPalette(modelJson)`: `{ items, unresolved }` for the libraries the model uses.
std::string library_palette(const std::string& model_json)
{
    auto json = dd::Json::parse(model_json);
    if (!json) {
        return error_json(json.error().message);
    }
    auto model = dd::model_from_json(*json);
    if (!model) {
        return error_json(model.error().message);
    }
    auto r = resolve_libraries(*model);
    dd::Json::Array items;
    for (const auto& item : r.set.palette()) {
        items.push_back(dd::library::to_json(item));
    }
    dd::Json::Array kinds;
    for (const auto& [ref, label] : r.set.relationship_kinds()) {
        dd::Json::Object kind { { "ref", dd::Json(ref) }, { "label", dd::Json(label) },
            { "alias", dd::Json(ref.substr(0, ref.find(':'))) } };
        // The multiplicities its ends offer (`endArrows`: er:relates' crow's feet).
        dd::Json::Array ends;
        for (const auto& [multiplicity, shown] : r.set.end_multiplicities(ref)) {
            ends.emplace_back(dd::Json::Object {
                { "value", dd::Json(multiplicity) }, { "label", dd::Json(shown) } });
        }
        if (!ends.empty()) {
            kind.emplace_back("multiplicities", dd::Json(std::move(ends)));
        }
        kinds.emplace_back(std::move(kind));
    }
    dd::Json::Array notations;
    for (const auto& n : r.set.notations()) {
        dd::Json entry(
            dd::Json::Object { { "ref", dd::Json(n.ref) }, { "label", dd::Json(n.label) } });
        if (n.description) {
            entry.set("description", *n.description);
        }
        notations.push_back(std::move(entry));
    }
    return dd::Json(dd::Json::Object { { "items", dd::Json(std::move(items)) },
                        { "relationshipKinds", dd::Json(std::move(kinds)) },
                        { "notations", dd::Json(std::move(notations)) },
                        { "unresolved", unresolved_json(r.unresolved) } })
        .dump();
}

/// `expandFragment(modelJson, alias, id, valuesJson)`: `{ text }` or `{ error }`.
std::string expand_fragment(const std::string& model_json, const std::string& alias,
    const std::string& id, const std::string& values_json)
{
    auto json = dd::Json::parse(model_json);
    if (!json) {
        return error_json(json.error().message);
    }
    auto model = dd::model_from_json(*json);
    if (!model) {
        return error_json(model.error().message);
    }
    std::map<std::string, std::string, std::less<>> values;
    if (auto v = dd::Json::parse(values_json); v && v->is_object()) {
        for (const auto& [k, x] : v->as_object()) {
            if (x.is_string()) {
                values[k] = x.as_string();
            }
        }
    }
    auto text = resolve_libraries(*model).set.expand(alias, id, values);
    if (!text) {
        return error_json("No fragment " + alias + ':' + id);
    }
    return dd::Json(dd::Json::Object { { "text", dd::Json(*text) } }).dump();
}

/// `buildLibrary(manifestJson, read)`: builds a library from its manifest, reading files with
/// `read(path)` (text, or undefined). `{ bundle?, text?, issues }`.
std::string build_library(const std::string& manifest_json, emscripten::val read)
{
    auto manifest = dd::Json::parse(manifest_json);
    if (!manifest) {
        return error_json(manifest.error().message);
    }
    auto built = dd::library::build_bundle(
        *manifest, [&](const std::string& path) -> std::optional<std::string> {
            emscripten::val text = read(path);
            if (!text.isString()) {
                return std::nullopt;
            }
            return text.as<std::string>();
        });
    dd::Json::Array issues;
    for (const auto& i : built.issues) {
        dd::Json issue(dd::Json::Object { { "severity", dd::Json(i.error ? "error" : "warning") },
            { "message", dd::Json(i.message) } });
        if (i.path) {
            issue.set("path", dd::Json(*i.path));
        }
        issues.push_back(std::move(issue));
    }
    dd::Json out(dd::Json::Object { { "issues", dd::Json(std::move(issues)) } });
    if (built.bundle) {
        out.set("text", dd::Json(dd::library::serialize_bundle(*built.bundle)));
        auto license = dd::library::check_license(*built.bundle);
        out.set("license",
            dd::Json(
                dd::Json::Object { { "status", dd::Json(dd::library::to_string(license.status)) },
                    { "reason", dd::Json(license.reason) } }));
    }
    return out.dump();
}

/// `libraryList()`: `[{ name, version, description?, builtin }]`, the built-in libraries and the
/// ones the host added.
std::string library_list()
{
    dd::Json::Array out;
    auto entry = [](const dd::Json& b, bool builtin) {
        dd::Json e(dd::Json::Object { { "name", b.get("name") ? *b.get("name") : dd::Json("") },
            { "version", b.get("version") ? *b.get("version") : dd::Json("") } });
        if (const dd::Json* d = b.get("description"); d && d->is_string()) {
            e.set("description", *d);
        }
        e.set("builtin", dd::Json(builtin));
        return e;
    };
    // The built-in ones from their table, so listing them parses none.
    for (const dd::library::BuiltinLibraryInfo& b : dd::library::builtin_libraries()) {
        dd::Json e(dd::Json::Object { { "name", dd::Json(std::string(b.name)) },
            { "version", dd::Json(std::string(b.version)) } });
        if (!b.description.empty()) {
            e.set("description", dd::Json(std::string(b.description)));
        }
        e.set("builtin", dd::Json(true));
        out.push_back(std::move(e));
    }
    for (const auto& b : added_libraries()) {
        out.push_back(entry(*b, false));
    }
    return dd::Json(std::move(out)).dump();
}

/// `namedColors()`: the web's named colours, `{ name: "#rrggbb" }` in name order (base/color.hpp).
std::string named_colors()
{
    dd::Json::Object out;
    out.reserve(dd::named_colors().size());
    for (const auto& c : dd::named_colors()) {
        out.emplace_back(std::string(c.name), dd::Json(dd::hex_color(c.rgb)));
    }
    return dd::Json(std::move(out)).dump();
}

/// `foldRanges(text)`: the blocks a text pane can fold, `[{ from, to, startLine, endLine }]`, the
/// hidden text in UTF-16 offsets.
std::string fold_ranges(const std::string& text) { return dd::dsl::fold_ranges_json(text).dump(); }

/// `removeImportProperties(text)`: `{ edits: [{ from, to, insert }], removed }`, the edits that
/// take the import properties out (dsl::remove_import_properties), in UTF-16 offsets.
std::string remove_import_properties(const std::string& text)
{
    const dd::dsl::ImportPropertyRemoval removal = dd::dsl::remove_import_properties(text);
    return dd::Json(dd::Json::Object { { "edits", dd::dsl::edits_json(removal.edits, text) },
                        { "removed", dd::Json(static_cast<double>(removal.removed)) } })
        .dump();
}

/// `highlight(text)`: the syntax tokens as `[from, to, tag]` triples, with UTF-16 offsets and
/// CodeMirror tag names.
std::string highlight(const std::string& text) { return dd::dsl::highlight_json(text).dump(); }

/// `formatSource(text, indentSize, wrap, maxWidth, group)`: the text reindented and respaced
/// (dsl::format_source); `wrap` is "long", "always" or anything else for never, and `group` puts
/// a model block's statements in groups.
std::string format_source(
    const std::string& text, int indent_size, const std::string& wrap, int max_width, bool group)
{
    const dd::dsl::Wrap mode = wrap == "long" ? dd::dsl::Wrap::Long
        : wrap == "always"                    ? dd::dsl::Wrap::Always
                                              : dd::dsl::Wrap::Never;
    return dd::dsl::format_source(
        text, dd::dsl::FormatOptions { indent_size, mode, max_width, group });
}

/// `renderView(modelJson, viewId)`: `{ svg }` for a fixed or sequence view, else `{ error }`.
/// Lays the view out with the renderer's measure and the default theme, as the CLI does, drawing
/// library shapes from the libraries the model uses.
std::string render_view(const std::string& model_json, const std::string& view_id)
{
    auto json = dd::Json::parse(model_json);
    if (!json) {
        return error_json(json.error().message);
    }
    auto model = dd::model_from_json(*json);
    if (!model) {
        return error_json(model.error().message);
    }
    dd::LibraryArt library_art = resolve_libraries(*model).set.renderer();
    auto view = dd::resolve_view(
        dd::with_default_view(*model), view_id, dd::kind_bases(library_art.kinds));
    if (!view) {
        return error_json(view.error().message);
    }
    dd::LibraryArt art = dd::notation_art(library_art, view->view.notation);
    dd::draw_in_notation(*view, art);
    dd::Theme theme = dd::theme_for(*view, art.themes);
    auto geometry = dd::layout(*view, dd::create_measure(theme, art.shapes, art.kinds));
    if (!geometry) {
        return error_json(geometry.error().message);
    }
    dd::RenderOptions options;
    options.shapes = art.shapes;
    options.kinds = art.kinds;
    options.relationships = art.relationships;
    options.line_notations = art.line_notations;
    options.kind_facts = art.kind_facts;
    options.relationship_ends = art.relationship_ends;
    options.theme = &theme;
    return dd::Json(dd::Json::Object { { "svg", dd::render_svg(*view, *geometry, options) } })
        .dump();
}

/// The draw.io stencil index, once the host hands it over (`loadDrawioIndex`).
std::optional<dd::io::DrawioIndex>& drawio_index()
{
    static std::optional<dd::io::DrawioIndex> index;
    return index;
}

/// `loadDrawioIndex(json)`: the index of draw.io stencil sets (index.json, already gunzipped).
std::string load_drawio_index(const std::string& json)
{
    auto parsed = dd::Json::parse(json);
    if (!parsed) {
        return error_json(parsed.error().message);
    }
    auto index = dd::io::DrawioIndex::from_json(*parsed);
    if (!index) {
        return error_json(index.error().message);
    }
    drawio_index() = std::move(*index);
    return "{}";
}

/// `importDiagram(text, fileName, stencils, keepDrawioProperties, resolve)`: `{ model, report,
/// source }` (source: the model as text, style blocks last), or `{ error }` for an unknown or not
/// yet supported format. `resolve(path, from)` reads local includes, or is undefined.
std::string import_diagram(const std::string& data, const std::string& file_name, bool stencils,
    bool keep_drawio_properties, emscripten::val resolve)
{
    auto format = dd::io::detect_format(file_name, data);
    if (!format) {
        return error_json("Cannot tell the format of " + file_name);
    }
    dd::io::ImportOptions options;
    if (stencils && drawio_index()) {
        options.drawio.stencils = &*drawio_index();
    }
    options.drawio.keep_properties = keep_drawio_properties;
    options.file_name = file_name;
    if (resolve.typeOf().as<std::string>() == "function") {
        // `resolve(path, from)`: `[{ path, text }]`, or undefined when missing.
        options.resolve = [resolve](const std::string& path, const std::optional<std::string>& from)
            -> std::optional<std::vector<dd::io::IncludedFile>> {
            emscripten::val found
                = resolve(path, from ? emscripten::val(*from) : emscripten::val::undefined());
            if (found.isUndefined() || found.isNull()) {
                return std::nullopt;
            }
            std::vector<dd::io::IncludedFile> files;
            const auto n = found["length"].as<unsigned>();
            for (unsigned i = 0; i < n; ++i) {
                emscripten::val f = found[i];
                files.push_back({ f["path"].as<std::string>(), f["text"].as<std::string>() });
            }
            return files;
        };
    }
    auto r = dd::io::import_diagram(data, *format, options);
    if (!r) {
        return error_json(r.error().message);
    }
    dd::Json json = dd::io::to_json(*r);
    json.set("source", dd::Json(dd::dsl::print(r->model, dd::dsl::kImportPrintOptions)));
    return json.dump();
}

/// Export pages from JSON: `[{ view, nodes, edges, lanes?, ownDrawing?, sequence?, decorations? }]`
/// with the shapes of `Geometry` (`sequence` as `to_json(const SequenceGeometry&)` writes it, and
/// each decoration `{ index, box, connector? }`).
std::optional<std::vector<dd::io::DrawioPage>> pages_from_json(const std::string& pages_json)
{
    auto pj = dd::Json::parse(pages_json);
    if (!pj || !pj->is_array()) {
        return std::nullopt;
    }
    auto num = [](const dd::Json* j) { return j && j->is_number() ? j->as_number() : 0.0; };
    std::vector<dd::io::DrawioPage> pages;
    for (const auto& p : pj->as_array()) {
        dd::io::DrawioPage page;
        if (const dd::Json* v = p.get("view"); v && v->is_string()) {
            page.view = v->as_string();
        }
        if (const dd::Json* nodes = p.get("nodes"); nodes && nodes->is_object()) {
            for (const auto& [id, b] : nodes->as_object()) {
                page.nodes.set(id,
                    dd::Box { num(b.get("x")), num(b.get("y")), num(b.get("width")),
                        num(b.get("height")) });
            }
        }
        if (const dd::Json* edges = p.get("edges"); edges && edges->is_object()) {
            for (const auto& [id, e] : edges->as_object()) {
                dd::EdgeRoute r;
                if (const dd::Json* pts = e.get("points"); pts && pts->is_array()) {
                    for (const auto& pt : pts->as_array()) {
                        r.points.push_back({ num(pt.get("x")), num(pt.get("y")) });
                    }
                }
                if (const dd::Json* stubs = e.get("stubs"); stubs && stubs->is_bool()) {
                    r.stubs = stubs->as_bool();
                }
                if (const dd::Json* routed = e.get("routed"); routed && routed->is_array()) {
                    for (const auto& pt : routed->as_array()) {
                        r.routed.push_back({ num(pt.get("x")), num(pt.get("y")) });
                    }
                }
                page.edges.set(id, std::move(r));
            }
        }
        if (const dd::Json* lanes = p.get("lanes"); lanes && lanes->is_object()) {
            for (const auto& [id, side] : lanes->as_object()) {
                if (side.is_bool()) {
                    page.lanes[id] = side.as_bool();
                }
            }
        }
        if (const dd::Json* own = p.get("ownDrawing"); own && own->is_bool()) {
            page.own_drawing = own->as_bool();
        }
        if (const dd::Json* seq = p.get("sequence"); seq && seq->is_object()) {
            page.sequence = dd::sequence_from_json(*seq);
        }
        if (const dd::Json* decorations = p.get("decorations")) {
            page.decorations = dd::decorations_from_json(*decorations);
        }
        pages.push_back(std::move(page));
    }
    return pages;
}

/// `{ xml, notes }`: draw.io XML with the art of the libraries the model uses (a library kind's
/// outline and notation), and what the file leaves out.
dd::Json::Object drawio_file(const dd::Model& model, const std::vector<dd::io::DrawioPage>& pages)
{
    std::vector<std::string> notes;
    std::string xml
        = dd::io::export_drawio(model, pages, resolve_libraries(model).set.renderer(), &notes);
    dd::Json::Array list;
    for (auto& note : notes) {
        list.emplace_back(std::move(note));
    }
    return { { "xml", std::move(xml) }, { "notes", std::move(list) } };
}

/// The answer with a BPMN file in it.
dd::Json::Object bpmn_file(const dd::Model& model, const std::vector<dd::io::DrawioPage>& pages)
{
    return { { "xml", dd::io::export_bpmn(model, pages) } };
}

/// `exportDrawio(modelJson, pagesJson)`: `{ xml, notes }`, and `exportBpmn(modelJson, pagesJson)`:
/// `{ xml }`; or `{ error }`.
template <dd::Json::Object (*Export)(const dd::Model&, const std::vector<dd::io::DrawioPage>&)>
std::string export_pages(const std::string& model_json, const std::string& pages_json)
{
    auto mj = dd::Json::parse(model_json);
    if (!mj) {
        return error_json(mj.error().message);
    }
    auto model = dd::model_from_json(*mj);
    if (!model) {
        return error_json(model.error().message);
    }
    auto pages = pages_from_json(pages_json);
    if (!pages) {
        return error_json("pages must be an array");
    }
    return dd::Json(Export(*model, *pages)).dump();
}

/// `bpmnFixedPages(modelJson)`: the pages of views with fixed geometry, as `exportBpmn` takes them.
std::string bpmn_fixed_pages(const std::string& model_json)
{
    auto mj = dd::Json::parse(model_json);
    if (!mj) {
        return error_json(mj.error().message);
    }
    auto model = dd::model_from_json(*mj);
    if (!model) {
        return error_json(model.error().message);
    }
    return dd::Json(dd::Json::Object { { "pages", pages_to_json(dd::io::fixed_pages(*model)) } })
        .dump();
}

/// The language server (dd::lsp::Server): `send(messageJson)` hands it one JSON-RPC message;
/// replies and notifications go to `listener(messageJson)`. Libraries resolve on disk when the
/// host gave a file system, otherwise from the added and built-in ones.
class LanguageServer {
public:
    /// A language server that sends its messages to `listener` as JSON. When no file system was
    /// given (setFileSystem) by the time it is made, it finds only the built-in and added
    /// libraries. `fallback_dir` is where a document that is not saved finds its libraries.
    LanguageServer(emscripten::val listener, const std::string& fallback_dir)
        : listener_(std::move(listener))
        , server_([this](const dd::Json& message) { listener_(message.dump()); },
              disk() ? dd::lsp::disk_resolver(disk(), { added_source() }, fallback_dir)
                     : dd::lsp::memory_resolver({ added_source() }),
              disk_import_reader())
    {
    }

    /// `{}`, or `{ error }` when the message is not JSON.
    std::string send(const std::string& message_json)
    {
        auto message = dd::Json::parse(message_json);
        if (!message) {
            return error_json(message.error().message);
        }
        server_.handle(*message);
        return "{}";
    }

    /// The exit code once `exit` arrived, else -1.
    [[nodiscard]] int exitCode() const { return server_.exit_code().value_or(-1); }

private:
    emscripten::val listener_;
    dd::lsp::Server server_;
};

/// Alignment guides for the web canvas's drags (dd::canvas::GuideIndex): built from the boxes a
/// drag can line up with, sent as one flat JSON array `[x, y, width, height, …]`, as the drag
/// starts, then asked at each move.
class GuideIndex {
public:
    /// The boxes come as one flat JSON array of numbers, four for each.
    explicit GuideIndex(const std::string& boxes_json)
    {
        auto json = dd::Json::parse(boxes_json);
        if (!json || !json->is_array()) {
            return;
        }
        const auto& flat = json->as_array();
        std::vector<dd::Box> boxes;
        boxes.reserve(flat.size() / 4);
        auto number
            = [](const dd::Json& v) { return v.is_number() ? v.as_number() : std::nan(""); };
        for (std::size_t i = 0; i + 3 < flat.size(); i += 4) {
            boxes.push_back(
                { number(flat[i]), number(flat[i + 1]), number(flat[i + 2]), number(flat[i + 3]) });
        }
        index_ = dd::canvas::GuideIndex(boxes);
    }

    /// `{ dx?, dy?, guides: [{ vertical, at, from, to, marks: [{ x, y }] }] }` (see GuideSnap).
    std::string snap(double x, double y, double width, double height, double tolerance) const
    {
        const dd::canvas::GuideSnap snap = index_.snap({ x, y, width, height }, tolerance);
        dd::Json::Object out;
        if (snap.dx) {
            out.emplace_back("dx", dd::Json(*snap.dx));
        }
        if (snap.dy) {
            out.emplace_back("dy", dd::Json(*snap.dy));
        }
        out.emplace_back("guides", encode(snap.guides));
        return dd::Json(std::move(out)).dump();
    }

    /// `{ dx?, dy? }`: the snap without its guides (see GuideIndex::shift).
    std::string shift(double x, double y, double width, double height, double tolerance) const
    {
        const dd::canvas::GuideSnap snap = index_.shift({ x, y, width, height }, tolerance);
        dd::Json::Object out;
        if (snap.dx) {
            out.emplace_back("dx", dd::Json(*snap.dx));
        }
        if (snap.dy) {
            out.emplace_back("dy", dd::Json(*snap.dy));
        }
        return dd::Json(std::move(out)).dump();
    }

    /// The guides for a box where it lands (see GuideIndex::guides), as in `snap`.
    std::string guides(
        double x, double y, double width, double height, bool vertical, bool horizontal) const
    {
        return encode(index_.guides({ x, y, width, height }, vertical, horizontal)).dump();
    }

private:
    /// Guides as JSON.
    static dd::Json encode(const std::vector<dd::canvas::Guide>& in)
    {
        dd::Json::Array guides;
        guides.reserve(in.size());
        for (const auto& g : in) {
            dd::Json::Array marks;
            marks.reserve(g.marks.size());
            for (const auto& m : g.marks) {
                marks.emplace_back(
                    dd::Json::Object { { "x", dd::Json(m.x) }, { "y", dd::Json(m.y) } });
            }
            guides.emplace_back(dd::Json::Object { { "vertical", dd::Json(g.vertical) },
                { "at", dd::Json(g.at) }, { "from", dd::Json(g.from) }, { "to", dd::Json(g.to) },
                { "marks", dd::Json(std::move(marks)) } });
        }
        return dd::Json(std::move(guides));
    }

    dd::canvas::GuideIndex index_;
};

} // namespace

namespace dd::wasm::detail {

std::string error_json(const std::string& message)
{
    return dd::Json(dd::Json::Object { { "error", message } }).dump();
}

std::vector<std::shared_ptr<const dd::Json>>& added_libraries()
{
    static std::vector<std::shared_ptr<const dd::Json>> bundles;
    return bundles;
}

dd::dsl::ImportReader disk_import_reader()
{
    return [](const std::string& path) -> std::optional<std::string> {
        return disk() ? disk()->fs().read(path) : std::nullopt;
    };
}

dd::library::Resolution resolve_libraries_for(const dd::Model& model, const std::string& path)
{
    auto uses = model.libraries.value_or(std::vector<dd::LibraryUse> { });
    if (disk() && !path.empty()) {
        return disk()->resolve_for_file(uses, path, { added_source() });
    }
    return dd::library::resolve_uses(uses, { added_source(), dd::library::builtin_source() });
}

dd::Json pages_to_json(const std::vector<dd::io::DrawioPage>& pages)
{
    dd::Json::Array out;
    for (const auto& page : pages) {
        dd::Json::Object nodes, edges;
        for (const auto& id : page.nodes.keys()) {
            nodes.emplace_back(id, dd::to_json(*page.nodes.find(id)));
        }
        for (const auto& id : page.edges.keys()) {
            dd::Json::Array points;
            const dd::EdgeRoute& route = *page.edges.find(id);
            for (const auto& p : route.points) {
                points.emplace_back(dd::Json::Object { { "x", p.x }, { "y", p.y } });
            }
            dd::Json edge(dd::Json::Object { { "points", std::move(points) } });
            if (route.stubs) {
                edge.set("stubs", dd::Json(true));
            }
            edges.emplace_back(id, std::move(edge));
        }
        dd::Json lanes = dd::Json::object();
        for (const auto& [id, side] : page.lanes) {
            lanes.add(id, dd::Json(side));
        }
        dd::Json::Object entry { { "view", page.view }, { "nodes", std::move(nodes) },
            { "edges", std::move(edges) }, { "lanes", std::move(lanes) } };
        if (page.own_drawing) {
            entry.emplace_back("ownDrawing", true);
        }
        if (page.sequence) {
            entry.emplace_back("sequence", dd::to_json(*page.sequence));
        }
        if (!page.decorations.empty()) {
            entry.emplace_back("decorations", dd::to_json(page.decorations));
        }
        out.emplace_back(std::move(entry));
    }
    return dd::Json(std::move(out));
}

} // namespace dd::wasm::detail

/// `readStencilSets(text, file)`: draw.io's stencil sources (a set's .xml or stencils.min.js)
/// drawn as SVG: `{ sets: [{ name, file, shapes: [{ style, id, label, width, height, body }],
/// skipped: [{ name, reason }] }], colors: { fill, stroke, glyph } }`.
std::string read_stencil_sets(const std::string& text, const std::string& file)
{
    dd::Json::Array sets;
    for (const auto& set : dd::io::read_stencil_sets(text, file)) {
        dd::Json::Array shapes, skipped;
        for (const auto& s : set.shapes) {
            shapes.emplace_back(
                dd::Json::Object { { "style", dd::Json(s.style) }, { "id", dd::Json(s.id) },
                    { "label", dd::Json(s.label) }, { "width", dd::Json(s.width) },
                    { "height", dd::Json(s.height) }, { "body", dd::Json(s.body) } });
        }
        for (const auto& s : set.skipped) {
            skipped.emplace_back(dd::Json::Object {
                { "name", dd::Json(s.name) }, { "reason", dd::Json(s.reason) } });
        }
        sets.emplace_back(dd::Json::Object { { "name", dd::Json(set.name) },
            { "file", dd::Json(set.file) }, { "shapes", dd::Json(std::move(shapes)) },
            { "skipped", dd::Json(std::move(skipped)) } });
    }
    return dd::Json(
        dd::Json::Object { { "sets", dd::Json(std::move(sets)) },
            { "colors",
                dd::Json(dd::Json::Object { { "fill", dd::Json(std::string(dd::io::kStencilFill)) },
                    { "stroke", dd::Json(std::string(dd::io::kStencilStroke)) },
                    { "glyph", dd::Json(std::string(dd::io::kGlyphFill)) } }) } })
        .dump();
}

/// A PDF being written (dd::exporting::PdfDocument). Its calls return `{"error": …}` JSON when they
/// fail, else `null`.
class PdfDocument {
public:
    /// Before any other call. `inter` is the font collection's bytes.
    std::string open(std::string inter)
    {
        const auto writer = dd::exporting::make_pdf_writer();
        if (!writer) {
            return error_json("This build cannot write PDF");
        }
        auto document = writer->document(std::move(inter));
        if (!document) {
            return error_json(document.error().message);
        }
        document_ = std::move(document).value();
        return "null";
    }
    /// Adds a page. The answer is an error or `null`, as for `open` and `setPicture`.
    std::string addPage(const std::string& svg)
    {
        return document_ ? outcome(document_->add_page(svg)) : not_open();
    }
    /// How many pictures the document asks the page to draw for it.
    [[nodiscard]] unsigned pictureCount() const
    {
        return document_ ? static_cast<unsigned>(document_->pictures().size()) : 0;
    }
    /// `{ svg, width, height, scale }`, once all pages are added.
    [[nodiscard]] std::string picture(unsigned index) const
    {
        if (index >= pictureCount()) {
            return error_json("The PDF has no such picture");
        }
        const auto& p = document_->pictures()[index];
        return dd::Json(dd::Json::Object { { "svg", p.svg }, { "width", p.width },
                            { "height", p.height }, { "scale", document_->picture_scale(index) } })
            .dump();
    }
    /// Hands over a picture that the page drew, as RGBA.
    std::string setPicture(unsigned index, unsigned width, unsigned height, const std::string& rgba)
    {
        return document_ ? outcome(document_->set_picture(index, width, height, rgba)) : not_open();
    }
    /// The file as a Uint8Array of its own, or error JSON.
    [[nodiscard]] emscripten::val file() const
    {
        if (!document_) {
            return emscripten::val(not_open());
        }
        const auto bytes = document_->file();
        if (!bytes) {
            return emscripten::val(error_json(bytes.error().message));
        }
        // Copied: a view of the module's memory ends with the string.
        return emscripten::val::global("Uint8Array")
            .new_(emscripten::typed_memory_view(
                bytes->size(), reinterpret_cast<const std::uint8_t*>(bytes->data())));
    }

private:
    std::unique_ptr<dd::exporting::PdfDocument> document_;

    /// An error as JSON, or `null`.
    static std::string outcome(const std::optional<dd::Error>& error)
    {
        return error ? error_json(error->message) : "null";
    }
    /// The answer when the document could not be opened.
    static std::string not_open() { return error_json("The PDF was not opened"); }
};

EMSCRIPTEN_BINDINGS(diadraw)
{
    emscripten::function("version", &version);
    emscripten::function("parse", &parse);
    emscripten::function("print", &print);
    emscripten::function("updateSource", &update_source);
    emscripten::function("renderView", &render_view);
    emscripten::function("addLibrary", &add_library);
    emscripten::function("libraryList", &library_list);
    emscripten::function("libraryPalette", &library_palette);
    emscripten::function("expandFragment", &expand_fragment);
    emscripten::function("buildLibrary", &build_library);
    emscripten::function("foldRanges", &fold_ranges);
    emscripten::function("namedColors", &named_colors);
    emscripten::function("highlight", &highlight);
    emscripten::function("formatSource", &format_source);
    emscripten::function("removeImportProperties", &remove_import_properties);
    emscripten::function("importDiagram", &import_diagram);
    emscripten::function("loadDrawioIndex", &load_drawio_index);
    emscripten::function("readStencilSets", &read_stencil_sets);
    emscripten::function("exportDrawio", &export_pages<drawio_file>);
    emscripten::function("exportBpmn", &export_pages<bpmn_file>);
    emscripten::function("bpmnFixedPages", &bpmn_fixed_pages);

    emscripten::function("setFileSystem", &set_file_system);

    emscripten::class_<GuideIndex>("GuideIndex")
        .constructor<std::string>()
        .function("snap", &GuideIndex::snap)
        .function("shift", &GuideIndex::shift)
        .function("guides", &GuideIndex::guides);

    emscripten::class_<PdfDocument>("PdfDocument")
        .constructor<>()
        .function("open", &PdfDocument::open)
        .function("addPage", &PdfDocument::addPage)
        .function("pictureCount", &PdfDocument::pictureCount)
        .function("picture", &PdfDocument::picture)
        .function("setPicture", &PdfDocument::setPicture)
        .function("file", &PdfDocument::file);

    emscripten::class_<LanguageServer>("LanguageServer")
        .constructor<emscripten::val, std::string>()
        .function("send", &LanguageServer::send)
        .function("exitCode", &LanguageServer::exitCode);
}
