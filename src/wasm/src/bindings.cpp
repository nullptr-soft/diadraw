// embind bindings: the `@diadraw/wasm` surface.
//
// Structured values cross as JSON strings for now, in the same shape as the TypeScript objects, so
// the existing TypeScript types describe them. Scenes and geometry will cross as typed arrays once
// they exist, since those are large and drawn every frame. The gesture scripts' bindings are in
// script.cpp.

#include <emscripten/bind.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/base/result.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/complete/completer.hpp"
#include "diadraw/diadraw.h"
#include "diadraw/dsl/format.hpp"
#include "diadraw/dsl/json.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/editor/steps.hpp"
#include "diadraw/io/drawio_stencil.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/library/disk.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/lsp/server.hpp"
#include "diadraw/layout/json.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/render/svg.hpp"
#include "diadraw/model/json.hpp"

namespace {

std::string version() { return dd_version(); }

std::string error_json(const std::string& message) {
  return dd::Json(dd::Json::Object{{"error", message}}).dump();
}

/// Whether a number from JavaScript is an index: whole, not negative, and below a billion (far
/// past any list, and within what converts to an index).
bool whole_index(double n) { return n >= 0 && n < 1e9 && n == std::floor(n); }

/// Element ids sent as `["id", …]`; anything else (not an array, or an item that is not a string)
/// is an error. Duplicates and unknown ids are passed on for the session to handle.
dd::Result<std::vector<std::string>> parse_ids(const std::string& ids_json) {
  auto json = dd::Json::parse(ids_json);
  if (!json) return json.error();
  const dd::Json& list = *json;
  if (!list.is_array()) return dd::fail("Ids must be a JSON array of strings");
  std::vector<std::string> ids;
  ids.reserve(list.as_array().size());
  for (const auto& item : list.as_array()) {
    if (!item.is_string()) return dd::fail("Ids must be a JSON array of strings");
    ids.push_back(item.as_string());
  }
  return ids;
}

/// Compartments as an inspector typed them (`[{ name, lines }]`), whatever their names, each
/// name once with its lines in order; nothing when the JSON is not of that shape.
std::optional<std::vector<dd::Compartment>> typed_compartments(const dd::Json& list) {
  if (!list.is_array()) return std::nullopt;
  dd::Element scratch;  // gathers them as element_from_json does
  for (const auto& c : list.as_array()) {
    const dd::Json* name = c.is_object() ? c.get("name") : nullptr;
    const dd::Json* lines = c.is_object() ? c.get("lines") : nullptr;
    if (!name || !name->is_string() || !lines || !lines->is_array()) return std::nullopt;
    for (const auto& line : lines->as_array()) {
      if (!line.is_string()) return std::nullopt;
      dd::add_compartment_line(scratch, name->as_string(), line.as_string());
    }
  }
  return std::move(scratch.compartments);
}

/// The element an inspector's typed fields make, for elementProblems. Its compartments are taken
/// as typed, so that element_problems refuses a name no compartment can have with the core's
/// reason, as the native apps' inspectors do; element_from_json would refuse the whole element.
dd::Result<dd::Element> typed_element(dd::Json json) {
  std::optional<std::vector<dd::Compartment>> compartments;
  if (json.is_object()) {
    auto& members = json.as_object();
    const auto at = std::ranges::find(members, std::string_view("compartments"), &dd::Json::Member::first);
    // Compartments of another shape stay, for element_from_json to say what is wrong with them.
    if (at != members.end()) {
      compartments = typed_compartments(at->second);
      if (compartments) members.erase(at);
    }
  }
  auto element = dd::element_from_json(json);
  if (element && compartments) element->compartments = std::move(*compartments);
  return element;
}

dd::library::Resolution resolve_libraries(const dd::Model& model);

/// `source` parsed with the libraries it uses that were added (addLibrary), so their facts are
/// read as facts.
dd::dsl::ParseResult parse_with_libraries(const std::string& source) {
  // Asked once its `use` lines are read (only when it has any): one parse either way.
  return dd::dsl::parse(source, [](const std::vector<dd::LibraryUse>& uses) {
    dd::Model model;
    model.libraries = uses;
    return dd::library::parse_options(std::make_shared<const dd::library::LibrarySet>(resolve_libraries(model).set));
  });
}

/// `parse(source)`: `{ model, diagnostics, sourceMap, operations }` with UTF-16 offsets.
std::string parse(const std::string& source) {
  return dd::dsl::to_json(parse_with_libraries(source), source).dump();
}

/// `print(modelJson)`: canonical source, or `{"error": …}` JSON when the model is malformed.
std::string print(const std::string& model_json) {
  auto json = dd::Json::parse(model_json);
  if (!json) return error_json(json.error().message);
  auto model = dd::model_from_json(*json);
  if (!model) return error_json(model.error().message);
  return dd::dsl::print(*model);
}

/// `updateSource(source, operationJson)`: `{ source, edits, model, minimal, diagnostics }`.
std::string update_source(const std::string& source, const std::string& operation_json) {
  auto json = dd::Json::parse(operation_json);
  if (!json) return error_json(json.error().message);
  auto op = dd::operation_from_json(*json);
  if (!op) return error_json(op.error().message);
  const dd::dsl::ParseResult parsed = parse_with_libraries(source);
  auto update = dd::dsl::update_source(source, *op, &parsed);
  if (!update) return error_json(update.error().message);
  return dd::dsl::to_json(*update, source).dump();
}

// ── Libraries ─────────────────────────────────────────────────────────────────────────────────

/// Bundles the host loaded (draw.io stencil sets, a user's own libraries), next to the built-ins.
std::vector<std::shared_ptr<const dd::Json>>& added_libraries() {
  static std::vector<std::shared_ptr<const dd::Json>> bundles;
  return bundles;
}

/// The added bundles as a source that sees bundles added later too.
dd::library::LibrarySource added_source() {
  dd::library::LibrarySource s;
  s.versions = [](const std::string& name) { return dd::library::memory_source(added_libraries()).versions(name); };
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
  explicit JsFileSystem(emscripten::val host) : host_(std::move(host)) {}

  std::optional<std::string> read(const std::string& path) const override {
    emscripten::val bytes = host_.call<emscripten::val>("read", path);
    if (bytes.isUndefined() || bytes.isNull()) return std::nullopt;
    if (bytes.isString()) return bytes.as<std::string>();
    std::string out(bytes["length"].as<std::size_t>(), '\0');
    emscripten::val(emscripten::typed_memory_view(out.size(), reinterpret_cast<std::uint8_t*>(out.data())))
        .call<void>("set", bytes);
    return out;
  }
  std::vector<std::string> list(const std::string& dir) const override {
    emscripten::val names = host_.call<emscripten::val>("list", dir);
    std::vector<std::string> out;
    if (names.isUndefined() || names.isNull()) return out;
    for (unsigned i = 0, n = names["length"].as<unsigned>(); i < n; ++i) out.push_back(names[i].as<std::string>());
    return out;
  }
  std::string join(const std::string& dir, const std::string& name) const override {
    return host_.call<std::string>("join", dir, name);
  }
  std::string parent(const std::string& path) const override { return host_.call<std::string>("parent", path); }
  std::string env(const std::string& name) const override {
    emscripten::val v = host_.call<emscripten::val>("env", name);
    return v.isString() ? v.as<std::string>() : "";
  }

 private:
  emscripten::val host_;
};

std::shared_ptr<const dd::library::DiskLibraries>& disk() {
  static std::shared_ptr<const dd::library::DiskLibraries> libraries;
  return libraries;
}

/// `setFileSystem(host, drawioDir)`: libraries on disk (lockfile, cache, draw.io sets) for the
/// language server and sessions of saved files; `setFileSystem(undefined, "")` forgets it.
void set_file_system(emscripten::val host, const std::string& drawio_dir) {
  if (host.isUndefined() || host.isNull())
    disk().reset();
  else
    disk() = std::make_shared<dd::library::DiskLibraries>(std::make_shared<JsFileSystem>(std::move(host)), drawio_dir);
}

/// The libraries of a document at `path` ("" when unsaved): on disk when the host gave a file
/// system, otherwise the added and built-in ones.
dd::library::Resolution resolve_libraries_for(const dd::Model& model, const std::string& path) {
  auto uses = model.libraries.value_or(std::vector<dd::LibraryUse>{});
  if (disk() && !path.empty()) return disk()->resolve_for_file(uses, path, {added_source()});
  return dd::library::resolve_uses(uses, {added_source(), dd::library::builtin_source()});
}

/// The libraries a model uses, resolved against the added bundles and the built-in ones.
dd::library::Resolution resolve_libraries(const dd::Model& model) {
  std::vector<dd::library::LibrarySource> sources{dd::library::memory_source(added_libraries()),
                                                  dd::library::builtin_source()};
  return dd::library::resolve_uses(model.libraries.value_or(std::vector<dd::LibraryUse>{}), sources);
}

/// `addLibrary(bundleJson)`: makes a built library available to documents; `{}` or `{ error }`.
std::string add_library(const std::string& bundle_json) {
  auto bundle = dd::library::parse_bundle(bundle_json);
  if (!bundle) return error_json("Not a DiaDraw library");
  added_libraries().push_back(std::make_shared<const dd::Json>(std::move(*bundle)));
  return "{}";
}

dd::Json unresolved_json(const std::vector<dd::library::UnresolvedLibrary>& unresolved) {
  dd::Json::Array out;
  for (const auto& u : unresolved)
    out.emplace_back(dd::Json::Object{{"spec", dd::Json(dd::library_spec(u.use))}, {"message", dd::Json(u.message)}});
  return dd::Json(std::move(out));
}

/// `libraryPalette(modelJson)`: `{ items, unresolved }` for the libraries the model uses.
std::string library_palette(const std::string& model_json) {
  auto json = dd::Json::parse(model_json);
  if (!json) return error_json(json.error().message);
  auto model = dd::model_from_json(*json);
  if (!model) return error_json(model.error().message);
  auto r = resolve_libraries(*model);
  dd::Json::Array items;
  for (const auto& item : r.set.palette()) items.push_back(dd::library::to_json(item));
  dd::Json::Array kinds;
  for (const auto& [ref, label] : r.set.relationship_kinds()) {
    dd::Json::Object kind{
        {"ref", dd::Json(ref)}, {"label", dd::Json(label)}, {"alias", dd::Json(ref.substr(0, ref.find(':')))}};
    // The multiplicities its ends offer (`endArrows`: er:relates' crow's feet).
    dd::Json::Array ends;
    for (const auto& [multiplicity, shown] : r.set.end_multiplicities(ref))
      ends.emplace_back(dd::Json::Object{{"value", dd::Json(multiplicity)}, {"label", dd::Json(shown)}});
    if (!ends.empty()) kind.emplace_back("multiplicities", dd::Json(std::move(ends)));
    kinds.emplace_back(std::move(kind));
  }
  dd::Json::Array notations;
  for (const auto& n : r.set.notations()) {
    dd::Json entry(dd::Json::Object{{"ref", dd::Json(n.ref)}, {"label", dd::Json(n.label)}});
    if (n.description) entry.set("description", *n.description);
    notations.push_back(std::move(entry));
  }
  return dd::Json(dd::Json::Object{{"items", dd::Json(std::move(items))},
                                   {"relationshipKinds", dd::Json(std::move(kinds))},
                                   {"notations", dd::Json(std::move(notations))},
                                   {"unresolved", unresolved_json(r.unresolved)}})
      .dump();
}

/// `expandFragment(modelJson, alias, id, valuesJson)`: `{ text }` or `{ error }`.
std::string expand_fragment(const std::string& model_json, const std::string& alias, const std::string& id,
                            const std::string& values_json) {
  auto json = dd::Json::parse(model_json);
  if (!json) return error_json(json.error().message);
  auto model = dd::model_from_json(*json);
  if (!model) return error_json(model.error().message);
  std::map<std::string, std::string, std::less<>> values;
  if (auto v = dd::Json::parse(values_json); v && v->is_object())
    for (const auto& [k, x] : v->as_object())
      if (x.is_string()) values[k] = x.as_string();
  auto text = resolve_libraries(*model).set.expand(alias, id, values);
  if (!text) return error_json("No fragment " + alias + ':' + id);
  return dd::Json(dd::Json::Object{{"text", dd::Json(*text)}}).dump();
}

/// `buildLibrary(manifestJson, read)`: builds a library from its manifest, reading files with
/// `read(path)` (text, or undefined). `{ bundle?, text?, issues }`.
std::string build_library(const std::string& manifest_json, emscripten::val read) {
  auto manifest = dd::Json::parse(manifest_json);
  if (!manifest) return error_json(manifest.error().message);
  auto built = dd::library::build_bundle(*manifest, [&](const std::string& path) -> std::optional<std::string> {
    emscripten::val text = read(path);
    if (!text.isString()) return std::nullopt;
    return text.as<std::string>();
  });
  dd::Json::Array issues;
  for (const auto& i : built.issues) {
    dd::Json issue(dd::Json::Object{{"severity", dd::Json(i.error ? "error" : "warning")}, {"message", dd::Json(i.message)}});
    if (i.path) issue.set("path", dd::Json(*i.path));
    issues.push_back(std::move(issue));
  }
  dd::Json out(dd::Json::Object{{"issues", dd::Json(std::move(issues))}});
  if (built.bundle) {
    out.set("text", dd::Json(dd::library::serialize_bundle(*built.bundle)));
    auto license = dd::library::check_license(*built.bundle);
    out.set("license", dd::Json(dd::Json::Object{{"status", dd::Json(dd::library::to_string(license.status))},
                                                 {"reason", dd::Json(license.reason)}}));
  }
  return out.dump();
}

/// `libraryList()`: `[{ name, version, description?, builtin }]`, the built-in libraries and the
/// ones the host added.
std::string library_list() {
  dd::Json::Array out;
  auto entry = [](const dd::Json& b, bool builtin) {
    dd::Json e(dd::Json::Object{{"name", b.get("name") ? *b.get("name") : dd::Json("")},
                                {"version", b.get("version") ? *b.get("version") : dd::Json("")}});
    if (const dd::Json* d = b.get("description"); d && d->is_string()) e.set("description", *d);
    e.set("builtin", dd::Json(builtin));
    return e;
  };
  // The built-in ones from their table, so listing them parses none.
  for (const dd::library::BuiltinLibraryInfo& b : dd::library::builtin_libraries()) {
    dd::Json e(dd::Json::Object{{"name", dd::Json(std::string(b.name))}, {"version", dd::Json(std::string(b.version))}});
    if (!b.description.empty()) e.set("description", dd::Json(std::string(b.description)));
    e.set("builtin", dd::Json(true));
    out.push_back(std::move(e));
  }
  for (const auto& b : added_libraries()) out.push_back(entry(*b, false));
  return dd::Json(std::move(out)).dump();
}

/// `foldRanges(text)`: the blocks a text pane can fold, `[{ from, to, startLine, endLine }]`, the
/// hidden text in UTF-16 offsets.
std::string fold_ranges(const std::string& text) { return dd::dsl::fold_ranges_json(text).dump(); }

/// `highlight(text)`: the syntax tokens as `[from, to, tag]` triples, with UTF-16 offsets and
/// CodeMirror tag names.
std::string highlight(const std::string& text) { return dd::dsl::highlight_json(text).dump(); }

/// `formatSource(text, indentSize, wrap, maxWidth, group)`: the text reindented and respaced
/// (dsl::format_source); `wrap` is "long", "always" or anything else for never, and `group` puts
/// a model block's statements in groups.
std::string format_source(const std::string& text, int indent_size, const std::string& wrap, int max_width,
                          bool group) {
  const dd::dsl::Wrap mode = wrap == "long"     ? dd::dsl::Wrap::Long
                             : wrap == "always" ? dd::dsl::Wrap::Always
                                                : dd::dsl::Wrap::Never;
  return dd::dsl::format_source(text, dd::dsl::FormatOptions{indent_size, mode, max_width, group});
}

/// `renderView(modelJson, viewId)`: `{ svg }` for a fixed or sequence view, else `{ error }`.
/// Lays the view out with the renderer's measure and the default theme, as the CLI does, drawing
/// library shapes from the libraries the model uses.
std::string render_view(const std::string& model_json, const std::string& view_id) {
  auto json = dd::Json::parse(model_json);
  if (!json) return error_json(json.error().message);
  auto model = dd::model_from_json(*json);
  if (!model) return error_json(model.error().message);
  dd::LibraryArt library_art = resolve_libraries(*model).set.renderer();
  auto view = dd::resolve_view(dd::with_default_view(*model), view_id, dd::kind_bases(library_art.kinds));
  if (!view) return error_json(view.error().message);
  dd::LibraryArt art = dd::notation_art(library_art, view->view.notation);
  dd::draw_in_notation(*view, art);
  dd::Theme theme = dd::theme_for(*view, art.themes);
  auto geometry = dd::layout(*view, dd::create_measure(theme, art.shapes, art.kinds));
  if (!geometry) return error_json(geometry.error().message);
  dd::RenderOptions options;
  options.shapes = art.shapes;
  options.kinds = art.kinds;
  options.relationships = art.relationships;
  options.line_notations = art.line_notations;
  options.kind_facts = art.kind_facts;
  options.relationship_ends = art.relationship_ends;
  options.theme = &theme;
  return dd::Json(dd::Json::Object{{"svg", dd::render_svg(*view, *geometry, options)}}).dump();
}

/// The draw.io stencil index, once the host hands it over (`loadDrawioIndex`).
std::optional<dd::io::DrawioIndex>& drawio_index() {
  static std::optional<dd::io::DrawioIndex> index;
  return index;
}

/// `loadDrawioIndex(json)`: the index of draw.io stencil sets (index.json, already gunzipped).
std::string load_drawio_index(const std::string& json) {
  auto parsed = dd::Json::parse(json);
  if (!parsed) return error_json(parsed.error().message);
  auto index = dd::io::DrawioIndex::from_json(*parsed);
  if (!index) return error_json(index.error().message);
  drawio_index() = std::move(*index);
  return "{}";
}

/// `importDiagram(text, fileName, stencils, keepDrawioProperties, resolve)`: `{ model, report,
/// source }` (source: the model as text, style blocks last), or `{ error }` for an unknown or not
/// yet supported format. `resolve(path, from)` reads local includes, or is undefined.
std::string import_diagram(const std::string& data, const std::string& file_name, bool stencils,
                          bool keep_drawio_properties, emscripten::val resolve) {
  auto format = dd::io::detect_format(file_name, data);
  if (!format) return error_json("Cannot tell the format of " + file_name);
  dd::io::ImportOptions options;
  if (stencils && drawio_index()) options.drawio.stencils = &*drawio_index();
  options.drawio.keep_properties = keep_drawio_properties;
  options.file_name = file_name;
  if (resolve.typeOf().as<std::string>() == "function") {
    // `resolve(path, from)`: `[{ path, text }]`, or undefined when missing.
    options.resolve = [resolve](const std::string& path, const std::optional<std::string>& from)
        -> std::optional<std::vector<dd::io::IncludedFile>> {
      emscripten::val found = resolve(path, from ? emscripten::val(*from) : emscripten::val::undefined());
      if (found.isUndefined() || found.isNull()) return std::nullopt;
      std::vector<dd::io::IncludedFile> files;
      const auto n = found["length"].as<unsigned>();
      for (unsigned i = 0; i < n; ++i) {
        emscripten::val f = found[i];
        files.push_back({f["path"].as<std::string>(), f["text"].as<std::string>()});
      }
      return files;
    };
  }
  auto r = dd::io::import_diagram(data, *format, options);
  if (!r) return error_json(r.error().message);
  dd::Json json = dd::io::to_json(*r);
  json.set("source", dd::Json(dd::dsl::print(r->model, dd::dsl::kImportPrintOptions)));
  return json.dump();
}

/// Export pages from JSON: `[{ view, nodes, edges, lanes?, ownDrawing?, sequence? }]` with the
/// shapes of `Geometry` (`sequence` as `to_json(const SequenceGeometry&)` writes it).
std::optional<std::vector<dd::io::DrawioPage>> pages_from_json(const std::string& pages_json) {
  auto pj = dd::Json::parse(pages_json);
  if (!pj || !pj->is_array()) return std::nullopt;
  auto num = [](const dd::Json* j) { return j && j->is_number() ? j->as_number() : 0.0; };
  std::vector<dd::io::DrawioPage> pages;
  for (const auto& p : pj->as_array()) {
    dd::io::DrawioPage page;
    if (const dd::Json* v = p.get("view"); v && v->is_string()) page.view = v->as_string();
    if (const dd::Json* nodes = p.get("nodes"); nodes && nodes->is_object())
      for (const auto& [id, b] : nodes->as_object())
        page.nodes.set(id, dd::Box{num(b.get("x")), num(b.get("y")), num(b.get("width")), num(b.get("height"))});
    if (const dd::Json* edges = p.get("edges"); edges && edges->is_object())
      for (const auto& [id, e] : edges->as_object()) {
        dd::EdgeRoute r;
        if (const dd::Json* pts = e.get("points"); pts && pts->is_array())
          for (const auto& pt : pts->as_array()) r.points.push_back({num(pt.get("x")), num(pt.get("y"))});
        page.edges.set(id, std::move(r));
      }
    if (const dd::Json* lanes = p.get("lanes"); lanes && lanes->is_object())
      for (const auto& [id, side] : lanes->as_object())
        if (side.is_bool()) page.lanes[id] = side.as_bool();
    if (const dd::Json* own = p.get("ownDrawing"); own && own->is_bool()) page.own_drawing = own->as_bool();
    if (const dd::Json* seq = p.get("sequence"); seq && seq->is_object()) page.sequence = dd::sequence_from_json(*seq);
    pages.push_back(std::move(page));
  }
  return pages;
}

dd::Json pages_to_json(const std::vector<dd::io::DrawioPage>& pages) {
  dd::Json::Array out;
  for (const auto& page : pages) {
    dd::Json::Object nodes, edges;
    for (const auto& id : page.nodes.keys()) {
      nodes.emplace_back(id, dd::to_json(*page.nodes.find(id)));
    }
    for (const auto& id : page.edges.keys()) {
      dd::Json::Array points;
      for (const auto& p : page.edges.find(id)->points) points.emplace_back(dd::Json::Object{{"x", p.x}, {"y", p.y}});
      edges.emplace_back(id, dd::Json(dd::Json::Object{{"points", std::move(points)}}));
    }
    dd::Json lanes = dd::Json::object();
    for (const auto& [id, side] : page.lanes) lanes.add(id, dd::Json(side));
    dd::Json::Object entry{
        {"view", page.view}, {"nodes", std::move(nodes)}, {"edges", std::move(edges)}, {"lanes", std::move(lanes)}};
    if (page.own_drawing) entry.emplace_back("ownDrawing", true);
    if (page.sequence) entry.emplace_back("sequence", dd::to_json(*page.sequence));
    out.emplace_back(std::move(entry));
  }
  return dd::Json(std::move(out));
}

/// draw.io XML with the art of the libraries the model uses: a library kind's outline and notation.
std::string drawio_with_libraries(const dd::Model& model, const std::vector<dd::io::DrawioPage>& pages) {
  return dd::io::export_drawio(model, pages, resolve_libraries(model).set.renderer());
}

/// `exportDrawio(modelJson, pagesJson)` / `exportBpmn(modelJson, pagesJson)`: `{ xml }` or `{ error }`.
template <std::string (*Export)(const dd::Model&, const std::vector<dd::io::DrawioPage>&)>
std::string export_pages(const std::string& model_json, const std::string& pages_json) {
  auto mj = dd::Json::parse(model_json);
  if (!mj) return error_json(mj.error().message);
  auto model = dd::model_from_json(*mj);
  if (!model) return error_json(model.error().message);
  auto pages = pages_from_json(pages_json);
  if (!pages) return error_json("pages must be an array");
  return dd::Json(dd::Json::Object{{"xml", Export(*model, *pages)}}).dump();
}

/// `bpmnFixedPages(modelJson)`: the pages of views with fixed geometry, as `exportBpmn` takes them.
std::string bpmn_fixed_pages(const std::string& model_json) {
  auto mj = dd::Json::parse(model_json);
  if (!mj) return error_json(mj.error().message);
  auto model = dd::model_from_json(*mj);
  if (!model) return error_json(model.error().message);
  return dd::Json(dd::Json::Object{{"pages", pages_to_json(dd::io::fixed_pages(*model))}}).dump();
}

template <std::ranges::input_range Strings>
dd::Json strings_json(const Strings& v) {
  dd::Json out = dd::Json::array();
  for (const auto& s : v) out.push(s);
  return out;
}

/// A sequence view's steps for its canvas: `{ lines: [{ kind, depth, row, end }], gaps, hits:
/// [{ box, line, message? }], lifelines: { id: { x, top, bottom } }, messages: [[{ x, y }]], left,
/// right }` (see dd::SequenceGeometry; `kind` is step, open, section or close).
dd::Json sequence_steps_json(const dd::SequenceGeometry& seq) {
  dd::Json lines = dd::Json::array(), gaps = dd::Json::array(), hits = dd::Json::array(), messages = dd::Json::array();
  constexpr std::array<const char*, 4> kKinds{"step", "open", "section", "close"};
  for (const auto& l : seq.lines)
    lines.push(dd::Json(dd::Json::Object{{"kind", kKinds[static_cast<std::size_t>(l.kind)]},
                                         {"depth", static_cast<double>(l.depth)},
                                         {"row", static_cast<double>(l.row)},
                                         {"end", static_cast<double>(l.end)}}));
  for (double g : seq.gaps) gaps.push(g);
  for (const auto& h : seq.hits) {
    dd::Json hit(dd::Json::Object{{"box", dd::to_json(h.box)}, {"line", static_cast<double>(h.line)}});
    if (h.message) hit.add("message", static_cast<double>(*h.message));
    hits.push(std::move(hit));
  }
  dd::Json lifelines = dd::Json::object();
  for (const auto& id : seq.lifelines.keys()) {
    const dd::Lifeline& l = *seq.lifelines.find(id);
    lifelines.add(id, dd::Json(dd::Json::Object{{"x", l.x}, {"top", l.top}, {"bottom", l.bottom}}));
  }
  for (const auto& m : seq.messages) {
    dd::Json points = dd::Json::array();
    for (const auto& p : m.points) points.push(dd::Json(dd::Json::Object{{"x", p.x}, {"y", p.y}}));
    messages.push(std::move(points));
  }
  return dd::Json(dd::Json::Object{{"lines", std::move(lines)},
                                   {"gaps", std::move(gaps)},
                                   {"hits", std::move(hits)},
                                   {"lifelines", std::move(lifelines)},
                                   {"messages", std::move(messages)},
                                   {"left", seq.left},
                                   {"right", seq.right}});
}

/// The document facade for UIs: source text, parse, layouts and canvas gestures. Every method
/// that changes the document returns the text update (`{ source, edits, model, minimal,
/// diagnostics }`, offsets in UTF-16) so the text editor can apply it as a transaction, and
/// tells the listener: `listener(type, json)` with `change` (`{ update, state }`, `update` null
/// when the host set the text) or `libraries` (`{}`: shapes were resolved again).
class Session {
 public:
  Session(const std::string& source, const std::string& path, emscripten::val listener)
      : s_(source, [path](const dd::Model& model) { return resolve_libraries_for(model, path).set.renderer(); }),
        listener_(std::move(listener)),
        path_(path) {
    // The facts of a library on disk or added are read and checked as a built-in library's.
    s_.set_parse_options([path](const dd::Model& model) {
      return dd::library::parse_options(
          std::make_shared<const dd::library::LibrarySet>(resolve_libraries_for(model, path).set));
    });
    if (listener_.isUndefined() || listener_.isNull()) return;
    s_.set_listener([this](const dd::editor::SessionEvent& e) {
      if (e.kind == dd::editor::SessionEvent::Kind::Libraries) {
        listener_(std::string("libraries"), std::string("{}"));
        return;
      }
      std::string before(e.before);
      dd::Json event(dd::Json::Object{{"update", e.update ? dd::dsl::to_json(*e.update, before) : dd::Json()},
                                      {"state", state_json()}});
      listener_(std::string("change"), event.dump());
    });
  }

  // The completion list's source points back at the session.
  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;

  [[nodiscard]] std::string source() const { return s_.source(); }
  /// Draws library shapes again after the host added libraries.
  void refreshLibraries() { s_.refresh_libraries(); }
  void setSource(const std::string& source) { s_.set_source(source); }

  /// `{ model, diagnostics, views: [{ id, algorithm }] }` for the panes around the canvas.
  [[nodiscard]] std::string state() const { return state_json().dump(); }

  /// `{ view, content, viewBox, width, height, algorithm, nodes, edges, rotations, lanes, ignoredHints,
  /// elements, containers, relationships, ports, parents, scope, attached, holders, rowTables, ends,
  /// groups, decorations }`.
  std::string render(const std::string& view_id) {
    auto r = s_.render(view_id);
    if (!r) return error_json(r.error().message);
    dd::Json nodes = dd::Json::object(), edges = dd::Json::object(), ignored = dd::Json::array();
    for (const auto& id : r->geometry.nodes.keys()) nodes.add(id, dd::to_json(*r->geometry.nodes.find(id)));
    for (const auto& id : r->geometry.edges.keys()) edges.add(id, dd::to_json(*r->geometry.edges.find(id)));
    for (const auto& h : r->geometry.ignored_hints) ignored.push(dd::to_json(h));
    dd::Json rotations = dd::Json::object();
    for (const auto& id : r->geometry.rotations.keys()) rotations.add(id, *r->geometry.rotations.find(id));
    dd::Json lanes = dd::Json::object();
    for (const auto& [id, side] : r->geometry.lanes) lanes.add(id, dd::Json(side));
    std::vector<std::string> elements, relationships, containers;
    dd::Json ports = dd::Json::object(), parent_of = dd::Json::object(), row_tables = dd::Json::object();
    for (const auto& [row, table] : r->geometry.row_tables) row_tables.add(row, dd::Json(table));
    for (const auto& e : r->view.elements) {
      elements.push_back(e.id);
      if (!e.parent) continue;
      parent_of.add(e.id, dd::Json(*e.parent));
      if (r->view.is_port(e.id)) ports.add(e.id, dd::Json(*e.parent));
      else containers.push_back(*e.parent);
    }
    const auto roles = dd::editor::reparent_roles(*r);
    dd::Json ends = dd::Json::object();
    for (const auto& rel : r->view.relationships) {
      relationships.push_back(rel.id);
      if (!rel.implied)
        ends.add(rel.id, dd::Json(dd::Json::Object{{"source", rel.source.element}, {"target", rel.target.element}}));
    }
    // A line drawn as connectors is shown too; its parts are `connector:source:<id>` and
    // `connector:target:<id>` in nodes and edges.
    for (const auto& c : r->view.connectors) {
      relationships.push_back(c.relationship.id);
      if (!c.relationship.implied)
        ends.add(c.relationship.id, dd::Json(dd::Json::Object{{"source", c.relationship.source.element},
                                                              {"target", c.relationship.target.element}}));
    }
    // The `group` blocks drawn as boxes, as the canvas selects and moves them (dd::editor::DrawnGroup).
    dd::Json groups = dd::Json::array();
    for (auto& g : dd::editor::drawn_groups(*r))
      groups.push(dd::Json(dd::Json::Object{{"id", std::move(g.id)},
                                            {"name", std::move(g.name)},
                                            {"node", std::move(g.node)},
                                            {"members", strings_json(g.members)}}));
    // The notes, text, boxes and legends drawn, as the canvas selects and moves them
    // (dd::editor::DrawnDecoration).
    dd::Json decorations = dd::Json::array();
    for (auto& d : dd::editor::drawn_decorations(*r))
      decorations.push(dd::Json(dd::Json::Object{{"index", d.index},
                                                 {"kind", std::string(dd::decoration_word(d.kind))},
                                                 {"box", dd::to_json(d.box)},
                                                 {"front", d.front},
                                                 {"movable", d.movable},
                                                 {"name", std::move(d.name)}}));
    // A sequence view's steps, for its canvas to pick and move (see dd::SequenceGeometry).
    dd::Json sequence;
    if (const auto& seq = r->geometry.sequence; seq && r->view.view.layout.algorithm == "sequence")
      sequence = sequence_steps_json(*seq);
    return dd::Json(dd::Json::Object{{"view", view_id},
                                     {"content", r->scene.content},
                                     {"viewBox", r->scene.view_box},
                                     {"width", r->scene.width},
                                     {"height", r->scene.height},
                                     {"algorithm", r->view.view.layout.algorithm},
                                     {"nodes", nodes},
                                     {"edges", edges},
                                     {"rotations", rotations},
                                     {"lanes", lanes},
                                     {"ignoredHints", ignored},
                                     {"elements", strings_json(elements)},
                                     {"containers", strings_json(containers)},
                                     {"relationships", strings_json(relationships)},
                                     {"ports", ports},
                                     {"parents", parent_of},
                                     {"scope", r->view.view.scope ? dd::Json(*r->view.view.scope) : dd::Json()},
                                     {"attached", strings_json(roles.attached)},
                                     {"holders", strings_json(roles.holders)},
                                     {"rowTables", row_tables},
                                     {"ends", ends},
                                     {"groups", std::move(groups)},
                                     {"decorations", std::move(decorations)},
                                     {"sequence", std::move(sequence)}})
        .dump();
  }

  std::string apply(const std::string& operation_json) {
    auto json = dd::Json::parse(operation_json);
    if (!json) return error_json(json.error().message);
    auto op = dd::operation_from_json(*json);
    if (!op) return error_json(op.error().message);
    std::string before = s_.source();  // a copy: apply() replaces the text the edits refer to
    return update(before, s_.apply(*op));
  }

  std::string drop(const std::string& view_id, const std::string& id, double x, double y, double width, double height,
                   bool freeform) {
    std::string before = s_.source();
    auto r = s_.drop(view_id, id, dd::Box{x, y, width, height}, freeform);
    if (!r) return error_json(r.error().message);
    if (!*r) return "null";
    return dd::dsl::to_json(**r, before).dump();
  }

  /// A node dropped into another container, or out of its own (`parent` empty: to the top level):
  /// `{ id, update }` (`id` is the element's id afterwards), or `null` when it is in `parent`
  /// already.
  std::string reparent(const std::string& view_id, const std::string& id, const std::string& parent, double x,
                       double y, double width, double height, bool freeform) {
    std::string before = s_.source();
    auto r = s_.reparent(view_id, id, parent.empty() ? std::nullopt : std::optional<dd::ElementId>(parent),
                         dd::Box{x, y, width, height}, freeform);
    if (!r) return error_json(r.error().message);
    if (!*r) return "null";
    return dd::Json(dd::Json::Object{{"id", (*r)->id}, {"update", dd::dsl::to_json((*r)->update, before)}}).dump();
  }

  /// A node resized (`pin … size` in a fixed view, `size …` in others): the text update, or `null`
  /// when nothing changed.
  std::string resize(const std::string& view_id, const std::string& id, double x, double y, double width,
                     double height) {
    std::string before = s_.source();
    auto r = s_.resize(view_id, id, dd::Box{x, y, width, height});
    if (!r) return error_json(r.error().message);
    if (!*r) return "null";
    return dd::dsl::to_json(**r, before).dump();
  }

  /// Elements sized to fit their content (`ids_json`: `["id", …]`; their `size` hints and the sizes
  /// of their pins go): the text update, or `null` when nothing changed.
  std::string fit(const std::string& view_id, const std::string& ids_json) {
    auto ids = parse_ids(ids_json);
    if (!ids) return error_json(ids.error().message);
    std::string before = s_.source();
    auto r = s_.fit(view_id, *ids);
    if (!r) return error_json(r.error().message);
    if (!*r) return "null";
    return dd::dsl::to_json(**r, before).dump();
  }

  /// Several elements dragged together by (`dx`, `dy`) (`ids_json`: `["id", …]`), as one change
  /// (see `move_operation`): the text update, or `null` when nothing changed. A non-finite offset
  /// is an error.
  std::string move(const std::string& view_id, const std::string& ids_json, double dx, double dy) {
    auto ids = parse_ids(ids_json);
    if (!ids) return error_json(ids.error().message);
    std::string before = s_.source();
    auto r = s_.move(view_id, *ids, dd::Point{dx, dy});
    if (!r) return error_json(r.error().message);
    if (!*r) return "null";
    return dd::dsl::to_json(**r, before).dump();
  }

  /// A note, text, box or legend of the view (its index) dragged so its top-left corner is at
  /// `x`, `y` (`at X, Y` in place of its anchor): the text update, or `null`.
  std::string moveDecoration(const std::string& view_id, double index, double x, double y) {
    if (!whole_index(index)) return error_json("A decoration's index is a whole number");
    std::string before = s_.source();
    auto r = s_.move_decoration(view_id, static_cast<std::size_t>(index), dd::Point{x, y});
    if (!r) return error_json(r.error().message);
    if (!*r) return "null";
    return dd::dsl::to_json(**r, before).dump();
  }

  /// A node turned `degrees` clockwise (`rotate …`; 0 removes it): the text update, or `null`.
  std::string rotate(const std::string& view_id, const std::string& id, double degrees) {
    std::string before = s_.source();
    auto r = s_.rotate(view_id, id, degrees);
    if (!r) return error_json(r.error().message);
    if (!*r) return "null";
    return dd::dsl::to_json(**r, before).dump();
  }

  /// A line drawn as a pair of connectors labelled `label` (`connector "A" …`): the text update,
  /// or `null`.
  std::string drawAsConnectors(const std::string& view_id, const std::string& id, const std::string& label) {
    return set_connector(view_id, id, label);
  }
  /// A line drawn as connectors drawn as a line again: the text update, or `null`.
  std::string drawAsLine(const std::string& view_id, const std::string& id) {
    return set_connector(view_id, id, std::nullopt);
  }
  /// The label of the line's connectors in a view (a JSON string), or `null` for a line.
  [[nodiscard]] std::string connectorLabel(const std::string& view_id, const std::string& id) const {
    auto label = dd::editor::connector_label(s_.model(), view_id, id);
    return label ? dd::Json(*label).dump() : "null";
  }
  /// A label no connector in the view has yet (A, B, … then A1, …).
  [[nodiscard]] std::string freeConnectorLabel(const std::string& view_id) const {
    return dd::editor::free_connector_label(s_.model(), view_id);
  }

  /// Bend points dragged in a fixed view (`[{ x, y }, …]`): the text update, or `null`.
  std::string reroute(const std::string& view_id, const std::string& id, const std::string& points_json) {
    auto json = dd::Json::parse(points_json);
    if (!json || !json->is_array()) return error_json("Bend points must be a JSON array");
    std::vector<dd::Point> points;
    for (const auto& p : json->as_array()) {
      const dd::Json* x = p.get("x");
      const dd::Json* y = p.get("y");
      if (!x || !y || !x->is_number() || !y->is_number()) return error_json("A bend point needs x and y");
      points.push_back({x->as_number(), y->as_number()});
    }
    std::string before = s_.source();
    auto r = s_.reroute(view_id, id, points);
    if (!r) return error_json(r.error().message);
    if (!*r) return "null";
    return dd::dsl::to_json(**r, before).dump();
  }

  /// The hint a drop would write (JSON), or `null`.
  std::string dropHint(const std::string& view_id, const std::string& id, double x, double y, double width,
                       double height, bool freeform) {
    auto r = s_.drop_hint(view_id, id, dd::Box{x, y, width, height}, freeform);
    if (!r) return error_json(r.error().message);
    return *r ? dd::to_json(**r).dump() : "null";
  }

  /// A view as a page of a draw.io or BPMN export: in the library's own drawing when its notation
  /// draws other elements and lines than the model's (Chen's diamonds), which the export cannot
  /// write. The canvas's view is laid out again afterwards by the caller's next render.
  std::string exportPage(const std::string& view_id) {
    const dd::View* view = s_.model().views.find(view_id);
    const bool own_drawing = view && dd::notation_redraws(s_.art(), view->notation);
    auto r = s_.render(view_id, !own_drawing);
    if (!r) return error_json(r.error().message);
    std::vector<dd::io::DrawioPage> page{{view_id, std::move(r->geometry.nodes), std::move(r->geometry.edges),
                                          std::move(r->geometry.lanes), own_drawing,
                                          std::move(r->geometry.sequence)}};
    return pages_to_json(page).as_array().front().dump();
  }

  std::string exportSvg(const std::string& view_id) {
    auto r = s_.export_svg(view_id);
    if (!r) return error_json(r.error().message);
    return dd::Json(dd::Json::Object{{"svg", *r}}).dump();
  }

  std::string connect(const std::string& source, const std::string& target, const std::string& label) {
    std::string before = s_.source();
    return update(before, s_.connect(source, target, label.empty() ? std::nullopt : std::optional(label)));
  }

  /// `{ id, update }` (`id` is the relationship's id afterwards), or `null` when the end is
  /// already on `element`. `end` is "source" or "target".
  std::string reconnect(const std::string& id, const std::string& end, const std::string& element) {
    if (end != "source" && end != "target") return error_json("End must be \"source\" or \"target\"");
    auto which = end == "source" ? dd::editor::End::Source : dd::editor::End::Target;
    std::string before = s_.source();
    auto r = s_.reconnect(id, which, dd::Endpoint{element});
    if (!r) return error_json(r.error().message);
    if (!*r) return "null";
    return dd::Json(dd::Json::Object{{"id", (*r)->id}, {"update", dd::dsl::to_json((*r)->update, before)}}).dump();
  }

  /// `{ id, update }`
  std::string create(const std::string& kind, const std::string& parent, const std::string& name,
                     const std::string& shape) {
    std::string before = s_.source();
    auto r = s_.create(kind, parent.empty() ? std::nullopt : std::optional(parent),
                       name.empty() ? std::nullopt : std::optional(name),
                       shape.empty() ? std::nullopt : std::optional(shape));
    if (!r) return error_json(r.error().message);
    return dd::Json(dd::Json::Object{{"id", r->first}, {"update", dd::dsl::to_json(r->second, before)}}).dump();
  }

  /// `selectionJson`: `{ elements: [...], relationships: [...], groups?: [...], decorations?: [...] }`.
  static dd::Result<dd::editor::Selection> read_selection(const std::string& selection_json) {
    auto json = dd::Json::parse(selection_json);
    if (!json) return json.error();
    dd::editor::Selection selection;
    auto read = [&](const char* key, std::vector<std::string>& into) {
      if (const dd::Json* list = json->get(key); list && list->is_array())
        for (const auto& item : list->as_array())
          if (item.is_string()) into.push_back(item.as_string());
    };
    read("elements", selection.elements);
    read("relationships", selection.relationships);
    read("groups", selection.groups);
    if (const dd::Json* list = json->get("decorations"); list && list->is_array())
      for (const auto& item : list->as_array())
        if (item.is_number() && whole_index(item.as_number()))
          selection.decorations.push_back(static_cast<std::size_t>(item.as_number()));
    return selection;
  }

  /// `selectionJson` as read_selection reads it; the decorations are view `view_id`'s, by index.
  std::string remove(const std::string& selection_json, const std::string& view_id) {
    auto selection = read_selection(selection_json);
    if (!selection) return error_json(selection.error().message);
    std::string before = s_.source();
    auto r = s_.remove(*selection, view_id);
    if (!r) return error_json(r.error().message);
    if (!*r) return "null";
    return dd::dsl::to_json(**r, before).dump();
  }

  /// The predefined styles view `view_id`'s theme offers, as the inspector's swatches for the
  /// selection (`selectionJson` as `remove` takes it): `[{ tag, fill, stroke, text, on }]`, a
  /// colour the style does not set "" (dd::editor::style_swatches).
  std::string styleSwatches(const std::string& view_id, const std::string& selection_json) const {
    auto selection = read_selection(selection_json);
    if (!selection) return error_json(selection.error().message);
    dd::Json::Array out;
    for (const auto& s : dd::editor::style_swatches(s_.model(), *selection, s_.tag_looks(view_id)))
      out.emplace_back(dd::Json::Object{{"tag", dd::Json(s.tag)},
                                        {"fill", dd::Json(s.fill)},
                                        {"stroke", dd::Json(s.stroke)},
                                        {"text", dd::Json(s.text)},
                                        {"on", dd::Json(s.on)}});
    return dd::Json(std::move(out)).dump();
  }

  /// A swatch clicked: gives the selection the predefined style `tag`, or takes it off when every
  /// selected item has it (dd::editor::tag_look_operation). The update, or null.
  std::string setStyleTag(const std::string& view_id, const std::string& selection_json, const std::string& tag) {
    auto selection = read_selection(selection_json);
    if (!selection) return error_json(selection.error().message);
    std::string before = s_.source();
    auto r = s_.set_tag_look(view_id, *selection, tag);
    if (!r) return error_json(r.error().message);
    if (!*r) return "null";
    return dd::dsl::to_json(**r, before).dump();
  }

  // Views (see dd::editor::add_view_operation and friends). Names are trimmed as typed.

  /// A free id for a new view: `view1`, `view2`, …
  std::string freshViewId() const { return dd::editor::fresh_view_id(s_.model()); }
  /// The name a line without one gets when it is given a style, as a route gets one: from its
  /// label, else its ends (`a_b`), not taken yet. Empty for no such line. For a line with no name
  /// only: a named line's own name counts as taken.
  [[nodiscard]] std::string lineName(const std::string& id) const {
    const auto* line = s_.model().relationships.find(id);
    return line ? dd::dsl::routed_line_name(s_.model(), *line, dd::dsl::taken_line_names(s_.model())) : std::string();
  }
  /// Whether element `id` is a port: its kind is `port`, or built on it here or in a library.
  [[nodiscard]] bool isPort(const std::string& id) const { return s_.is_port(id); }
  /// Whether element `id` is drawn with a body apart from its header or tab, which `bodyFill`
  /// colours: a frame, a swimlane, a UML container holding others.
  [[nodiscard]] bool takesBodyFill(const std::string& id) const { return s_.takes_body_fill(id); }

  /// The alias a new `use` of library `name` gets, as the native apps' Add and the unknown-kind
  /// hint give it (dd::library::new_library_use): `fc` for the flowchart library, `fc2`… when taken.
  std::string newLibraryAlias(const std::string& name) const {
    return dd::library::new_library_use(s_.parsed().model, name).alias;
  }

  /// Where Add puts a new element of `kind` while `selected` is the one element selected (an
  /// attribute into an entity, or beside an attribute); "" for the view's scope
  /// (editor::Session::row_parent).
  std::string rowParent(const std::string& view, const std::string& kind, const std::string& selected) const {
    return s_.row_parent(view, kind, selected.empty() ? std::nullopt : std::optional<std::string>(selected)).value_or("");
  }

  /// Adds view `id` (of `scope`, "" for the whole model); writes the implied default view first
  /// when the text declares none.
  std::string addView(const std::string& id, const std::string& scope) {
    auto op = dd::editor::add_view_operation(s_.parsed().model, std::string(dd::trim(id)),
                                             scope.empty() ? std::nullopt : std::optional(scope));
    if (!op) return error_json(op.error().message);
    std::string before = s_.source();  // a copy: apply() replaces the text the edits refer to
    return update(before, s_.apply(*op));
  }

  std::string removeView(const std::string& id) {
    auto op = dd::editor::remove_view_operation(s_.parsed().model, id);
    if (!op) return error_json(op.error().message);
    std::string before = s_.source();  // a copy: apply() replaces the text the edits refer to
    return update(before, s_.apply(*op));
  }

  /// The steps panel of scenario `id`: `{ rows: [{ kind, depth, text, canMoveUp, canMoveDown }],
  /// templates: [{ label, text }] }` (see dd::editor::scenario_steps).
  [[nodiscard]] std::string scenarioSteps(const std::string& id) const {
    static constexpr const char* kKinds[] = {"step", "frame", "section", "coregion"};
    dd::Json rows = dd::Json::array();
    for (const auto& r : dd::editor::scenario_steps(s_.parsed().model, id))
      rows.as_array().emplace_back(dd::Json::Object{{"kind", kKinds[static_cast<int>(r.kind)]},
                                                    {"depth", static_cast<double>(r.depth)},
                                                    {"text", r.text},
                                                    {"canMoveUp", r.can_move_up},
                                                    {"canMoveDown", r.can_move_down}});
    dd::Json templates = dd::Json::array();
    for (const auto& t : dd::editor::step_templates(s_.parsed().model, id))
      templates.as_array().emplace_back(dd::Json::Object{{"label", t.label}, {"text", t.text}});
    return dd::Json(dd::Json::Object{{"rows", std::move(rows)}, {"templates", std::move(templates)}}).dump();
  }

  /// A steps panel's edit of scenario `id` (see dd::editor::edit_scenario_steps): `edit` is
  /// `insert`, `replace`, `remove`, `moveUp` or `moveDown`, `row` a row's index or -1 for none.
  /// `{ row, update }`, `row` the row to select afterwards (null for none) and `update` null when
  /// nothing changed.
  std::string editSteps(const std::string& id, const std::string& edit, double row, const std::string& text) {
    dd::editor::StepEdit e{};
    if (edit == "insert") e = dd::editor::StepEdit::Insert;
    else if (edit == "replace") e = dd::editor::StepEdit::Replace;
    else if (edit == "remove") e = dd::editor::StepEdit::Remove;
    else if (edit == "moveUp") e = dd::editor::StepEdit::MoveUp;
    else if (edit == "moveDown") e = dd::editor::StepEdit::MoveDown;
    else return error_json("Unknown step edit \"" + edit + "\"");
    std::optional<std::size_t> at;
    if (row >= 0 && row < 1e9) at = static_cast<std::size_t>(row);
    std::string before = s_.source();  // a copy: the edit replaces the text its edits refer to
    auto change = s_.edit_steps(id, e, at, text);
    if (!change) return error_json(change.error().message);
    if (!*change) return dd::Json(dd::Json::Object{{"row", at ? dd::Json(static_cast<double>(*at)) : dd::Json()},
                                                   {"update", dd::Json()}})
                             .dump();
    const auto& selected = (*change)->row;
    return dd::Json(dd::Json::Object{{"row", selected ? dd::Json(static_cast<double>(*selected)) : dd::Json()},
                                     {"update", dd::dsl::to_json((*change)->update, before)}})
        .dump();
  }

  /// A sequence view canvas's edit of scenario `id` (see dd::editor::edit_scenario_on_canvas):
  /// `gesture` is `{ kind: "move" | "add" | "reconnect" | "remove", line, gap, row, end, from, to }`.
  /// `{ row, update }` as editSteps.
  std::string editStepsOnCanvas(const std::string& id, const std::string& gesture_json) {
    auto json = dd::Json::parse(gesture_json);
    if (!json || !json->is_object()) return error_json("A step gesture is a JSON object");
    dd::editor::StepGesture g;
    const dd::Json* kind = json->get("kind");
    const std::string k = kind && kind->is_string() ? kind->as_string() : "";
    if (k == "move") g.kind = dd::editor::StepGesture::Kind::Move;
    else if (k == "add") g.kind = dd::editor::StepGesture::Kind::Add;
    else if (k == "reconnect") g.kind = dd::editor::StepGesture::Kind::Reconnect;
    else if (k == "remove") g.kind = dd::editor::StepGesture::Kind::Remove;
    else return error_json("Unknown step gesture \"" + k + "\"");
    // A whole number from 0 the gesture needs; nullopt when it is missing or not one.
    auto index = [&](const char* key) -> std::optional<std::size_t> {
      const dd::Json* v = json->get(key);
      if (!v || !v->is_number()) return std::nullopt;
      if (!whole_index(v->as_number())) return std::nullopt;
      return static_cast<std::size_t>(v->as_number());
    };
    auto text = [&](const char* key) {
      const dd::Json* v = json->get(key);
      return v && v->is_string() ? v->as_string() : std::string();
    };
    using Kind = dd::editor::StepGesture::Kind;
    const auto line = index("line"), gap = index("gap"), row = index("row");
    if (g.kind == Kind::Move && !line) return error_json("A step move needs a line");
    if ((g.kind == Kind::Move || g.kind == Kind::Add) && !gap) return error_json("A step gesture needs a gap");
    if ((g.kind == Kind::Reconnect || g.kind == Kind::Remove) && !row) return error_json("A step gesture needs a row");
    g.line = line.value_or(0);
    g.gap = gap.value_or(0);
    g.row = row.value_or(0);
    g.source_end = text("end") == "source";
    g.from = text("from");
    g.to = text("to");
    std::string before = s_.source();
    auto change = s_.edit_steps_on_canvas(id, g);
    if (!change) return error_json(change.error().message);
    if (!*change) return dd::Json(dd::Json::Object{{"row", dd::Json()}, {"update", dd::Json()}}).dump();
    const auto& selected = (*change)->row;
    return dd::Json(dd::Json::Object{{"row", selected ? dd::Json(static_cast<double>(*selected)) : dd::Json()},
                                     {"update", dd::dsl::to_json((*change)->update, before)}})
        .dump();
  }

  /// The text update, or `null` when the name stays.
  std::string renameView(const std::string& id, const std::string& to) {
    auto op = dd::editor::rename_view_operation(s_.parsed().model, id, std::string(dd::trim(to)));
    if (!op) return error_json(op.error().message);
    if (!*op) return "null";
    std::string before = s_.source();  // a copy: apply() replaces the text the edits refer to
    return update(before, s_.apply(**op));
  }

  /// Renames an element (see dd::editor::rename_element): `to` replaces the last part of its id and
  /// every reference follows. `{ id, update }`, with `id` the element's id afterwards and `update`
  /// null when the name stays.
  std::string renameElement(const std::string& id, const std::string& to) {
    std::string before = s_.source();  // a copy: the rename replaces the text the edits refer to
    auto r = s_.rename_element(id, dd::trim(to));
    if (!r) return error_json(r.error().message);
    if (!*r) return dd::Json(dd::Json::Object{{"id", id}, {"update", dd::Json()}}).dump();
    return dd::Json(dd::Json::Object{{"id", (*r)->id}, {"update", dd::dsl::to_json((*r)->update, before)}}).dump();
  }

  /// The fields an inspector's edit of an element would refuse (see dd::editor::element_problems),
  /// without changing anything: `{ field: message }`, `{}` when it applies. `element_json` is the
  /// element with the typed fields applied, `local_id` the Id field as typed.
  std::string elementProblems(const std::string& element_json, const std::string& local_id) const {
    auto json = dd::Json::parse(element_json);
    if (!json) return error_json(json.error().message);
    auto element = typed_element(std::move(*json));
    if (!element) return error_json(element.error().message);
    auto problems = dd::editor::element_problems(s_.source(), s_.parsed(), *element, dd::trim(local_id), s_.art().kinds);
    add_fact_problem(problems, s_.model().elements.find(element->id), *element);
    return problems_json(problems);
  }

  /// The element an inspector's edit wrote (`element_json`), with its facts that name elements by
  /// their ids marked as naming them when its facts differ from the element's now
  /// (dd::library::mark_element_facts), as the native apps' Document::update_fields does, so the
  /// text writes the shortest name that reaches each.
  [[nodiscard]] std::string markElementFacts(const std::string& element_json) const {
    auto json = dd::Json::parse(element_json);
    if (!json) return error_json(json.error().message);
    auto element = dd::element_from_json(*json);
    if (!element) return error_json(element.error().message);
    if (const dd::Element* existing = s_.model().elements.find(element->id))
      dd::library::mark_element_facts(s_.model(), *existing, *element, libraries());
    return dd::to_json(*element).dump();
  }

  /// What the facts of element `id`'s kind take, for the Facts field's hint (dd::library::facts_hint).
  [[nodiscard]] std::string elementFactsHint(const std::string& id) const {
    const dd::Element* e = s_.model().elements.find(id);
    if (!e) return "";
    const auto& set = libraries();
    return dd::library::facts_hint(
        dd::library::element_fact_specs(s_.model().kinds, e->written_kind(), set.lookup(), set.kind_bases()));
  }

  /// The facts of element `id`'s kind that name an element, each with the elements its picker
  /// offers (dd::library::element_fact_choices), unsaid (`""`) first:
  /// `[{ fact, description, choices: [{ value, label }] }]`.
  [[nodiscard]] std::string elementFactPickers(const std::string& id) const {
    dd::Json out = dd::Json::array();
    const dd::Element* e = s_.model().elements.find(id);
    if (!e) return out.dump();
    for (const auto& found : dd::library::element_fact_choices(s_.model(), *e, libraries())) {
      // First, unsaid, as the native apps' pickers list it (dd::host::FactPicker).
      dd::Json choices = dd::Json::array();
      choices.as_array().emplace_back(dd::Json::Object{{"value", ""}, {"label", "(none)"}});
      for (const auto& option : found.elements)
        choices.as_array().emplace_back(dd::Json::Object{{"value", option.id}, {"label", option.label}});
      out.as_array().emplace_back(dd::Json::Object{
          {"fact", found.fact}, {"description", found.description}, {"choices", std::move(choices)}});
    }
    return out.dump();
  }

  /// The same for relationship `id`.
  [[nodiscard]] std::string relationshipFactsHint(const std::string& id) const {
    const dd::Relationship* r = s_.model().relationships.find(id);
    if (!r) return "";
    const auto& set = libraries();
    return dd::library::facts_hint(dd::library::relationship_fact_specs(s_.model(), *r, set.lookup(), set.kind_bases()));
  }

  /// The same for a relationship (see dd::editor::relationship_problems): `name` as
  /// updateRelationship takes it.
  std::string relationshipProblems(const std::string& relationship_json, const std::string& name) const {
    auto json = dd::Json::parse(relationship_json);
    if (!json) return error_json(json.error().message);
    auto relationship = dd::relationship_from_json(*json);
    if (!relationship) return error_json(relationship.error().message);
    auto problems = dd::editor::relationship_problems(s_.model(), *relationship,
                                                     name.empty() ? std::nullopt : std::optional(name));
    add_fact_problem(problems, s_.model().relationships.find(relationship->id), *relationship);
    return problems_json(problems);
  }

  // ── Completion in the text pane, through the controller the native apps use ──
  // Offsets are UTF-16, as the text editor counts, in the session's text: the editor sets it
  // (setSource) before it tells of a key. Each returns `{ open, from, to }` (completion_state),
  // and the items are read with completionList only when the editor draws them.

  /// The person typed `inserted` ("" for a deletion) and the caret is at `caret` after it.
  std::string completionTyped(const std::string& inserted, double caret) {
    const std::string& text = s_.source();
    const std::size_t at = byte_at(caret);
    // Most keys neither open nor filter a list.
    const std::size_t typed_from = at >= inserted.size() ? at - inserted.size() : 0;
    const char before = typed_from > 0 ? text[typed_from - 1] : '\0';
    if (!inserted.empty() && !completer_.wants(inserted, before)) return completion_state().dump();
    completer_.text_changed(text, inserted, at);
    return completion_state().dump();
  }
  /// Ctrl+Space (⌥Esc on macOS).
  std::string completionInvoke(double caret) {
    completer_.invoke(s_.source(), byte_at(caret));
    return completion_state().dump();
  }
  /// The caret moved with no typing.
  std::string completionCaret(double caret) {
    completer_.caret_moved(byte_at(caret));
    return completion_state().dump();
  }
  void completionClose() { completer_.close(); }
  /// `{ open, from, to, items: [{ label, kind, detail, insert, field, matched: [[from, to]] }] }`:
  /// the state with the items best first, `matched` the parts of a label the typed word matched.
  /// `insert` is the text an item writes; a snippet's `field` is the part of it selected after.
  [[nodiscard]] std::string completionList() const {
    dd::Json state = completion_state();
    if (!completer_.is_open()) return state.dump();
    dd::Json::Array items;
    items.reserve(completer_.items().size());
    for (const auto& item : completer_.items()) {
      dd::Json::Array matched;
      for (const auto& m : item.matched)
        matched.emplace_back(dd::Json::Array{dd::Json(static_cast<double>(dd::utf16_offset(item.label, m.from))),
                                             dd::Json(static_cast<double>(dd::utf16_offset(item.label, m.to)))});
      const std::string& insert = item.insert.empty() ? item.label : item.insert;
      dd::Json entry(dd::Json::Object{{"label", dd::Json(item.label)},
                                      {"kind", dd::Json(std::string(dd::complete::kind_name(item.kind)))},
                                      {"matched", dd::Json(std::move(matched))}});
      if (item.snippet) {
        // Expanded here, as the native apps do, so every app writes the same text.
        auto expanded = dd::complete::expand_snippet(insert);
        entry.set("field", dd::Json(dd::Json::Array{
                               dd::Json(static_cast<double>(dd::utf16_offset(expanded.text, expanded.first.from))),
                               dd::Json(static_cast<double>(dd::utf16_offset(expanded.text, expanded.first.to)))}));
        entry.set("insert", dd::Json(std::move(expanded.text)));
      } else {
        entry.set("insert", dd::Json(insert));
      }
      if (!item.detail.empty()) entry.set("detail", dd::Json(item.detail));
      items.push_back(std::move(entry));
    }
    state.set("items", dd::Json(std::move(items)));
    return state.dump();
  }

  /// The element whose name is written at `offset` (UTF-16, as the text editor counts), in its
  /// declaration or a reference to it; "" elsewhere.
  std::string elementAt(double offset) {
    if (!(offset >= 0)) return "";
    const std::string& text = s_.source();
    // UTF-16 units never outnumber UTF-8 bytes; clamped, the cast below is defined (Infinity too).
    offset = std::min(offset, static_cast<double>(text.size()));
    auto target = dd::editor::rename_target(s_.parsed(), dd::byte_offset(text, static_cast<std::size_t>(offset)));
    return target && !target->relationship ? target->element : "";
  }

  /// An inspector's edit of a relationship (see dd::editor::update_relationship_operation): `name`
  /// is its explicit id, "" for one derived from its ends. `{ id, update }`, with `id` the
  /// relationship's id afterwards and `update` null when nothing changed.
  std::string updateRelationship(const std::string& relationship_json, const std::string& name) {
    auto json = dd::Json::parse(relationship_json);
    if (!json) return error_json(json.error().message);
    auto relationship = dd::relationship_from_json(*json);
    if (!relationship) return error_json(relationship.error().message);
    std::string before = s_.source(), id;
    auto r = s_.update_relationship(*relationship, name.empty() ? std::nullopt : std::optional(name), &id);
    if (!r) return error_json(r.error().message);
    dd::Json update = *r ? dd::dsl::to_json(**r, before) : dd::Json();
    return dd::Json(dd::Json::Object{{"id", id}, {"update", update}}).dump();
  }

 private:
  static std::string update(const std::string& before, const dd::Result<dd::dsl::SourceUpdate>& r) {
    if (!r) return error_json(r.error().message);
    return dd::dsl::to_json(*r, before).dump();
  }

  /// `{ open, from, to }`: whether the list is open, and the word its items replace (UTF-16).
  [[nodiscard]] dd::Json completion_state() const {
    if (!completer_.is_open()) return dd::Json(dd::Json::Object{{"open", dd::Json(false)}});
    const dd::dsl::Span replaced = completer_.replaced();
    const auto utf16 = [&](std::size_t byte) {
      return dd::Json(static_cast<double>(dd::utf16_offset(s_.source(), byte)));
    };
    return dd::Json(dd::Json::Object{{"open", dd::Json(true)}, {"from", utf16(replaced.from)}, {"to", utf16(replaced.to)}});
  }

  /// A UTF-16 offset into the session's text as a byte offset; a bad one is its end.
  [[nodiscard]] std::size_t byte_at(double caret) const {
    const std::string& text = s_.source();
    if (!(caret >= 0)) return text.size();
    return dd::byte_offset(text, static_cast<std::size_t>(std::min(caret, static_cast<double>(text.size()))));
  }

  /// What fits at `caret` in `text`, with the session's parse when it is of that text.
  [[nodiscard]] dd::complete::Result complete(std::string_view text, std::size_t caret) const {
    const auto& libs = completion_libraries();
    return dd::complete::complete(text, caret, s_.parsed(), s_.source(), &libs);
  }

  /// The document's libraries as completion reads them, and the ones a `use` can name: the
  /// built-in ones and those the person added. Made again when the `use` lines or the added
  /// libraries change.
  [[nodiscard]] const dd::complete::Libraries& completion_libraries() const {
    // The added libraries by name and version: one replaced by another of the same count counts.
    std::string key = dd::library_uses_key(s_.model().libraries);
    for (const auto& b : added_libraries()) {
      const dd::Json* name = b->get("name");
      const dd::Json* version = b->get("version");
      key += '#';
      if (name && name->is_string()) key += name->as_string();
      key += '@';
      if (version && version->is_string()) key += version->as_string();
    }
    if (!completion_libraries_ || completion_libraries_->first != key) {
      auto available = dd::complete::builtin_available();
      for (const auto& b : added_libraries()) {
        const dd::Json* name = b->get("name");
        const dd::Json* version = b->get("version");
        if (!name || !name->is_string() || !version || !version->is_string()) continue;
        const dd::Json* d = b->get("description");
        available.push_back({name->as_string(), version->as_string(),
                             d && d->is_string() ? std::optional(d->as_string()) : std::nullopt});
      }
      completion_libraries_.emplace(std::move(key), dd::complete::Libraries(libraries(), std::move(available)));
    }
    return completion_libraries_->second;
  }

  /// The libraries of the document, resolved as for drawing, by the `use` lines they were
  /// resolved for: an inspector asks on every keystroke.
  [[nodiscard]] const dd::library::LibrarySet& libraries() const {
    std::string key = dd::library_uses_key(s_.model().libraries);
    if (!libraries_ || libraries_->first != key) libraries_.emplace(key, resolve_libraries_for(s_.model(), path_).set);
    return libraries_->second;
  }

  /// The first fact problem of `edited` as `facts`, when its facts are not the ones `existing` has
  /// (the field as shown reports nothing; the text's own diagnostics do).
  template <class Item>
  void add_fact_problem(std::vector<dd::editor::FieldProblem>& problems, const Item* existing, const Item& edited) const {
    if (!existing || existing->facts == edited.facts) return;
    auto facts = dd::library::edited_fact_problems(s_.model(), edited, libraries());
    if (!facts.empty()) problems.push_back({"facts", std::move(facts.front().message)});
  }

  /// A line drawn as connectors labelled `label`, or with nullopt as a line: the text update, or
  /// `null`.
  std::string set_connector(const std::string& view_id, const std::string& id,
                            const std::optional<std::string>& label) {
    std::string before = s_.source();
    auto r = s_.set_connector(view_id, id, label);
    if (!r) return error_json(r.error().message);
    if (!*r) return "null";
    return dd::dsl::to_json(**r, before).dump();
  }

  static std::string problems_json(const std::vector<dd::editor::FieldProblem>& problems) {
    dd::Json::Object out;
    for (const auto& p : problems) out.emplace_back(p.field, dd::Json(p.message));
    return dd::Json(std::move(out)).dump();
  }

  [[nodiscard]] dd::Json state_json() const {
    dd::Json views = dd::Json::array();
    for (const auto& v : s_.model().views)
      views.push(dd::Json(dd::Json::Object{{"id", v.id}, {"algorithm", v.layout.algorithm}}));
    return dd::Json(dd::Json::Object{{"model", dd::to_json(s_.model())},
                                     {"diagnostics", dd::dsl::diagnostics_json(s_.parsed().diagnostics, s_.source())},
                                     {"views", views}});
  }

  dd::editor::Session s_;
  emscripten::val listener_;
  std::string path_;
  mutable std::optional<std::pair<std::string, dd::library::LibrarySet>> libraries_;
  mutable std::optional<std::pair<std::string, dd::complete::Libraries>> completion_libraries_;
  dd::complete::Completer completer_{[this](std::string_view text, std::size_t caret) { return complete(text, caret); }};
};

/// The language server (dd::lsp::Server): `send(messageJson)` hands it one JSON-RPC message;
/// replies and notifications go to `listener(messageJson)`. Libraries resolve on disk when the
/// host gave a file system, otherwise from the added and built-in ones.
class LanguageServer {
 public:
  LanguageServer(emscripten::val listener, const std::string& fallback_dir)
      : listener_(std::move(listener)),
        server_([this](const dd::Json& message) { listener_(message.dump()); },
                disk() ? dd::lsp::disk_resolver(disk(), {added_source()}, fallback_dir)
                       : dd::lsp::memory_resolver({added_source()})) {}

  /// `{}`, or `{ error }` when the message is not JSON.
  std::string send(const std::string& message_json) {
    auto message = dd::Json::parse(message_json);
    if (!message) return error_json(message.error().message);
    server_.handle(*message);
    return "{}";
  }

  /// The exit code once `exit` arrived, else -1.
  [[nodiscard]] int exitCode() const { return server_.exit_code().value_or(-1); }

 private:
  emscripten::val listener_;
  dd::lsp::Server server_;
};

}  // namespace

/// `readStencilSets(text, file)`: draw.io's stencil sources (a set's .xml or stencils.min.js)
/// drawn as SVG: `{ sets: [{ name, file, shapes: [{ style, id, label, width, height, body }],
/// skipped: [{ name, reason }] }], colors: { fill, stroke, glyph } }`.
std::string read_stencil_sets(const std::string& text, const std::string& file) {
  dd::Json::Array sets;
  for (const auto& set : dd::io::read_stencil_sets(text, file)) {
    dd::Json::Array shapes, skipped;
    for (const auto& s : set.shapes)
      shapes.emplace_back(dd::Json::Object{{"style", dd::Json(s.style)},
                                           {"id", dd::Json(s.id)},
                                           {"label", dd::Json(s.label)},
                                           {"width", dd::Json(s.width)},
                                           {"height", dd::Json(s.height)},
                                           {"body", dd::Json(s.body)}});
    for (const auto& s : set.skipped)
      skipped.emplace_back(dd::Json::Object{{"name", dd::Json(s.name)}, {"reason", dd::Json(s.reason)}});
    sets.emplace_back(dd::Json::Object{{"name", dd::Json(set.name)},
                                       {"file", dd::Json(set.file)},
                                       {"shapes", dd::Json(std::move(shapes))},
                                       {"skipped", dd::Json(std::move(skipped))}});
  }
  return dd::Json(dd::Json::Object{{"sets", dd::Json(std::move(sets))},
                                   {"colors", dd::Json(dd::Json::Object{
                                                  {"fill", dd::Json(std::string(dd::io::kStencilFill))},
                                                  {"stroke", dd::Json(std::string(dd::io::kStencilStroke))},
                                                  {"glyph", dd::Json(std::string(dd::io::kGlyphFill))}})}})
      .dump();
}

EMSCRIPTEN_BINDINGS(diadraw) {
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
  emscripten::function("highlight", &highlight);
  emscripten::function("formatSource", &format_source);
  emscripten::function("importDiagram", &import_diagram);
  emscripten::function("loadDrawioIndex", &load_drawio_index);
  emscripten::function("readStencilSets", &read_stencil_sets);
  emscripten::function("exportDrawio", &export_pages<drawio_with_libraries>);
  emscripten::function("exportBpmn", &export_pages<dd::io::export_bpmn>);
  emscripten::function("bpmnFixedPages", &bpmn_fixed_pages);


  emscripten::function("setFileSystem", &set_file_system);

  emscripten::class_<LanguageServer>("LanguageServer")
      .constructor<emscripten::val, std::string>()
      .function("send", &LanguageServer::send)
      .function("exitCode", &LanguageServer::exitCode);

  emscripten::class_<Session>("Session")
      .constructor<std::string, std::string, emscripten::val>()
      .function("source", &Session::source)
      .function("setSource", &Session::setSource)
      .function("state", &Session::state)
      .function("render", &Session::render)
      .function("apply", &Session::apply)
      .function("drop", &Session::drop)
      .function("reparent", &Session::reparent)
      .function("dropHint", &Session::dropHint)
      .function("resize", &Session::resize)
      .function("reroute", &Session::reroute)
      .function("fit", &Session::fit)
      .function("rotate", &Session::rotate)
      .function("drawAsConnectors", &Session::drawAsConnectors)
      .function("drawAsLine", &Session::drawAsLine)
      .function("connectorLabel", &Session::connectorLabel)
      .function("freeConnectorLabel", &Session::freeConnectorLabel)
      .function("move", &Session::move)
      .function("moveDecoration", &Session::moveDecoration)
      .function("exportSvg", &Session::exportSvg)
      .function("exportPage", &Session::exportPage)
      .function("connect", &Session::connect)
      .function("reconnect", &Session::reconnect)
      .function("create", &Session::create)
      .function("remove", &Session::remove)
      .function("updateRelationship", &Session::updateRelationship)
      .function("renameElement", &Session::renameElement)
      .function("elementProblems", &Session::elementProblems)
      .function("relationshipProblems", &Session::relationshipProblems)
      .function("elementFactsHint", &Session::elementFactsHint)
      .function("relationshipFactsHint", &Session::relationshipFactsHint)
      .function("elementFactPickers", &Session::elementFactPickers)
      .function("markElementFacts", &Session::markElementFacts)
      .function("elementAt", &Session::elementAt)
      .function("completionTyped", &Session::completionTyped)
      .function("completionInvoke", &Session::completionInvoke)
      .function("completionCaret", &Session::completionCaret)
      .function("completionClose", &Session::completionClose)
      .function("completionList", &Session::completionList)
      .function("freshViewId", &Session::freshViewId)
      .function("lineName", &Session::lineName)
      .function("isPort", &Session::isPort)
      .function("takesBodyFill", &Session::takesBodyFill)
      .function("newLibraryAlias", &Session::newLibraryAlias)
      .function("rowParent", &Session::rowParent)
      .function("addView", &Session::addView)
      .function("styleSwatches", &Session::styleSwatches)
      .function("setStyleTag", &Session::setStyleTag)
      .function("removeView", &Session::removeView)
      .function("renameView", &Session::renameView)
      .function("scenarioSteps", &Session::scenarioSteps)
      .function("editSteps", &Session::editSteps)
      .function("editStepsOnCanvas", &Session::editStepsOnCanvas)
      .function("refreshLibraries", &Session::refreshLibraries);

}
