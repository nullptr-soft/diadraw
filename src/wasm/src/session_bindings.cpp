// embind bindings of the Session class: the document facade the web app's canvas and text pane
// drive. The module's other calls are in bindings.cpp.

#include <emscripten/bind.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bindings_detail.hpp"
#include "diadraw/base/json.hpp"
#include "diadraw/base/result.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/complete/completer.hpp"
#include "diadraw/dsl/json.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/editor/steps.hpp"
#include "diadraw/layout/json.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/render/svg.hpp"

namespace {

using dd::wasm::detail::added_libraries;
using dd::wasm::detail::disk_import_reader;
using dd::wasm::detail::error_json;
using dd::wasm::detail::pages_to_json;
using dd::wasm::detail::resolve_libraries_for;

/// Whether a number from JavaScript is an index: whole, not negative, and below a billion (far
/// past any list, and within what converts to an index).
bool whole_index(double n) { return n >= 0 && n < 1e9 && n == std::floor(n); }

/// An arrow's line as `[{ x, y }, …]`; empty for the other decorations.
dd::Json arrow_points_json(const std::vector<dd::Point>& points)
{
    dd::Json out = dd::Json::array();
    for (const auto& p : points) {
        out.push(dd::Json(dd::Json::Object { { "x", p.x }, { "y", p.y } }));
    }
    return out;
}

/// An arrow's ends as `[{ decoration } | { element }, …]`; empty for the other decorations.
dd::Json arrow_ends_json(const std::vector<dd::editor::ArrowTarget>& ends)
{
    dd::Json out = dd::Json::array();
    for (const auto& e : ends) {
        out.push(e.decoration ? dd::Json(dd::Json::Object { { "decoration", *e.decoration } })
                              : dd::Json(dd::Json::Object { { "element", e.element } }));
    }
    return out;
}

/// An arrow's end from the canvas: decoration `index`, or with an index below 0 the element
/// `element`. Nothing for an index that is not whole.
std::optional<dd::editor::ArrowTarget> arrow_target(double index, const std::string& element)
{
    if (index < 0) {
        return dd::editor::ArrowTarget { .element = element };
    }
    if (!whole_index(index)) {
        return std::nullopt;
    }
    return dd::editor::ArrowTarget { .decoration = static_cast<std::size_t>(index) };
}

/// Element ids sent as `["id", …]`; anything else (not an array, or an item that is not a string)
/// is an error. Duplicates and unknown ids are passed on for the session to handle.
dd::Result<std::vector<std::string>> parse_ids(const std::string& ids_json)
{
    auto json = dd::Json::parse(ids_json);
    if (!json) {
        return json.error();
    }
    const dd::Json& list = *json;
    if (!list.is_array()) {
        return dd::fail("Ids must be a JSON array of strings");
    }
    std::vector<std::string> ids;
    ids.reserve(list.as_array().size());
    for (const auto& item : list.as_array()) {
        if (!item.is_string()) {
            return dd::fail("Ids must be a JSON array of strings");
        }
        ids.push_back(item.as_string());
    }
    return ids;
}

/// Compartments as an inspector typed them (`[{ name, lines }]`), whatever their names, each
/// name once with its lines in order; nothing when the JSON is not of that shape.
std::optional<std::vector<dd::Compartment>> typed_compartments(const dd::Json& list)
{
    if (!list.is_array()) {
        return std::nullopt;
    }
    dd::Element scratch; // gathers them as element_from_json does
    for (const auto& c : list.as_array()) {
        const dd::Json* name = c.is_object() ? c.get("name") : nullptr;
        const dd::Json* lines = c.is_object() ? c.get("lines") : nullptr;
        if (!name || !name->is_string() || !lines || !lines->is_array()) {
            return std::nullopt;
        }
        for (const auto& line : lines->as_array()) {
            if (!line.is_string()) {
                return std::nullopt;
            }
            scratch.add_compartment_line(name->as_string(), line.as_string());
        }
    }
    return std::move(scratch.compartments);
}

/// The element an inspector's typed fields make, for elementProblems. Its compartments are taken
/// as typed, so that element_problems refuses a name no compartment can have with the core's
/// reason, as the native apps' inspectors do; element_from_json would refuse the whole element.
dd::Result<dd::Element> typed_element(dd::Json json)
{
    std::optional<std::vector<dd::Compartment>> compartments;
    if (json.is_object()) {
        auto& members = json.as_object();
        const auto at = std::ranges::find(
            members, std::string_view("compartments"), &dd::Json::Member::first);
        // Compartments of another shape stay, for element_from_json to say what is wrong with them.
        if (at != members.end()) {
            compartments = typed_compartments(at->second);
            if (compartments) {
                members.erase(at);
            }
        }
    }
    auto element = dd::element_from_json(json);
    if (element && compartments) {
        element->compartments = std::move(*compartments);
    }
    return element;
}

template <std::ranges::input_range Strings> dd::Json strings_json(const Strings& v)
{
    dd::Json out = dd::Json::array();
    for (const auto& s : v) {
        out.push(s);
    }
    return out;
}

/// A sequence view's steps for its canvas: `{ lines: [{ kind, depth, row, end }], gaps, hits:
/// [{ box, line, message? }], lifelines: { id: { x, top, bottom } }, messages: [[{ x, y }]], left,
/// right }` (see dd::SequenceGeometry; `kind` is step, open, section or close).
dd::Json sequence_steps_json(const dd::SequenceGeometry& seq)
{
    dd::Json lines = dd::Json::array(), gaps = dd::Json::array(), hits = dd::Json::array(),
             messages = dd::Json::array();
    constexpr std::array<const char*, 4> kKinds { "step", "open", "section", "close" };
    for (const auto& l : seq.lines) {
        lines.push(dd::Json(dd::Json::Object { { "kind", kKinds[static_cast<std::size_t>(l.kind)] },
            { "depth", static_cast<double>(l.depth) }, { "row", static_cast<double>(l.row) },
            { "end", static_cast<double>(l.end) } }));
    }
    for (double g : seq.gaps) {
        gaps.push(g);
    }
    for (const auto& h : seq.hits) {
        dd::Json hit(dd::Json::Object {
            { "box", dd::to_json(h.box) }, { "line", static_cast<double>(h.line) } });
        if (h.message) {
            hit.add("message", static_cast<double>(*h.message));
        }
        hits.push(std::move(hit));
    }
    dd::Json lifelines = dd::Json::object();
    for (const auto& id : seq.lifelines.keys()) {
        const dd::Lifeline& l = *seq.lifelines.find(id);
        lifelines.add(id,
            dd::Json(dd::Json::Object { { "x", l.x }, { "top", l.top }, { "bottom", l.bottom } }));
    }
    for (const auto& m : seq.messages) {
        dd::Json points = dd::Json::array();
        for (const auto& p : m.points) {
            points.push(dd::Json(dd::Json::Object { { "x", p.x }, { "y", p.y } }));
        }
        messages.push(std::move(points));
    }
    return dd::Json(dd::Json::Object { { "lines", std::move(lines) }, { "gaps", std::move(gaps) },
        { "hits", std::move(hits) }, { "lifelines", std::move(lifelines) },
        { "messages", std::move(messages) }, { "left", seq.left }, { "right", seq.right } });
}

/// The document facade for UIs: source text, parse, layouts and canvas gestures. Every method
/// that changes the document returns the text update (`{ source, edits, model, minimal,
/// diagnostics }`, offsets in UTF-16) so the text editor can apply it as a transaction, and
/// tells the listener: `listener(type, json)` with `change` (`{ update, state }`, `update` null
/// when the host set the text) or `libraries` (`{}`: shapes were resolved again).
class Session {
public:
    Session(const std::string& source, const std::string& path, emscripten::val listener)
        : s_(source,
              [path](const dd::Model& model) {
                  return resolve_libraries_for(model, path).set.renderer();
              })
        , listener_(std::move(listener))
        , path_(path)
    {
        // The facts of a library on disk or added are read and checked as a built-in library's.
        s_.set_parse_options([path](const dd::Model& model) {
            return dd::library::parse_options(std::make_shared<const dd::library::LibrarySet>(
                resolve_libraries_for(model, path).set));
        });
        // Its `import` lines read files next to it, on the host's file system (setImports for
        // another).
        s_.set_imports(path, disk_import_reader());
        if (listener_.isUndefined() || listener_.isNull()) {
            return;
        }
        s_.set_listener([this](const dd::editor::SessionEvent& e) {
            if (e.kind == dd::editor::SessionEvent::Kind::Libraries) {
                listener_(std::string("libraries"), std::string("{}"));
                return;
            }
            std::string before(e.before);
            dd::Json event(dd::Json::Object {
                { "update", e.update ? dd::dsl::to_json(*e.update, before) : dd::Json() },
                { "state", state_json() } });
            listener_(std::string("change"), event.dump());
        });
    }

    // The completion list's source points back at the session.
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    [[nodiscard]] std::string source() const { return s_.source(); }
    /// Draws library shapes again after the host added libraries.
    void refreshLibraries() { s_.refresh_libraries(); }
    /// The Check Notation setting: whether the diagnostics include the notation check's warnings;
    /// `state()` has them at once.
    void setCheckNotation(bool on) { s_.set_check_notation(on); }
    void setSource(const std::string& source) { s_.set_source(source); }
    /// Where the text lives and how its imports are read: `reader(path)` gives a file's text, or
    /// undefined when there is none; undefined reads the host's file system (setFileSystem).
    void setImports(const std::string& path, emscripten::val reader)
    {
        if (reader.isUndefined() || reader.isNull()) {
            s_.set_imports(path, disk_import_reader());
            return;
        }
        s_.set_imports(path, [reader](const std::string& file) -> std::optional<std::string> {
            emscripten::val text = reader(file);
            if (!text.isString()) {
                return std::nullopt;
            }
            return text.as<std::string>();
        });
    }
    /// Reads the text's imported files again, after one changed (`importedFiles` in the state).
    void reloadImports() { s_.reload_imports(); }

    /// `{ model, diagnostics, views: [{ id, algorithm }] }` for the panes around the canvas.
    [[nodiscard]] std::string state() const { return state_json().dump(); }

    /// `{ view, content, viewBox, width, height, algorithm, nodes, edges, rotations, lanes,
    /// ignoredHints, elements, containers, relationships, ports, parents, scope, attached, holders,
    /// closedToDrops, rowTables, ends, groups, decorations }`.
    std::string render(const std::string& view_id)
    {
        auto r = s_.render(view_id);
        if (!r) {
            return error_json(r.error().message);
        }
        dd::Json nodes = dd::Json::object(), edges = dd::Json::object(),
                 ignored = dd::Json::array();
        for (const auto& id : r->geometry.nodes.keys()) {
            nodes.add(id, dd::to_json(*r->geometry.nodes.find(id)));
        }
        for (const auto& id : r->geometry.edges.keys()) {
            edges.add(id, dd::to_json(*r->geometry.edges.find(id)));
        }
        for (const auto& h : r->geometry.ignored_hints) {
            ignored.push(dd::to_json(h));
        }
        dd::Json rotations = dd::Json::object();
        for (const auto& id : r->geometry.rotations.keys()) {
            rotations.add(id, *r->geometry.rotations.find(id));
        }
        dd::Json lanes = dd::Json::object();
        for (const auto& [id, side] : r->geometry.lanes) {
            lanes.add(id, dd::Json(side));
        }
        std::vector<std::string> elements, relationships, containers;
        dd::Json ports = dd::Json::object(), parent_of = dd::Json::object(),
                 row_tables = dd::Json::object();
        for (const auto& [row, table] : r->geometry.row_tables) {
            row_tables.add(row, dd::Json(table));
        }
        dd::Json interface_sides = dd::Json::object();
        for (const auto& [id, sides] : r->scene.interface_symbols) {
            interface_sides.add(id,
                dd::Json(dd::Json::Object {
                    { "provided", sides.provided }, { "required", sides.required } }));
        }
        for (const auto& e : r->view.elements) {
            elements.push_back(e.id);
            if (!e.parent) {
                continue;
            }
            parent_of.add(e.id, dd::Json(*e.parent));
            if (r->view.is_port(e.id)) {
                ports.add(e.id, dd::Json(*e.parent));
            } else {
                containers.push_back(*e.parent);
            }
        }
        const auto roles = dd::editor::reparent_roles(*r);
        dd::Json ends = dd::Json::object();
        for (const auto& rel : r->view.relationships) {
            relationships.push_back(rel.id);
            if (!rel.implied) {
                ends.add(rel.id,
                    dd::Json(dd::Json::Object {
                        { "source", rel.source.element }, { "target", rel.target.element } }));
            }
        }
        // A line drawn as connectors is shown too; its parts are `connector:source:<id>` and
        // `connector:target:<id>` in nodes and edges.
        for (const auto& c : r->view.connectors) {
            relationships.push_back(c.relationship.id);
            if (!c.relationship.implied) {
                ends.add(c.relationship.id,
                    dd::Json(dd::Json::Object { { "source", c.relationship.source.element },
                        { "target", c.relationship.target.element } }));
            }
        }
        // The `group` blocks drawn as boxes, as the canvas selects and moves them
        // (dd::editor::DrawnGroup).
        dd::Json groups = dd::Json::array();
        for (auto& g : dd::editor::drawn_groups(*r)) {
            groups.push(dd::Json(
                dd::Json::Object { { "id", std::move(g.id) }, { "name", std::move(g.name) },
                    { "node", std::move(g.node) }, { "members", strings_json(g.members) } }));
        }
        // The notes, text, boxes and legends drawn, as the canvas selects and moves them
        // (dd::editor::DrawnDecoration).
        dd::Json decorations = dd::Json::array();
        for (auto& d : dd::editor::drawn_decorations(*r)) {
            decorations.push(dd::Json(dd::Json::Object { { "index", d.index },
                { "kind", std::string(dd::decoration_word(d.kind)) }, { "box", dd::to_json(d.box) },
                { "front", d.front }, { "movable", d.movable }, { "name", std::move(d.name) },
                { "follows", strings_json(d.follows) }, { "points", arrow_points_json(d.points) },
                { "ends", arrow_ends_json(d.ends) } }));
        }
        // A sequence view's steps, for its canvas to pick and move (see dd::SequenceGeometry).
        dd::Json sequence;
        if (const auto& seq = r->geometry.sequence;
            seq && r->view.view.layout.algorithm == "sequence") {
            sequence = sequence_steps_json(*seq);
        }
        return dd::Json(
            dd::Json::Object { { "view", view_id }, { "content", r->scene.content },
                { "viewBox", r->scene.view_box }, { "width", r->scene.width },
                { "height", r->scene.height }, { "algorithm", r->view.view.layout.algorithm },
                { "nodes", nodes }, { "edges", edges }, { "rotations", rotations },
                { "lanes", lanes }, { "ignoredHints", ignored },
                { "elements", strings_json(elements) }, { "containers", strings_json(containers) },
                { "relationships", strings_json(relationships) }, { "ports", ports },
                { "parents", parent_of },
                { "scope", r->view.view.scope ? dd::Json(*r->view.view.scope) : dd::Json() },
                { "attached", strings_json(roles.attached) },
                { "holders", strings_json(roles.holders) },
                { "closedToDrops", strings_json(s_.closed_to_drops(*r)) },
                { "joinable", strings_json(dd::editor::joinable_interfaces(*r)) },
                { "interfaceSides", std::move(interface_sides) }, { "rowTables", row_tables },
                { "ends", ends }, { "groups", std::move(groups) },
                { "decorations", std::move(decorations) }, { "sequence", std::move(sequence) } })
            .dump();
    }

    /// `shown_json` is a list of the ids of elements the operation adds, which view `view_id` then
    /// draws unless its `exclude` takes them (dd::editor::Session::apply_shown); "" for none.
    std::string apply(const std::string& operation_json, const std::string& view_id,
        const std::string& shown_json)
    {
        auto json = dd::Json::parse(operation_json);
        if (!json) {
            return error_json(json.error().message);
        }
        auto op = dd::operation_from_json(*json);
        if (!op) {
            return error_json(op.error().message);
        }
        std::vector<std::string> shown;
        if (!shown_json.empty()) {
            auto ids = dd::Json::parse(shown_json);
            if (!ids) {
                return error_json(ids.error().message);
            }
            shown = strings_of(&*ids);
        }
        std::string before = s_.source(); // a copy: apply() replaces the text the edits refer to
        return update(
            before, shown.empty() ? s_.apply(*op) : s_.apply_shown(std::move(*op), view_id, shown));
    }

    std::string drop(const std::string& view_id, const std::string& id, double x, double y,
        double width, double height, bool freeform)
    {
        std::string before = s_.source();
        auto r = s_.drop(view_id, id, dd::Box { x, y, width, height }, freeform);
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::dsl::to_json(**r, before).dump();
    }

    /// A node dropped into another container, or out of its own (`parent` empty: to the top level):
    /// `{ id, update }` (`id` is the element's id afterwards), or `null` when it is in `parent`
    /// already.
    std::string reparent(const std::string& view_id, const std::string& id,
        const std::string& parent, double x, double y, double width, double height, bool freeform)
    {
        std::string before = s_.source();
        auto r = s_.reparent(view_id, id,
            parent.empty() ? std::nullopt : std::optional<dd::ElementId>(parent),
            dd::Box { x, y, width, height }, freeform);
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::Json(dd::Json::Object { { "id", (*r)->id },
                            { "update", dd::dsl::to_json((*r)->update, before) } })
            .dump();
    }

    /// A node resized (`pin … size` in a fixed view, `size …` in others): the text update, or
    /// `null` when nothing changed.
    std::string resize(const std::string& view_id, const std::string& id, double x, double y,
        double width, double height)
    {
        std::string before = s_.source();
        auto r = s_.resize(view_id, id, dd::Box { x, y, width, height });
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::dsl::to_json(**r, before).dump();
    }

    /// Elements sized to fit their content (`ids_json`: `["id", …]`; their `size` hints and the
    /// sizes of their pins go): the text update, or `null` when nothing changed.
    std::string fit(const std::string& view_id, const std::string& ids_json)
    {
        auto ids = parse_ids(ids_json);
        if (!ids) {
            return error_json(ids.error().message);
        }
        std::string before = s_.source();
        auto r = s_.fit(view_id, *ids);
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::dsl::to_json(**r, before).dump();
    }

    /// Several elements dragged together by (`dx`, `dy`) (`ids_json`: `["id", …]`), as one change
    /// (see `ViewEdit::move`): the text update, or `null` when nothing changed. A non-finite offset
    /// is an error.
    std::string move(const std::string& view_id, const std::string& ids_json, double dx, double dy)
    {
        auto ids = parse_ids(ids_json);
        if (!ids) {
            return error_json(ids.error().message);
        }
        std::string before = s_.source();
        auto r = s_.move(view_id, *ids, dd::Point { dx, dy });
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::dsl::to_json(**r, before).dump();
    }

    /// A note, text, box or legend of the view (its index) dragged so its top-left corner is at
    /// `x`, `y` (`at X, Y` in place of its anchor): the text update, or `null`.
    std::string moveDecoration(const std::string& view_id, double index, double x, double y)
    {
        if (!whole_index(index)) {
            return error_json("A decoration's index is a whole number");
        }
        std::string before = s_.source();
        auto r = s_.move_decoration(view_id, static_cast<std::size_t>(index), dd::Point { x, y });
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::dsl::to_json(**r, before).dump();
    }

    /// An arrow drawn on the canvas: each end a decoration of the view (its index, not below 0) or,
    /// with an index below 0, the element named. The text update.
    std::string drawArrow(const std::string& view_id, double from_index,
        const std::string& from_element, double to_index, const std::string& to_element)
    {
        auto from = arrow_target(from_index, from_element);
        auto to = arrow_target(to_index, to_element);
        if (!from || !to) {
            return error_json("A decoration's index is a whole number");
        }
        std::string before = s_.source();
        auto r = s_.draw_arrow(view_id, *from, *to);
        if (!r) {
            return error_json(r.error().message);
        }
        return dd::dsl::to_json(*r, before).dump();
    }

    /// An end (`source` or `target`) of the arrow at `index` in the view's decorations dropped on
    /// a decoration or an element, given as for drawArrow: the text update, or `null`.
    std::string reconnectArrow(const std::string& view_id, double index, const std::string& end,
        double onto_index, const std::string& onto_element)
    {
        if (end != "source" && end != "target") {
            return error_json("End must be \"source\" or \"target\"");
        }
        auto onto = arrow_target(onto_index, onto_element);
        if (!whole_index(index) || !onto) {
            return error_json("A decoration's index is a whole number");
        }
        std::string before = s_.source();
        auto r = s_.reconnect_arrow(view_id, static_cast<std::size_t>(index),
            end == "source" ? dd::editor::End::Source : dd::editor::End::Target, *onto);
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::dsl::to_json(**r, before).dump();
    }

    /// A node turned `degrees` clockwise (`rotate …`; 0 removes it): the text update, or `null`.
    std::string rotate(const std::string& view_id, const std::string& id, double degrees)
    {
        std::string before = s_.source();
        auto r = s_.rotate(view_id, id, degrees);
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::dsl::to_json(**r, before).dump();
    }

    /// A line drawn as a pair of connectors labelled `label` (`connector "A" …`): the text update,
    /// or `null`.
    std::string drawAsConnectors(
        const std::string& view_id, const std::string& id, const std::string& label)
    {
        return set_connector(view_id, id, label);
    }
    /// A line drawn as connectors drawn as a line again: the text update, or `null`.
    std::string drawAsLine(const std::string& view_id, const std::string& id)
    {
        return set_connector(view_id, id, std::nullopt);
    }
    /// The label of the line's connectors in a view (a JSON string), or `null` for a line.
    [[nodiscard]] std::string connectorLabel(
        const std::string& view_id, const std::string& id) const
    {
        auto label = dd::editor::ViewEdit(s_.model(), view_id).connector_label(id);
        return label ? dd::Json(*label).dump() : "null";
    }
    /// A label no connector in the view has yet (A, B, … then A1, …).
    [[nodiscard]] std::string freeConnectorLabel(const std::string& view_id) const
    {
        return dd::editor::ViewEdit(s_.model(), view_id).free_connector_label();
    }

    /// Bend points dragged in a fixed view (`[{ x, y }, …]`): the text update, or `null`.
    std::string reroute(
        const std::string& view_id, const std::string& id, const std::string& points_json)
    {
        auto json = dd::Json::parse(points_json);
        if (!json || !json->is_array()) {
            return error_json("Bend points must be a JSON array");
        }
        std::vector<dd::Point> points;
        for (const auto& p : json->as_array()) {
            const dd::Json* x = p.get("x");
            const dd::Json* y = p.get("y");
            if (!x || !y || !x->is_number() || !y->is_number()) {
                return error_json("A bend point needs x and y");
            }
            points.push_back({ x->as_number(), y->as_number() });
        }
        std::string before = s_.source();
        auto r = s_.reroute(view_id, id, points);
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::dsl::to_json(**r, before).dump();
    }

    /// The hint a drop would write (JSON), or `null`.
    std::string dropHint(const std::string& view_id, const std::string& id, double x, double y,
        double width, double height, bool freeform)
    {
        auto r = s_.drop_hint(view_id, id, dd::Box { x, y, width, height }, freeform);
        if (!r) {
            return error_json(r.error().message);
        }
        return *r ? dd::to_json(**r).dump() : "null";
    }

    /// A view as a page of a draw.io or BPMN export: in the library's own drawing when its notation
    /// draws other elements and lines than the model's (Chen's diamonds), which the export cannot
    /// write. The canvas's view is laid out again afterwards by the caller's next render.
    std::string exportPage(const std::string& view_id)
    {
        const dd::View* view = s_.model().views.find(view_id);
        const bool own_drawing = view && dd::notation_redraws(s_.art(), view->notation);
        auto r = s_.render(view_id, !own_drawing);
        if (!r) {
            return error_json(r.error().message);
        }
        std::vector<dd::io::DrawioPage> page { { view_id, std::move(r->geometry.nodes),
            std::move(r->geometry.edges), std::move(r->geometry.lanes), own_drawing,
            std::move(r->geometry.sequence), std::move(r->geometry.decorations) } };
        return pages_to_json(page).as_array().front().dump();
    }

    std::string exportSvg(const std::string& view_id)
    {
        auto r = s_.export_svg(view_id);
        if (!r) {
            return error_json(r.error().message);
        }
        return dd::Json(dd::Json::Object { { "svg", *r } }).dump();
    }

    std::string connect(
        const std::string& source, const std::string& target, const std::string& label)
    {
        std::string before = s_.source();
        return update(before,
            s_.connect(source, target, label.empty() ? std::nullopt : std::optional(label)));
    }

    /// `{ id, update }` (`id` is the relationship's id afterwards), or `null` when the end is
    /// already on `element`. `end` is "source" or "target".
    std::string reconnect(const std::string& id, const std::string& end, const std::string& element)
    {
        if (end != "source" && end != "target") {
            return error_json("End must be \"source\" or \"target\"");
        }
        auto which = end == "source" ? dd::editor::End::Source : dd::editor::End::Target;
        std::string before = s_.source();
        auto r = s_.reconnect(id, which, dd::Endpoint { element });
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::Json(dd::Json::Object { { "id", (*r)->id },
                            { "update", dd::dsl::to_json((*r)->update, before) } })
            .dump();
    }

    /// `{ id, update }`; view `view_id` ("" for none) draws the element unless its `exclude` takes
    /// it.
    std::string create(const std::string& kind, const std::string& parent, const std::string& name,
        const std::string& shape, const std::string& view_id)
    {
        std::string before = s_.source();
        auto r = s_.create(kind, parent.empty() ? std::nullopt : std::optional(parent),
            name.empty() ? std::nullopt : std::optional(name),
            shape.empty() ? std::nullopt : std::optional(shape), view_id);
        if (!r) {
            return error_json(r.error().message);
        }
        return dd::Json(dd::Json::Object {
                            { "id", r->first }, { "update", dd::dsl::to_json(r->second, before) } })
            .dump();
    }

    /// Add Provided Interface (`provided`) or Add Required Interface on `owner`: `{ id, update }`,
    /// `id` the new interface's, which view `view_id` ("" for none) draws as `create` has it.
    std::string addInterface(const std::string& owner, bool provided, const std::string& view_id)
    {
        std::string before = s_.source();
        auto r = s_.add_interface(owner, provided, view_id);
        if (!r) {
            return error_json(r.error().message);
        }
        return dd::Json(dd::Json::Object {
                            { "id", r->first }, { "update", dd::dsl::to_json(r->second, before) } })
            .dump();
    }
    /// A ball or a socket dropped on another in view `view_id` (`dropped` onto `onto`): the text
    /// update.
    std::string joinInterfaces(
        const std::string& view_id, const std::string& dropped, const std::string& onto)
    {
        std::string before = s_.source();
        return update(before, s_.join_interfaces(view_id, dropped, onto));
    }
    /// Whether switchInterfaceLine takes `id`: a `uml:provides` or `uml:requires` line.
    [[nodiscard]] bool isInterfaceLine(const std::string& id) const
    {
        return s_.is_interface_line(id);
    }
    /// Provided ⇄ Required on line `id`: the text update.
    std::string switchInterfaceLine(const std::string& id)
    {
        std::string before = s_.source();
        return update(before, s_.switch_interface_line(id));
    }

    /// The strings of a list; none when `list` is null or no list.
    static std::vector<std::string> strings_of(const dd::Json* list)
    {
        std::vector<std::string> out;
        if (list && list->is_array()) {
            for (const auto& item : list->as_array()) {
                if (item.is_string()) {
                    out.push_back(item.as_string());
                }
            }
        }
        return out;
    }

    /// `selectionJson`: `{ elements: [...], relationships: [...], groups?: [...], decorations?:
    /// [...] }`.
    static dd::Result<dd::editor::Selection> read_selection(const std::string& selection_json)
    {
        auto json = dd::Json::parse(selection_json);
        if (!json) {
            return json.error();
        }
        dd::editor::Selection selection;
        selection.elements = strings_of(json->get("elements"));
        selection.relationships = strings_of(json->get("relationships"));
        selection.groups = strings_of(json->get("groups"));
        if (const dd::Json* list = json->get("decorations"); list && list->is_array()) {
            for (const auto& item : list->as_array()) {
                if (item.is_number() && whole_index(item.as_number())) {
                    selection.decorations.push_back(static_cast<std::size_t>(item.as_number()));
                }
            }
        }
        return selection;
    }

    /// `selectionJson` as read_selection reads it; the decorations are view `view_id`'s, by index.
    std::string remove(const std::string& selection_json, const std::string& view_id)
    {
        auto selection = read_selection(selection_json);
        if (!selection) {
            return error_json(selection.error().message);
        }
        std::string before = s_.source();
        auto r = s_.remove(*selection, view_id);
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::dsl::to_json(**r, before).dump();
    }

    /// Remove from This View: the selection (as `remove` takes it) left out of view `view_id`, and
    /// kept in the model and the other views. The text update, or `null`.
    std::string removeFromView(const std::string& view_id, const std::string& selection_json)
    {
        auto selection = read_selection(selection_json);
        if (!selection) {
            return error_json(selection.error().message);
        }
        std::string before = s_.source();
        auto r = s_.remove_from_view(view_id, *selection);
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::dsl::to_json(**r, before).dump();
    }

    /// The predefined styles view `view_id`'s theme offers, as the inspector's swatches for the
    /// selection (`selectionJson` as `remove` takes it): `[{ tag, fill, stroke, text, on }]`, a
    /// colour the style does not set "" (dd::editor::style_swatches).
    std::string styleSwatches(const std::string& view_id, const std::string& selection_json) const
    {
        auto selection = read_selection(selection_json);
        if (!selection) {
            return error_json(selection.error().message);
        }
        dd::Json::Array out;
        for (const auto& s :
            dd::editor::style_swatches(s_.model(), *selection, s_.tag_looks(view_id))) {
            out.emplace_back(dd::Json::Object { { "tag", dd::Json(s.tag) },
                { "fill", dd::Json(s.fill) }, { "stroke", dd::Json(s.stroke) },
                { "text", dd::Json(s.text) }, { "on", dd::Json(s.on) } });
        }
        return dd::Json(std::move(out)).dump();
    }

    /// A swatch clicked: gives the selection the predefined style `tag`, or takes it off when every
    /// selected item has it (dd::editor::tag_look_operation). The update, or null.
    std::string setStyleTag(
        const std::string& view_id, const std::string& selection_json, const std::string& tag)
    {
        auto selection = read_selection(selection_json);
        if (!selection) {
            return error_json(selection.error().message);
        }
        std::string before = s_.source();
        auto r = s_.set_tag_look(view_id, *selection, tag);
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::dsl::to_json(**r, before).dump();
    }

    // Views (see dd::editor::add_view_operation and friends). Names are trimmed as typed.

    /// A free id for a new view: `view1`, `view2`, …
    std::string freshViewId() const { return s_.model().fresh_view_id(); }
    /// The name a line without one gets when it is given a style, as a route gets one: from its
    /// label, else its ends (`a_b`), not taken yet. Empty for no such line. For a line with no name
    /// only: a named line's own name counts as taken.
    [[nodiscard]] std::string lineName(const std::string& id) const
    {
        const auto* line = s_.model().relationships.find(id);
        return line ? dd::dsl::LineNamer(s_.model()).routed(*line) : std::string();
    }
    /// Whether element `id` is a port: its kind is `port`, or built on it here or in a library.
    [[nodiscard]] bool isPort(const std::string& id) const { return s_.is_port(id); }
    [[nodiscard]] bool canContain(const std::string& id) const { return s_.can_contain(id); }
    /// Whether element `id` is drawn with a body apart from its header or tab, which `bodyFill`
    /// colours: a frame, a swimlane, a UML container holding others.
    [[nodiscard]] bool takesBodyFill(const std::string& id) const { return s_.takes_body_fill(id); }

    /// The alias a new `import` of library `name` gets, as Add and the unknown-kind hint give it
    /// (dd::library::new_library_use): `fc` for the flowchart library, `fc2`… when taken.
    std::string newLibraryAlias(const std::string& name) const
    {
        return dd::library::new_library_use(s_.parsed().model, name).alias;
    }

    /// Where Add puts a new element of `kind` while `selected` is the one element selected (an
    /// attribute into an entity, or beside an attribute; a port onto it); "" for the view's scope
    /// (editor::Session::row_parent).
    std::string rowParent(
        const std::string& view, const std::string& kind, const std::string& selected) const
    {
        return s_
            .row_parent(
                view, kind, selected.empty() ? std::nullopt : std::optional<std::string>(selected))
            .value_or("");
    }

    /// Adds view `id` (of `scope`, "" for the whole model); writes the implied default view first
    /// when the text declares none.
    std::string addView(const std::string& id, const std::string& scope)
    {
        auto op = dd::editor::add_view_operation(s_.parsed().model, std::string(dd::trim(id)),
            scope.empty() ? std::nullopt : std::optional(scope));
        if (!op) {
            return error_json(op.error().message);
        }
        std::string before = s_.source(); // a copy: apply() replaces the text the edits refer to
        return update(before, s_.apply(*op));
    }

    /// Annotate: adds a `note`, `text`, `box` or `legend` to view `view` where the palette puts it,
    /// by the elements `selected_json` (a JSON array of ids) names and, with `has_at`, the point
    /// (`x`, `y`) its top-left corner goes (editor::add_decoration_operation).
    std::string addDecoration(const std::string& view, const std::string& kind,
        const std::string& selected_json, double x, double y, bool has_at)
    {
        static constexpr std::array kKinds { dd::DecorationKind::Note, dd::DecorationKind::Text,
            dd::DecorationKind::Box, dd::DecorationKind::Legend };
        const auto found = std::ranges::find(kKinds, kind, dd::decoration_word);
        if (found == kKinds.end()) {
            return error_json("No decoration \"" + kind + "\": note, text, box or legend");
        }
        auto selected = parse_ids(selected_json);
        if (!selected) {
            return error_json(selected.error().message);
        }
        auto op = dd::editor::add_decoration_operation(s_.parsed().model, view, *found, *selected,
            has_at ? std::optional(dd::Point { x, y }) : std::nullopt);
        if (!op) {
            return error_json(op.error().message);
        }
        std::string before = s_.source(); // a copy: apply() replaces the text the edits refer to
        return update(before, s_.apply(*op));
    }

    /// A free id for a new scenario: `scenario1`, `scenario2`, …
    std::string freshScenarioId() const { return dd::editor::fresh_scenario_id(s_.parsed().model); }

    /// New Sequence Diagram: adds scenario `id`, its first message between two elements view
    /// `view` draws ("" for none); the document draws it in a view named `id`.
    std::string addScenario(const std::string& id, const std::string& view)
    {
        std::optional<dd::editor::ViewRender> current;
        if (!view.empty()) {
            if (auto r = s_.render(view)) {
                current = std::move(*r);
            }
        }
        auto op = dd::editor::add_scenario_operation(
            s_.parsed().model, std::string(dd::trim(id)), current ? &*current : nullptr);
        if (!op) {
            return error_json(op.error().message);
        }
        std::string before = s_.source(); // a copy: apply() replaces the text the edits refer to
        return update(before, s_.apply(*op));
    }

    std::string removeView(const std::string& id)
    {
        auto op = dd::editor::remove_view_operation(s_.parsed().model, id);
        if (!op) {
            return error_json(op.error().message);
        }
        std::string before = s_.source(); // a copy: apply() replaces the text the edits refer to
        return update(before, s_.apply(*op));
    }

    /// The steps panel of scenario `id`: `{ rows: [{ kind, depth, text, canMoveUp, canMoveDown }],
    /// templates: [{ label, text }] }` (see dd::editor::scenario_steps).
    [[nodiscard]] std::string scenarioSteps(const std::string& id) const
    {
        static constexpr const char* kKinds[] = { "step", "frame", "section", "coregion" };
        dd::Json rows = dd::Json::array();
        for (const auto& r : dd::editor::scenario_steps(s_.parsed().model, id)) {
            rows.as_array().emplace_back(
                dd::Json::Object { { "kind", kKinds[static_cast<int>(r.kind)] },
                    { "depth", static_cast<double>(r.depth) }, { "text", r.text },
                    { "canMoveUp", r.can_move_up }, { "canMoveDown", r.can_move_down } });
        }
        dd::Json templates = dd::Json::array();
        for (const auto& t : dd::editor::step_templates(s_.parsed().model, id)) {
            templates.as_array().emplace_back(
                dd::Json::Object { { "label", t.label }, { "text", t.text } });
        }
        return dd::Json(
            dd::Json::Object { { "rows", std::move(rows) }, { "templates", std::move(templates) } })
            .dump();
    }

    /// A steps panel's edit of scenario `id` (see dd::editor::edit_scenario_steps): `edit` is
    /// `insert`, `replace`, `remove`, `moveUp` or `moveDown`, `row` a row's index or -1 for none.
    /// `{ row, update }`, `row` the row to select afterwards (null for none) and `update` null when
    /// nothing changed.
    std::string editSteps(
        const std::string& id, const std::string& edit, double row, const std::string& text)
    {
        dd::editor::StepEdit e { };
        if (edit == "insert") {
            e = dd::editor::StepEdit::Insert;
        } else if (edit == "replace") {
            e = dd::editor::StepEdit::Replace;
        } else if (edit == "remove") {
            e = dd::editor::StepEdit::Remove;
        } else if (edit == "moveUp") {
            e = dd::editor::StepEdit::MoveUp;
        } else if (edit == "moveDown") {
            e = dd::editor::StepEdit::MoveDown;
        } else {
            return error_json("Unknown step edit \"" + edit + "\"");
        }
        std::optional<std::size_t> at;
        if (row >= 0 && row < 1e9) {
            at = static_cast<std::size_t>(row);
        }
        std::string before = s_.source(); // a copy: the edit replaces the text its edits refer to
        auto change = s_.edit_steps(id, e, at, text);
        if (!change) {
            return error_json(change.error().message);
        }
        if (!*change) {
            return dd::Json(
                dd::Json::Object { { "row", at ? dd::Json(static_cast<double>(*at)) : dd::Json() },
                    { "update", dd::Json() } })
                .dump();
        }
        const auto& selected = (*change)->row;
        return dd::Json(
            dd::Json::Object {
                { "row", selected ? dd::Json(static_cast<double>(*selected)) : dd::Json() },
                { "update", dd::dsl::to_json((*change)->update, before) } })
            .dump();
    }

    /// A sequence view canvas's edit of scenario `id` (see dd::editor::edit_scenario_on_canvas):
    /// `gesture` is `{ kind: "move" | "add" | "reconnect" | "remove", line, gap, row, end, from, to
    /// }`.
    /// `{ row, update }` as editSteps.
    std::string editStepsOnCanvas(const std::string& id, const std::string& gesture_json)
    {
        auto json = dd::Json::parse(gesture_json);
        if (!json || !json->is_object()) {
            return error_json("A step gesture is a JSON object");
        }
        dd::editor::StepGesture g;
        const dd::Json* kind = json->get("kind");
        const std::string k = kind && kind->is_string() ? kind->as_string() : "";
        if (k == "move") {
            g.kind = dd::editor::StepGesture::Kind::Move;
        } else if (k == "add") {
            g.kind = dd::editor::StepGesture::Kind::Add;
        } else if (k == "reconnect") {
            g.kind = dd::editor::StepGesture::Kind::Reconnect;
        } else if (k == "remove") {
            g.kind = dd::editor::StepGesture::Kind::Remove;
        } else {
            return error_json("Unknown step gesture \"" + k + "\"");
        }
        // A whole number from 0 the gesture needs; nullopt when it is missing or not one.
        auto index = [&](const char* key) -> std::optional<std::size_t> {
            const dd::Json* v = json->get(key);
            if (!v || !v->is_number()) {
                return std::nullopt;
            }
            if (!whole_index(v->as_number())) {
                return std::nullopt;
            }
            return static_cast<std::size_t>(v->as_number());
        };
        auto text = [&](const char* key) {
            const dd::Json* v = json->get(key);
            return v && v->is_string() ? v->as_string() : std::string();
        };
        using Kind = dd::editor::StepGesture::Kind;
        const auto line = index("line"), gap = index("gap"), row = index("row");
        if (g.kind == Kind::Move && !line) {
            return error_json("A step move needs a line");
        }
        if ((g.kind == Kind::Move || g.kind == Kind::Add) && !gap) {
            return error_json("A step gesture needs a gap");
        }
        if ((g.kind == Kind::Reconnect || g.kind == Kind::Remove) && !row) {
            return error_json("A step gesture needs a row");
        }
        g.line = line.value_or(0);
        g.gap = gap.value_or(0);
        g.row = row.value_or(0);
        g.source_end = text("end") == "source";
        g.from = text("from");
        g.to = text("to");
        std::string before = s_.source();
        auto change = s_.edit_steps_on_canvas(id, g);
        if (!change) {
            return error_json(change.error().message);
        }
        if (!*change) {
            return dd::Json(dd::Json::Object { { "row", dd::Json() }, { "update", dd::Json() } })
                .dump();
        }
        const auto& selected = (*change)->row;
        return dd::Json(
            dd::Json::Object {
                { "row", selected ? dd::Json(static_cast<double>(*selected)) : dd::Json() },
                { "update", dd::dsl::to_json((*change)->update, before) } })
            .dump();
    }

    /// The text update, or `null` when the name stays.
    std::string renameView(const std::string& id, const std::string& to)
    {
        auto op
            = dd::editor::rename_view_operation(s_.parsed().model, id, std::string(dd::trim(to)));
        if (!op) {
            return error_json(op.error().message);
        }
        if (!*op) {
            return "null";
        }
        std::string before = s_.source(); // a copy: apply() replaces the text the edits refer to
        return update(before, s_.apply(**op));
    }

    /// Renames an element (see dd::editor::rename_element): `to` replaces the last part of its id
    /// and every reference follows. `{ id, update }`, with `id` the element's id afterwards and
    /// `update` null when the name stays.
    std::string renameElement(const std::string& id, const std::string& to)
    {
        std::string before = s_.source(); // a copy: the rename replaces the text the edits refer to
        auto r = s_.rename_element(id, dd::trim(to));
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return dd::Json(dd::Json::Object { { "id", id }, { "update", dd::Json() } }).dump();
        }
        return dd::Json(dd::Json::Object { { "id", (*r)->id },
                            { "update", dd::dsl::to_json((*r)->update, before) } })
            .dump();
    }

    /// The fields an inspector's edit of an element would refuse (see
    /// dd::editor::element_problems), without changing anything: `{ field: message }`, `{}` when it
    /// applies. `element_json` is the element with the typed fields applied, `local_id` the Id
    /// field as typed.
    std::string elementProblems(const std::string& element_json, const std::string& local_id) const
    {
        auto json = dd::Json::parse(element_json);
        if (!json) {
            return error_json(json.error().message);
        }
        auto element = typed_element(std::move(*json));
        if (!element) {
            return error_json(element.error().message);
        }
        auto problems = dd::editor::element_problems(
            s_.source(), s_.parsed(), *element, dd::trim(local_id), s_.art().kinds);
        add_fact_problem(problems, s_.model().elements.find(element->id), *element);
        return problems_json(problems);
    }

    /// The element an inspector's edit wrote (`element_json`), with its facts that name elements by
    /// their ids marked as naming them when its facts differ from the element's now
    /// (dd::library::LibraryCheck::mark_element_facts), so the text writes the shortest name that
    /// reaches each.
    [[nodiscard]] std::string markElementFacts(const std::string& element_json) const
    {
        auto json = dd::Json::parse(element_json);
        if (!json) {
            return error_json(json.error().message);
        }
        auto element = dd::element_from_json(*json);
        if (!element) {
            return error_json(element.error().message);
        }
        if (const dd::Element* existing = s_.model().elements.find(element->id)) {
            dd::library::LibraryCheck(s_.model(), libraries())
                .mark_element_facts(*existing, *element);
        }
        return dd::to_json(*element).dump();
    }

    /// What the facts of element `id`'s kind take, for the Facts field's hint
    /// (dd::library::facts_hint).
    [[nodiscard]] std::string elementFactsHint(const std::string& id) const
    {
        const dd::Element* e = s_.model().elements.find(id);
        if (!e) {
            return "";
        }
        const auto& set = libraries();
        return dd::library::facts_hint(dd::library::element_fact_specs(
            s_.model().kinds, e->written_kind(), set.lookup(), set.kind_bases()));
    }

    /// The facts of element `id`'s kind that name an element, each with the elements its picker
    /// offers (dd::library::LibraryCheck::element_fact_choices), unsaid (`""`) first:
    /// `[{ fact, description, choices: [{ value, label }] }]`.
    [[nodiscard]] std::string elementFactPickers(const std::string& id) const
    {
        dd::Json out = dd::Json::array();
        const dd::Element* e = s_.model().elements.find(id);
        if (!e) {
            return out.dump();
        }
        for (const auto& found :
            dd::library::LibraryCheck(s_.model(), libraries()).element_fact_choices(*e)) {
            // First, unsaid.
            dd::Json choices = dd::Json::array();
            choices.as_array().emplace_back(
                dd::Json::Object { { "value", "" }, { "label", "(none)" } });
            for (const auto& option : found.elements) {
                choices.as_array().emplace_back(
                    dd::Json::Object { { "value", option.id }, { "label", option.label } });
            }
            out.as_array().emplace_back(dd::Json::Object { { "fact", found.fact },
                { "description", found.description }, { "choices", std::move(choices) } });
        }
        return out.dump();
    }

    /// The same for relationship `id`.
    [[nodiscard]] std::string relationshipFactsHint(const std::string& id) const
    {
        const dd::Relationship* r = s_.model().relationships.find(id);
        if (!r) {
            return "";
        }
        const auto& set = libraries();
        return dd::library::facts_hint(
            dd::library::relationship_fact_specs(s_.model(), *r, set.lookup(), set.kind_bases()));
    }

    /// The same for a relationship (see dd::editor::relationship_problems): `name` as
    /// updateRelationship takes it.
    std::string relationshipProblems(
        const std::string& relationship_json, const std::string& name) const
    {
        auto json = dd::Json::parse(relationship_json);
        if (!json) {
            return error_json(json.error().message);
        }
        auto relationship = dd::relationship_from_json(*json);
        if (!relationship) {
            return error_json(relationship.error().message);
        }
        auto problems = dd::editor::relationship_problems(
            s_.model(), *relationship, name.empty() ? std::nullopt : std::optional(name));
        add_fact_problem(problems, s_.model().relationships.find(relationship->id), *relationship);
        return problems_json(problems);
    }

    // ── Completion in the text pane, through complete::Completer ──
    // Offsets are UTF-16, as the text editor counts, in the session's text: the editor sets it
    // (setSource) before it tells of a key. Each returns `{ open, from, to }` (completion_state),
    // and the items are read with completionList only when the editor draws them.

    /// The person typed `inserted` ("" for a deletion) and the caret is at `caret` after it.
    std::string completionTyped(const std::string& inserted, double caret)
    {
        const std::string& text = s_.source();
        const std::size_t at = byte_at(caret);
        // Most keys neither open nor filter a list.
        const std::size_t typed_from = at >= inserted.size() ? at - inserted.size() : 0;
        const char before = typed_from > 0 ? text[typed_from - 1] : '\0';
        if (!inserted.empty() && !completer_.wants(inserted, before)) {
            return completion_state().dump();
        }
        completer_.text_changed(text, inserted, at);
        return completion_state().dump();
    }
    /// Ctrl+Space (⌥Esc on macOS).
    std::string completionInvoke(double caret)
    {
        completer_.invoke(s_.source(), byte_at(caret));
        return completion_state().dump();
    }
    /// The caret moved with no typing.
    std::string completionCaret(double caret)
    {
        completer_.caret_moved(byte_at(caret));
        return completion_state().dump();
    }
    void completionClose() { completer_.close(); }
    /// `{ open, from, to, items: [{ label, kind, detail, insert, field, matched: [[from, to]] }]
    /// }`: the state with the items best first, `matched` the parts of a label the typed word
    /// matched. `insert` is the text an item writes; a snippet's `field` is the part of it selected
    /// after.
    [[nodiscard]] std::string completionList() const
    {
        dd::Json state = completion_state();
        if (!completer_.is_open()) {
            return state.dump();
        }
        dd::Json::Array items;
        items.reserve(completer_.items().size());
        for (const auto& item : completer_.items()) {
            dd::Json::Array matched;
            for (const auto& m : item.matched) {
                matched.emplace_back(dd::Json::Array {
                    dd::Json(static_cast<double>(dd::utf16_offset(item.label, m.from))),
                    dd::Json(static_cast<double>(dd::utf16_offset(item.label, m.to))) });
            }
            const std::string& insert = item.insert.empty() ? item.label : item.insert;
            dd::Json entry(dd::Json::Object { { "label", dd::Json(item.label) },
                { "kind", dd::Json(std::string(dd::complete::kind_name(item.kind))) },
                { "matched", dd::Json(std::move(matched)) } });
            if (item.snippet) {
                // Expanded here, as the native apps do, so every app writes the same text.
                auto expanded = dd::complete::expand_snippet(insert);
                entry.set("field",
                    dd::Json(dd::Json::Array { dd::Json(static_cast<double>(dd::utf16_offset(
                                                   expanded.text, expanded.first.from))),
                        dd::Json(static_cast<double>(
                            dd::utf16_offset(expanded.text, expanded.first.to))) }));
                entry.set("insert", dd::Json(std::move(expanded.text)));
            } else {
                entry.set("insert", dd::Json(insert));
            }
            if (!item.detail.empty()) {
                entry.set("detail", dd::Json(item.detail));
            }
            items.push_back(std::move(entry));
        }
        state.set("items", dd::Json(std::move(items)));
        return state.dump();
    }

    /// The element whose name is written at `offset` (UTF-16, as the text editor counts), in its
    /// declaration or a reference to it; "" elsewhere.
    std::string elementAt(double offset)
    {
        if (!(offset >= 0)) {
            return "";
        }
        const std::string& text = s_.source();
        // UTF-16 units never outnumber UTF-8 bytes; clamped, the cast below is defined (Infinity
        // too).
        offset = std::min(offset, static_cast<double>(text.size()));
        auto target = dd::editor::IdRename(s_.parsed())
                          .target(dd::byte_offset(text, static_cast<std::size_t>(offset)));
        return target && !target->relationship ? target->element : "";
    }

    /// An inspector's edit of a relationship (see dd::editor::update_relationship_operation):
    /// `name` is its explicit id, "" for one derived from its ends. `{ id, update }`, with `id` the
    /// relationship's id afterwards and `update` null when nothing changed.
    std::string updateRelationship(const std::string& relationship_json, const std::string& name)
    {
        auto json = dd::Json::parse(relationship_json);
        if (!json) {
            return error_json(json.error().message);
        }
        auto relationship = dd::relationship_from_json(*json);
        if (!relationship) {
            return error_json(relationship.error().message);
        }
        std::string before = s_.source(), id;
        auto r = s_.update_relationship(
            *relationship, name.empty() ? std::nullopt : std::optional(name), &id);
        if (!r) {
            return error_json(r.error().message);
        }
        dd::Json update = *r ? dd::dsl::to_json(**r, before) : dd::Json();
        return dd::Json(dd::Json::Object { { "id", id }, { "update", update } }).dump();
    }

private:
    static std::string update(const std::string& before, const dd::Result<dd::dsl::SourceUpdate>& r)
    {
        if (!r) {
            return error_json(r.error().message);
        }
        return dd::dsl::to_json(*r, before).dump();
    }

    /// `{ open, from, to }`: whether the list is open, and the word its items replace (UTF-16).
    [[nodiscard]] dd::Json completion_state() const
    {
        if (!completer_.is_open()) {
            return dd::Json(dd::Json::Object { { "open", dd::Json(false) } });
        }
        const dd::dsl::Span replaced = completer_.replaced();
        const auto utf16 = [&](std::size_t byte) {
            return dd::Json(static_cast<double>(dd::utf16_offset(s_.source(), byte)));
        };
        return dd::Json(dd::Json::Object { { "open", dd::Json(true) },
            { "from", utf16(replaced.from) }, { "to", utf16(replaced.to) } });
    }

    /// A UTF-16 offset into the session's text as a byte offset; a bad one is its end.
    [[nodiscard]] std::size_t byte_at(double caret) const
    {
        const std::string& text = s_.source();
        if (!(caret >= 0)) {
            return text.size();
        }
        return dd::byte_offset(
            text, static_cast<std::size_t>(std::min(caret, static_cast<double>(text.size()))));
    }

    /// What fits at `caret` in `text`, with the session's parse when it is of that text.
    [[nodiscard]] dd::complete::Result complete(std::string_view text, std::size_t caret) const
    {
        const auto& libs = completion_libraries();
        return dd::complete::complete(text, caret, s_.parsed(), s_.source(), &libs);
    }

    /// The document's libraries as completion reads them, and the ones an `import` can name: the
    /// built-in ones and those the person added. Made again when the library imports or the added
    /// libraries change.
    [[nodiscard]] const dd::complete::Libraries& completion_libraries() const
    {
        // The added libraries by name and version: one replaced by another of the same count
        // counts.
        std::string key = dd::library_uses_key(s_.model().libraries);
        for (const auto& b : added_libraries()) {
            const dd::Json* name = b->get("name");
            const dd::Json* version = b->get("version");
            key += '#';
            if (name && name->is_string()) {
                key += name->as_string();
            }
            key += '@';
            if (version && version->is_string()) {
                key += version->as_string();
            }
        }
        if (!completion_libraries_ || completion_libraries_->first != key) {
            auto available = dd::complete::builtin_available();
            for (const auto& b : added_libraries()) {
                const dd::Json* name = b->get("name");
                const dd::Json* version = b->get("version");
                if (!name || !name->is_string() || !version || !version->is_string()) {
                    continue;
                }
                const dd::Json* d = b->get("description");
                available.push_back({ name->as_string(), version->as_string(),
                    d && d->is_string() ? std::optional(d->as_string()) : std::nullopt });
            }
            completion_libraries_.emplace(
                std::move(key), dd::complete::Libraries(libraries(), std::move(available)));
        }
        return completion_libraries_->second;
    }

    /// The libraries of the document, resolved as for drawing, by the library imports they were
    /// resolved for: an inspector asks on every keystroke.
    [[nodiscard]] const dd::library::LibrarySet& libraries() const
    {
        std::string key = dd::library_uses_key(s_.model().libraries);
        if (!libraries_ || libraries_->first != key) {
            libraries_.emplace(key, resolve_libraries_for(s_.model(), path_).set);
        }
        return libraries_->second;
    }

    /// The first fact problem of `edited` as `facts`, when its facts are not the ones `existing`
    /// has (the field as shown reports nothing; the text's own diagnostics do).
    template <class Item>
    void add_fact_problem(std::vector<dd::editor::FieldProblem>& problems, const Item* existing,
        const Item& edited) const
    {
        if (!existing || existing->facts == edited.facts) {
            return;
        }
        auto facts
            = dd::library::LibraryCheck(s_.model(), libraries()).edited_fact_problems(edited);
        if (!facts.empty()) {
            problems.push_back({ "facts", std::move(facts.front().message) });
        }
    }

    /// A line drawn as connectors labelled `label`, or with nullopt as a line: the text update, or
    /// `null`.
    std::string set_connector(
        const std::string& view_id, const std::string& id, const std::optional<std::string>& label)
    {
        std::string before = s_.source();
        auto r = s_.set_connector(view_id, id, label);
        if (!r) {
            return error_json(r.error().message);
        }
        if (!*r) {
            return "null";
        }
        return dd::dsl::to_json(**r, before).dump();
    }

    static std::string problems_json(const std::vector<dd::editor::FieldProblem>& problems)
    {
        dd::Json::Object out;
        for (const auto& p : problems) {
            out.emplace_back(p.field, dd::Json(p.message));
        }
        return dd::Json(std::move(out)).dump();
    }

    [[nodiscard]] dd::Json state_json() const
    {
        dd::Json views = dd::Json::array();
        for (const auto& v : s_.model().views) {
            views.push(
                dd::Json(dd::Json::Object { { "id", v.id }, { "algorithm", v.layout.algorithm } }));
        }
        return dd::Json(dd::Json::Object { { "model", dd::to_json(s_.model()) },
            { "diagnostics", dd::dsl::diagnostics_json(s_.parsed().diagnostics, s_.source()) },
            { "views", views }, { "importedFiles", strings_json(s_.parsed().imported_files) } });
    }

    dd::editor::Session s_;
    emscripten::val listener_;
    std::string path_;
    mutable std::optional<std::pair<std::string, dd::library::LibrarySet>> libraries_;
    mutable std::optional<std::pair<std::string, dd::complete::Libraries>> completion_libraries_;
    dd::complete::Completer completer_ { [this](std::string_view text, std::size_t caret) {
        return complete(text, caret);
    } };
};

} // namespace

EMSCRIPTEN_BINDINGS(diadraw_session)
{
    emscripten::class_<Session>("Session")
        .constructor<std::string, std::string, emscripten::val>()
        .function("source", &Session::source)
        .function("setSource", &Session::setSource)
        .function("setImports", &Session::setImports)
        .function("reloadImports", &Session::reloadImports)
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
        .function("drawArrow", &Session::drawArrow)
        .function("reconnectArrow", &Session::reconnectArrow)
        .function("exportSvg", &Session::exportSvg)
        .function("exportPage", &Session::exportPage)
        .function("connect", &Session::connect)
        .function("reconnect", &Session::reconnect)
        .function("create", &Session::create)
        .function("addInterface", &Session::addInterface)
        .function("isInterfaceLine", &Session::isInterfaceLine)
        .function("joinInterfaces", &Session::joinInterfaces)
        .function("switchInterfaceLine", &Session::switchInterfaceLine)
        .function("remove", &Session::remove)
        .function("removeFromView", &Session::removeFromView)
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
        .function("canContain", &Session::canContain)
        .function("takesBodyFill", &Session::takesBodyFill)
        .function("newLibraryAlias", &Session::newLibraryAlias)
        .function("rowParent", &Session::rowParent)
        .function("addDecoration", &Session::addDecoration)
        .function("addView", &Session::addView)
        .function("freshScenarioId", &Session::freshScenarioId)
        .function("addScenario", &Session::addScenario)
        .function("styleSwatches", &Session::styleSwatches)
        .function("setStyleTag", &Session::setStyleTag)
        .function("removeView", &Session::removeView)
        .function("renameView", &Session::renameView)
        .function("scenarioSteps", &Session::scenarioSteps)
        .function("editSteps", &Session::editSteps)
        .function("editStepsOnCanvas", &Session::editStepsOnCanvas)
        .function("refreshLibraries", &Session::refreshLibraries)
        .function("setCheckNotation", &Session::setCheckNotation);
}
