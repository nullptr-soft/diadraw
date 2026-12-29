// The Session facade: the text and its model, the renders and exports of its views, and the edits
// the apps make through it, each written back into the text (with the lines the edits renamed).

#include "diadraw/editor/editor.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/notation_check.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/views.hpp"

#include "editor_detail.hpp"

namespace dd::editor {

Session::Session(std::string source, ShapeProvider shapes)
    : provider_(std::move(shapes))
    , source_(std::move(source))
    , measure_(create_measure())
{
    reparse();
}

void Session::update_shapes(bool force)
{
    if (!provider_) {
        return;
    }
    if (!force && resolved_ && uses_ == model_.libraries) {
        return;
    }
    uses_ = model_.libraries;
    resolved_ = true;
    art_ = provider_(model_);
    measure_ = create_measure(default_theme(), art_.shapes, art_.kinds);
}

bool Session::placed_row(std::string_view view_id, const ElementId& id)
{
    auto last = last_geometry(view_id);
    return last && (*last)->row_tables.count(id) > 0;
}

void Session::set_parse_options(ParseOptionsProvider provider)
{
    options_provider_ = std::move(provider);
    options_.clear();
    forget_imports(); // lowered with the libraries as they were
    // The text is already parsed: asked with its model, and parsed again when it gets options or
    // was parsed with others. Without a provider it is read plainly.
    const bool had = parsed_.options.libraries != nullptr;
    if (!options_provider_) {
        if (had) {
            reparse();
        }
        return;
    }
    if (ask_parse_options(parsed_.model) || had) {
        reparse();
    }
}

bool Session::ask_parse_options(const Model& model)
{
    const bool had
        = std::ranges::any_of(options_, [](const auto& entry) { return entry.second.has_value(); });
    options_.clear();
    auto asked
        = options_.emplace(library_uses_key(model.libraries), options_provider_(model)).first;
    return had || asked->second;
}

void Session::forget_imports()
{
    if (base_.keep_imports) {
        base_.keep_imports->parsed.clear();
    }
}

void Session::keep_imports_of(const dsl::ParseResult& parsed)
{
    // Only the files the text imports now: one it stops importing is read again if it comes back.
    if (!base_.keep_imports) {
        return;
    }
    const auto& files = parsed.imported_files;
    std::erase_if(base_.keep_imports->parsed,
        [&](const auto& entry) { return std::ranges::find(files, entry.first) == files.end(); });
}

dsl::ParseResult Session::parse_with_options()
{
    ++parses_;
    if (!options_provider_) {
        dsl::ParseResult parsed = dsl::parse(source_, base_);
        keep_imports_of(parsed);
        return parsed;
    }
    // Asked while the text is parsed, once its library imports are read: the options of the lines
    // last seen, which an edit seldom changes, else the provider's for these. An imported file asks
    // for its own lines, so the options are kept by lines: one parse, and no provider call, either
    // way.
    bool asked = false;
    std::set<std::string, std::less<>> used;
    dsl::ParseResult parsed = dsl::parse(
        source_,
        [&](const std::vector<LibraryUse>& uses) {
            asked = true;
            Model with;
            with.libraries = uses;
            std::string key = library_uses_key(with.libraries);
            auto it = options_.find(key);
            if (it == options_.end()) {
                it = options_.emplace(key, options_provider_(with)).first;
            }
            used.insert(std::move(key));
            return it->second;
        },
        base_);
    // No library imports: no options, and an edit that adds some asks (adopt).
    if (!asked) {
        options_.clear();
        options_.emplace(library_uses_key(parsed.model.libraries), std::nullopt);
    } else {
        std::erase_if(options_, [&](const auto& entry) { return !used.contains(entry.first); });
    }
    keep_imports_of(parsed);
    return parsed;
}

void Session::set_imports(std::string file, dsl::ImportReader reader)
{
    base_.file = std::move(file);
    base_.imports = std::move(reader);
    // The cache the session's parses keep imported files in, and every parse reads.
    base_.keep_imports = base_.imports ? std::make_shared<dsl::ImportCache>() : nullptr;
    base_.import_cache = base_.keep_imports;
    // A text without `import` lines reads the same: no second parse (parse_count).
    if (!parsed_.model.imports.empty()) {
        reload_imports();
    }
}

void Session::reload_imports()
{
    forget_imports(); // a file may have changed
    reparse();
    if (listener_) {
        listener_(SessionEvent { SessionEvent::Kind::Libraries, { }, nullptr });
    }
}

void Session::refresh_libraries()
{
    // The host has more libraries: ask again, and read the text with them when there are any.
    if (options_provider_ && ask_parse_options(parsed_.model)) {
        forget_imports(); // lowered with the libraries as they were
        parsed_ = parse_with_options();
        check_notation_now();
        model_ = with_default_view(parsed_.model);
        drop_layer_.reset();
    }
    update_shapes(true);
    if (listener_) {
        listener_(SessionEvent { SessionEvent::Kind::Libraries, { }, nullptr });
    }
}

void Session::check_notation_now()
{
    if (!check_notation_) {
        return;
    }
    unchecked_ = parsed_.diagnostics;
    dsl::add_notation_warnings(parsed_, source_);
}

void Session::set_check_notation(bool on)
{
    if (on == check_notation_) {
        return;
    }
    check_notation_ = on;
    if (on) {
        check_notation_now();
    } else {
        parsed_.diagnostics = std::exchange(unchecked_, { });
    }
}

void Session::reparse()
{
    parsed_ = parse_with_options();
    check_notation_now();
    model_ = with_default_view(parsed_.model);
    drop_layer_.reset();
    update_shapes();
}

void Session::set_source(std::string source)
{
    std::string before = std::exchange(source_, std::move(source));
    reparse();
    if (listener_) {
        listener_(SessionEvent { SessionEvent::Kind::Source, before, nullptr });
    }
}

Result<ViewRender> Session::render(std::string_view view_id, bool in_notation)
{
    auto view = resolve_view(model_, view_id, kind_bases(art_.kinds));
    if (!view) {
        return view.error();
    }
    if (!in_notation) {
        view->view.notation.reset();
    }
    // A notation draws the library's kinds its own way, sizes too: such a view gets its own art.
    std::optional<LibraryArt> drawn;
    if (const auto& n = view->view.notation; n && art_.notations && art_.notations(*n)) {
        drawn = notation_art(art_, n);
    }
    const LibraryArt& art = drawn ? *drawn : art_;
    draw_in_notation(*view, art);
    // Labels are measured in the theme's font sizes.
    Theme theme = theme_for(*view, art.themes);
    const Theme& base = default_theme();
    bool own_measure = drawn.has_value() || theme.font_size != base.font_size
        || theme.small_font_size != base.small_font_size;
    Measure themed = own_measure ? create_measure(theme, art.shapes, art.kinds) : Measure { };
    const Measure& measure = own_measure ? themed : measure_;
    auto last = last_.find(view_id);
    Geometry geometry = layout_nodes(*view, measure, last == last_.end() ? nullptr : &last->second);
    place_decorations(geometry, *view, measure_);
    // The view as the canvas draws it is the next layout's start, not a drawing for an export.
    if (in_notation) {
        last_.insert_or_assign(std::string(view_id), geometry);
        drop_layer_.reset();
    }
    RenderOptions options;
    options.shapes = art.shapes;
    options.kinds = art.kinds;
    options.relationships = art.relationships;
    options.line_notations = art.line_notations;
    options.kind_facts = art.kind_facts;
    options.relationship_ends = art.relationship_ends;
    options.theme = &theme;
    SvgScene scene = render_scene(*view, geometry, options);
    return ViewRender { std::move(*view), std::move(geometry), std::move(scene) };
}

namespace {

    /// Whether an operation (or any step of a batch) changes the view with this id.
    bool touches_view(const Operation& op, std::string_view id)
    {
        return std::visit(
            [&](const auto& o) -> bool {
                using T = std::decay_t<decltype(o)>;
                if constexpr (std::is_same_v<T, op::Batch>) {
                    return std::any_of(o.operations.begin(), o.operations.end(),
                        [&](const Operation& step) { return touches_view(step, id); });
                } else if constexpr (requires { o.view; }) {
                    if constexpr (std::is_convertible_v<decltype(o.view), std::string_view>) {
                        return std::string_view(o.view) == id;
                    } else {
                        return false;
                    }
                } else {
                    return false;
                }
            },
            static_cast<const Operation::variant&>(op));
    }

    /// The view renames an operation makes (a batch's in order), as (from, to) pairs.
    void view_renames(const Operation& op, std::vector<std::pair<ViewId, ViewId>>& out)
    {
        if (const auto* batch = std::get_if<op::Batch>(&op)) {
            for (const auto& step : batch->operations) {
                view_renames(step, out);
            }
        } else if (const auto* rename = std::get_if<op::RenameView>(&op)) {
            out.emplace_back(rename->id, rename->to);
        }
    }

} // namespace

Result<dsl::SourceUpdate> Session::apply(const Operation& requested)
{
    auto prepared = prepare(requested);
    if (!prepared) {
        return prepared.error();
    }
    auto& [op, update] = *prepared;
    return adopt(op, std::move(update));
}

Result<dsl::SourceUpdate> Session::apply_shown(
    Operation op, std::string_view view_id, const std::vector<ElementId>& elements)
{
    auto after = apply_operation(model_, op);
    if (!after) {
        return after.error();
    }
    auto show = show_in_view_operation(after->model, view_id, elements, kind_bases(art_.kinds));
    if (!show) {
        return apply(op);
    }
    op::Batch both;
    if (auto* steps = std::get_if<op::Batch>(&op)) {
        both = std::move(*steps);
    } else {
        both.operations.push_back(std::move(op));
    }
    both.operations.push_back(std::move(*show));
    return apply(std::move(both));
}

RelationshipId follow_line_renames(
    RelationshipId id, const std::vector<op::RenameRelationships::Rename>& renames)
{
    for (const auto& r : renames) {
        if (r.from == id) {
            return r.to;
        }
    }
    return id;
}

Selection follow_line_renames(
    Selection selection, const std::vector<op::RenameRelationships::Rename>& renames)
{
    if (renames.empty()) {
        return selection;
    }
    for (auto& line : selection.relationships) {
        line = follow_line_renames(std::move(line), renames);
    }
    return selection;
}

Result<std::pair<Operation, dsl::SourceUpdate>> Session::prepare(const Operation& requested) const
{
    // A document without views is drawn in an implied `view default`, and a scenario no view draws
    // in a view of its own; neither is in the text. A change to such a view (a drag, a resize)
    // writes the view into the text first, so it has somewhere to go.
    Operation op = requested;
    std::vector<Operation> first;
    const bool any_implied = parsed_.model.views.empty() || !parsed_.model.scenarios.empty();
    if (any_implied) {
        Model drawn = with_default_view(parsed_.model);
        for (const auto& v : drawn.views) {
            if (!parsed_.model.views.contains(v.id) && touches_view(requested, v.id)) {
                first = detail::write_out(parsed_.model, drawn, v.id);
                break;
            }
        }
    }
    if (!first.empty()) {
        op::Batch batch { std::move(first) };
        if (const auto* inner = std::get_if<op::Batch>(&requested)) {
            batch.operations.insert(
                batch.operations.end(), inner->operations.begin(), inner->operations.end());
        } else {
            batch.operations.push_back(requested);
        }
        op = std::move(batch);
    }
    auto update = dsl::update_source(source_, op, &parsed_);
    if (!update) {
        return update.error();
    }
    return std::pair { std::move(op), std::move(*update) };
}

Result<std::optional<StepChange>> Session::edit_steps(
    std::string_view id, StepEdit edit, std::optional<std::size_t> row, std::string_view text)
{
    auto change = edit_scenario_steps(source_, parsed_, id, edit, row, text);
    if (!change || !*change) {
        return change;
    }
    // No operation made it, so no view is renamed: an empty batch says so.
    (*change)->update = adopt(op::Batch { }, std::move((*change)->update));
    return change;
}

Result<std::optional<StepChange>> Session::edit_steps_on_canvas(
    std::string_view id, const StepGesture& gesture)
{
    auto change = edit_scenario_on_canvas(source_, parsed_, id, gesture);
    if (!change || !*change) {
        return change;
    }
    (*change)->update = adopt(op::Batch { }, std::move((*change)->update));
    return change;
}

dsl::SourceUpdate Session::adopt(const Operation& op, dsl::SourceUpdate update)
{
    std::string before = std::exchange(source_, update.source);
    parsed_ = update.result;
    keep_imports_of(parsed_);
    // An edit of the library imports may change the libraries the text is read with.
    if (options_provider_ && !options_.contains(library_uses_key(parsed_.model.libraries))
        && ask_parse_options(parsed_.model)) {
        parsed_ = parse_with_options();
        update.result = parsed_;
    }
    if (check_notation_) {
        check_notation_now();
        update.result.diagnostics = parsed_.diagnostics;
    }
    // A renamed view keeps its last layout, so it is drawn as it was and no later view of the old
    // name starts from it.
    std::vector<std::pair<ViewId, ViewId>> renames;
    view_renames(op, renames);
    for (const auto& [from, to] : renames) {
        auto node = last_.extract(from);
        last_.erase(to);
        if (node) {
            node.key() = to;
            last_.insert(std::move(node));
        }
    }
    // Lines named for their routes keep their last layout under their new ids.
    if (!update.renamed_lines.empty()) {
        std::vector<std::pair<std::string, std::string>> lines;
        lines.reserve(update.renamed_lines.size());
        for (const auto& r : update.renamed_lines) {
            lines.emplace_back(r.from, r.to);
        }
        for (auto& [view, geometry] : last_) {
            geometry.edges.rename_all(lines);
        }
    }
    model_ = with_default_view(parsed_.model);
    drop_layer_.reset();
    update_shapes();
    if (listener_) {
        listener_(SessionEvent { SessionEvent::Kind::Source, before, &update });
    }
    return update;
}

Result<const Geometry*> Session::last_geometry(std::string_view view_id)
{
    auto last = last_.find(view_id);
    if (last == last_.end()) {
        auto rendered = render(view_id);
        if (!rendered) {
            return rendered.error();
        }
        last = last_.find(view_id);
        if (last == last_.end()) {
            return fail("View \"", view_id, "\" has no layout");
        }
    }
    return &last->second;
}

std::optional<DropLayer> Session::layer_of(const LayoutGraph& graph, const ResolvedView& view,
    const Geometry& last, const ElementId& id) const
{
    // The nodes the layout lays out beside it may share its layer: those of the layout graph with
    // the same parent (an element or a group) and the same lanes, and neither a lane nor a box
    // drawn round its members, which no layer holds. The graph is the layout's own, so its siblings
    // are the engines'. It is built with the default measure, which does not know a library's lanes
    // or tables: the lanes are read from the drawn geometry instead, rows have no layer
    // (drop_hint), and a group of either sort is no mate.
    // Only lanes split a layer; a box drawn round its members does not (layered.cpp).
    const auto& lanes = last.lanes;
    auto lanes_of = [&lanes](const LayoutNode& n) {
        std::vector<std::string_view> in;
        for (const auto& g : n.in) {
            if (lanes.contains(g)) {
                in.push_back(g);
            }
        }
        std::ranges::sort(in);
        return in;
    };
    const auto self = std::ranges::find(graph.nodes, id, &LayoutNode::id);
    if (self == graph.nodes.end() || self->grouping != Grouping::None || lanes.contains(id)) {
        return std::nullopt;
    }
    const auto in = lanes_of(*self);
    DropLayer layer { view.view.layout.direction, { }, false };
    for (const auto& n : graph.nodes) {
        // Group and connector nodes are not the model's elements.
        if (n.id != id && n.grouping == Grouping::None && !lanes.contains(n.id)
            && n.parent == self->parent && model_.elements.contains(n.id) && lanes_of(n) == in) {
            layer.mates.push_back(n.id);
        }
    }
    return layer;
}

Result<std::optional<LayoutHint>> Session::drop_hint(
    std::string_view view_id, const ElementId& id, const Box& dropped, bool freeform)
{
    // What only a notation draws (a Chen diamond) is not the model's: no hint moves it.
    if (drawn_only(id) || !model_.elements.contains(id)) {
        return std::optional<LayoutHint> { };
    }
    auto last = last_geometry(view_id);
    if (!last) {
        return last.error();
    }
    // A row stays where its table puts it.
    if ((*last)->row_tables.count(id)) {
        return std::optional<LayoutHint> { };
    }
    auto view = resolve_view(model_, view_id, kind_bases(art_.kinds));
    if (!view) {
        return view.error();
    }
    // A lifeline goes between the lifelines its middle is dropped between: an `order` of them all.
    if (view->view.layout.algorithm == "sequence") {
        const auto& seq = (*last)->sequence;
        if (!seq || !seq->lifelines.contains(id)) {
            return std::optional<LayoutHint> { };
        }
        const std::vector<ElementId> now = seq->lifelines.keys();
        const double x = dropped.x + dropped.width / 2;
        OrderHint order;
        order.elements.reserve(now.size());
        bool placed = false;
        for (const auto& other : now) {
            if (other == id) {
                continue;
            }
            if (!placed && x < seq->lifelines.find(other)->x) {
                order.elements.push_back(id);
                placed = true;
            }
            order.elements.push_back(other);
        }
        if (!placed) {
            order.elements.push_back(id);
        }
        if (order.elements == now) {
            return std::optional<LayoutHint> { };
        }
        return std::optional<LayoutHint> { std::move(order) };
    }
    // A fixed layout ignores relative hints, so a node goes exactly where it is dropped; an
    // adornment gets no hint at all, it keeps riding on its parent.
    if (view->view.layout.algorithm == "fixed") {
        if (adornment_move(model_, NamedLooks(model_.styles), **last, id, { dropped.x, dropped.y })
                .adornment) {
            return std::optional<LayoutHint> { };
        }
        freeform = true;
    }
    // A port goes where it is dropped, on its owner's edge (place_ports).
    if (view->is_port(id)) {
        freeform = true;
    }
    if (freeform) {
        return hint_for_drop(**last, id, dropped, { }, true);
    }
    // The same for every pointer move of one drag: worked out once, until the text or a layout
    // changes. The graph is the layout's own, so the boxes and layers are the engines'.
    if (!drop_layer_ || drop_layer_->view != view_id || drop_layer_->id != id) {
        const LayoutGraph graph = to_layout_graph(*view, default_measure());
        std::vector<ElementId> visible;
        for (const auto& e : view->elements) {
            if (!(*last)->row_tables.count(e.id)) {
                visible.push_back(e.id);
            }
        }
        // Radial and force layouts have no layers (layer_of).
        const std::string& algorithm = view->view.layout.algorithm;
        std::optional<DropLayer> layer;
        if (algorithm != "radial" && algorithm != "force") {
            layer = layer_of(graph, *view, **last, id);
        }
        drop_layer_ = DropLayerCache { std::string(view_id), id, std::move(layer),
            drop_candidates(graph, visible, id, view->ports) };
    }
    return hint_for_drop(**last, id, dropped, drop_layer_->candidates, false, drop_layer_->layer);
}

Result<std::string> Session::export_svg(std::string_view view_id)
{
    auto r = render(view_id);
    if (!r) {
        return r.error();
    }
    std::optional<LibraryArt> drawn;
    if (const auto& n = r->view.view.notation; n && art_.notations && art_.notations(*n)) {
        drawn = notation_art(art_, n);
    }
    const LibraryArt& art = drawn ? *drawn : art_;
    RenderOptions options;
    options.shapes = art.shapes;
    options.kinds = art.kinds;
    options.relationships = art.relationships;
    options.line_notations = art.line_notations;
    options.kind_facts = art.kind_facts;
    options.relationship_ends = art.relationship_ends;
    options.themes = art.themes;
    return render_svg(r->view, r->geometry, options);
}

Result<std::optional<dsl::SourceUpdate>> Session::drop(
    std::string_view view_id, const ElementId& id, const Box& dropped, bool freeform)
{
    if (drawn_only(id) || !model_.elements.contains(id)) {
        return std::optional<dsl::SourceUpdate> { };
    }
    if (const View* view = model_.views.find(view_id); view && view->layout.algorithm == "fixed") {
        auto last = last_geometry(view_id);
        if (!last) {
            return last.error();
        }
        if (AdornmentMove adorned = adornment_move(
                model_, NamedLooks(model_.styles), **last, id, { dropped.x, dropped.y });
            adorned.adornment) {
            if (!adorned.change) {
                return std::optional<dsl::SourceUpdate> { };
            }
            auto update = apply(*adorned.change);
            if (!update) {
                return update.error();
            }
            return std::optional<dsl::SourceUpdate> { std::move(*update) };
        }
    }
    auto hint = drop_hint(view_id, id, dropped, freeform);
    if (!hint) {
        return hint.error();
    }
    if (!*hint) {
        return std::optional<dsl::SourceUpdate> { };
    }
    // A lifeline's `order` lists every lifeline and is the view's one `order`; an `order` along a
    // layer goes in as ViewEdit::place says.
    const auto drawn = last_.find(view_id);
    const bool lifeline = drawn != last_.end() && drawn->second.sequence
        && std::holds_alternative<OrderHint>(**hint);
    Result<Operation> op = lifeline ? ViewEdit(model_, view_id).order(std::move(**hint))
                                    : ViewEdit(model_, view_id).place(id, std::move(**hint));
    if (!op) {
        return op.error();
    }
    // An `order` the text already says (one the layout did not follow) changes nothing.
    if (const auto* batch = std::get_if<op::Batch>(&*op); batch && batch->operations.empty()) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto update = apply(*op);
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

Result<dsl::SourceUpdate> Session::connect(
    const ElementId& source, const ElementId& target, const std::optional<std::string>& label)
{
    if (drawn_only(source) || drawn_only(target)) {
        // `~employs` is the line `employs` drawn as a node: a line to the line is written `x ->
        // employs`.
        const std::string& drawn = drawn_only(source) ? source : target;
        const auto colon = drawn.find(':');
        const std::string line
            = drawn.substr(1, colon == std::string::npos ? std::string::npos : colon - 1);
        if (line.find("->") != std::string::npos) { // an unnamed line's derived id
            return Error { "This box is a line drawn by the view's notation: to draw a line to it, "
                           "name the line "
                           "(`name = …`) and write `x -> name`" };
        }
        return Error { "This box is the line \"" + line
            + "\" drawn by the view's notation: a line to it is written `x -> " + line + "`" };
    }
    return apply(connect_operation(
        model_, source, target, label, art_.line_connections, kind_bases(art_.kinds)));
}

std::optional<ElementId> Session::row_parent(std::string_view view_id, const std::string& kind,
    const std::optional<ElementId>& selected) const
{
    if (!selected) {
        return std::nullopt;
    }
    // A port goes on the selected element, or beside a selected port.
    const KindBaseResolver bases = kind_bases(art_.kinds);
    if (is_port_kind(model_.kinds, kind, bases)) {
        const Element* at = model_.elements.find(*selected);
        if (!at) {
            return std::nullopt;
        }
        return is_port_kind(model_.kinds, at->kind, bases) ? at->parent : selected;
    }
    if (!measure_.outline) {
        return std::nullopt;
    }
    Element added;
    added.kind = kind;
    apply_declared_kind(model_.kinds, added);
    if (measure_.outline(added) != "row") {
        return std::nullopt;
    }
    // The selected element as the view draws it: with its declared kind's and its style rules'
    // shape.
    auto view = resolve_view(model_, view_id, kind_bases(art_.kinds));
    if (!view) {
        return std::nullopt;
    }
    auto into = std::ranges::find(view->elements, *selected, &Element::id);
    if (into == view->elements.end()) {
        return std::nullopt;
    }
    const std::string table = measure_.container ? measure_.container(*into, view->kinds).shape
                                                 : measure_.outline(*into);
    if (table == "table") {
        return *selected;
    }
    // Beside a selected row, so Add, Add makes an entity's attributes one after another.
    if (measure_.outline(*into) == "row") {
        return into->parent;
    }
    return std::nullopt;
}

bool Session::is_port(const ElementId& id) const
{
    const Element* e = model_.elements.find(id);
    return e && is_port_kind(model_.kinds, e->kind, kind_bases(art_.kinds));
}

bool Session::can_contain(const ElementId& id) const
{
    const Element* e = model_.elements.find(id);
    return e && dd::can_contain(model_.kinds, e->kind, kind_bases(art_.kinds));
}

std::vector<ElementId> Session::closed_to_drops(const ViewRender& render) const
{
    const KindBaseResolver bases = kind_bases(art_.kinds);
    std::unordered_map<std::string_view, bool> kinds; // each kind's answer once
    std::vector<ElementId> out;
    for (const Element& e : render.view.elements) {
        auto [it, first] = kinds.try_emplace(e.kind, true);
        if (first) {
            it->second = dd::can_contain(model_.kinds, e.kind, bases);
        }
        if (!it->second) {
            out.push_back(e.id);
        }
    }
    return out;
}

std::optional<Error> Session::containment_problem(
    const ElementId& parent, const std::string& kind) const
{
    const Element* owner = model_.elements.find(parent);
    const KindBaseResolver bases = kind_bases(art_.kinds);
    if (!owner || dd::can_contain(model_.kinds, owner->kind, bases)) {
        return std::nullopt;
    }
    if (is_port_kind(model_.kinds, owner->kind, bases)) {
        return Error { "A port holds nothing, and \"" + parent + "\" is a port" };
    }
    if (is_port_kind(model_.kinds, kind, bases)) {
        return std::nullopt;
    }
    return Error { "\"" + parent + "\" (" + owner->kind + ") can't contain other elements" };
}

bool Session::takes_body_fill(const ElementId& id) const
{
    const Element* e = model_.elements.find(id);
    if (!e) {
        return false;
    }
    const KindBaseResolver bases = kind_bases(art_.kinds);
    bool holds = false;
    for (const Element& child : model_.elements) {
        if (child.parent == id && !is_port_kind(model_.kinds, child.kind, bases)) {
            holds = true;
            break;
        }
    }
    // Drawn with the shape its style blocks or its declared kind give it, as resolve_view gives it.
    Element drawn = *e;
    apply_rule_shape(RuleIndex(model_.styles, model_.kinds, bases), drawn);
    apply_declared_kind(model_.kinds, drawn);
    return dd::takes_body_fill(drawn, holds, art_.kinds);
}

Result<std::pair<ElementId, dsl::SourceUpdate>> Session::create(const std::string& kind,
    const std::optional<ElementId>& parent, const std::optional<std::string>& name,
    const std::optional<std::string>& shape, std::string_view view_id)
{
    // The language reports anything in an element that can't contain it.
    if (parent) {
        if (auto problem = containment_problem(*parent, kind)) {
            return std::move(*problem);
        }
    }
    if (!parent && is_port_kind(model_.kinds, kind, kind_bases(art_.kinds))) {
        return Error { "A port sits on an element's edge: select the element to add it to" };
    }
    // A library kind's element is named after the kind's label, or not at all when it hides it.
    std::optional<std::string> named = name;
    if (!named && art_.kinds && kind.find(':') != std::string::npos) {
        if (auto art = art_.kinds(kind)) {
            named = new_element_name(
                model_.fresh_element_id(kind_name(kind), parent), art->label, art->hide_name);
        }
    }
    Created c = create_operation(model_, kind, parent, named, shape);
    const std::vector<ElementId> created { c.id };
    auto update = view_id.empty() ? apply(c.operation)
                                  : apply_shown(std::move(c.operation), view_id, created);
    if (!update) {
        return update.error();
    }
    return std::pair { c.id, std::move(*update) };
}

Result<std::pair<ElementId, dsl::SourceUpdate>> Session::add_interface(
    const ElementId& owner, bool provided, std::string_view view_id)
{
    const Element* at = model_.elements.find(owner);
    if (!at) {
        return Error { "Element \"" + owner + "\" not found" };
    }
    // Beside the owner, or beside a port's owner: a port holds nothing.
    std::optional<ElementId> parent = at->parent;
    if (parent && is_port(owner)) {
        if (const Element* port_owner = model_.elements.find(*parent)) {
            parent = port_owner->parent;
        }
    }
    std::vector<Operation> operations;
    std::optional<std::string> alias = library_alias(model_, "uml");
    if (!alias) {
        LibraryUse use = library::new_library_use(model_, "uml");
        alias = use.alias;
        operations.emplace_back(op::UseLibrary { std::move(use), std::nullopt });
    }
    const auto named = library::builtin_kind_name("uml", "interface");
    const std::string name = new_element_name(model_.fresh_element_id("interface", parent),
        named ? std::string_view(named->label) : std::string_view("Interface"),
        named && named->hide_name);
    Created c = create_operation(model_, *alias + ":interface", parent, name);
    operations.push_back(std::move(c.operation));
    const Endpoint from { owner }, to { c.id };
    Relationship line = make_relationship(dsl::relationship_id(from, to), from, to);
    line.kind = *alias + (provided ? ":provides" : ":requires");
    operations.emplace_back(op::AddRelationship { std::move(line) });
    Operation added = op::Batch { std::move(operations) };
    auto update = view_id.empty() ? apply(added) : apply_shown(std::move(added), view_id, { c.id });
    if (!update) {
        return update.error();
    }
    return std::pair { c.id, std::move(*update) };
}

namespace {

    /// The kind a uml provides or requires line `r` is switched to (`uml:requires` for
    /// `uml:provides`), in the alias `model` gives the uml library; none for any other line.
    std::optional<std::string> switched_interface_kind(const Model& model, const Relationship* r)
    {
        if (!r || !r->kind) {
            return std::nullopt;
        }
        const std::optional<std::string> alias = library_alias(model, "uml");
        if (!alias) {
            return std::nullopt;
        }
        const std::string provides = *alias + ":provides", requires_ = *alias + ":requires";
        if (*r->kind == provides) {
            return requires_;
        }
        if (*r->kind == requires_) {
            return provides;
        }
        return std::nullopt;
    }

} // namespace

bool Session::is_interface_line(const RelationshipId& relationship) const
{
    return switched_interface_kind(model_, model_.relationships.find(relationship)).has_value();
}

Result<dsl::SourceUpdate> Session::switch_interface_line(const RelationshipId& relationship)
{
    const Relationship* found = model_.relationships.find(relationship);
    std::optional<std::string> kind = switched_interface_kind(model_, found);
    if (!kind) {
        if (!found) {
            return Error { "Relationship \"" + relationship + "\" not found" };
        }
        const std::string alias = library_alias(model_, "uml").value_or("uml");
        return Error { "Only a -[" + alias + ":provides]-> or -[" + alias
            + ":requires]-> line switches between the two, and \"" + relationship
            + "\" is neither" };
    }
    Relationship r = *found;
    r.kind = std::move(kind);
    return apply(op::UpdateRelationship { std::move(r) });
}

namespace {

    /// Whether removing element `id` takes nothing but it and the view statements that only place
    /// it
    /// (`pin`, `size`, and `include` in view `view_id`, where it was joined): no facts or clauses
    /// of its own (`on`, `in`, a group), nothing in it or on it, no line, no other element's or
    /// line's fact, and no group, view, `include` in another view, style block, decoration, hint or
    /// scenario step that names it. A joined interface goes only then.
    bool stands_alone(const Model& model, const ElementId& id, std::string_view view_id)
    {
        const Element* e = model.elements.find(id);
        if (!e || !e->classifiers.empty() || e->description || !e->tags.empty()
            || !e->compartments.empty() || !e->facts.empty() || !e->properties.empty() || e->style
            || !e->member_of.empty() || e->on || e->on_relationship || e->group) {
            return false;
        }
        auto in_facts = [&](const Facts& facts) {
            return std::ranges::any_of(facts, [&](const Fact& f) {
                return f.value_kind == FactValueKind::Element
                    && std::ranges::find(f.values, id) != f.values.end();
            });
        };
        if (std::ranges::any_of(
                model.elements, [&](const Element& other) { return in_facts(other.facts); })
            || std::ranges::any_of(
                model.relationships, [&](const Relationship& r) { return in_facts(r.facts); })) {
            return false;
        }
        if (model.removed_with(id).size() != 1) {
            return false;
        }
        for (const auto& other : model.elements) {
            if (std::ranges::find(other.member_of, id) != other.member_of.end()) {
                return false;
            }
        }
        for (const auto& r : model.relationships) {
            if (r.source.element == id || r.target.element == id
                || std::ranges::find(r.member_of, id) != r.member_of.end()) {
                return false;
            }
        }
        auto names = [&](const std::vector<ElementId>& ids) {
            return std::ranges::find(ids, id) != ids.end();
        };
        // A style block of its own (`style need { … }`).
        for (const auto& rule : model.styles) {
            if (rule.target == StyleTarget::Elements && rule.kind == id) {
                return false;
            }
        }
        for (const auto& scenario : model.scenarios) {
            if (names(sequence_participants(scenario.steps))) {
                return false;
            }
        }
        for (const auto& view : model.views) {
            // Another view that shows it by name would lose it (and draw its lines' ends alone).
            if (view.scope == id
                || (view.id != view_id
                    && std::ranges::find(view.include, id) != view.include.end())) {
                return false;
            }
            for (const auto& d : view.decorations) {
                if (d.reference == id || names(d.around)) {
                    return false;
                }
            }
            for (const auto& hint : view.hints) {
                if (const auto* pin = std::get_if<PinHint>(&hint)) {
                    if (pin->reference == id) {
                        return false;
                    }
                } else if (const auto* align = std::get_if<AlignHint>(&hint)) {
                    if (names(align->elements)) {
                        return false;
                    }
                } else if (const auto* order = std::get_if<OrderHint>(&hint)) {
                    if (names(order->elements)) {
                        return false;
                    }
                } else if (const auto* turn = std::get_if<RotateHint>(&hint)) {
                    if (turn->element == id) {
                        return false;
                    }
                } else if (const auto* direction = std::get_if<DirectionHint>(&hint)) {
                    if (direction->element == id) {
                        return false;
                    }
                }
            }
        }
        return true;
    }

} // namespace

Result<dsl::SourceUpdate> Session::join_interfaces(
    std::string_view view_id, const ElementId& dropped, const ElementId& onto)
{
    if (dropped == onto) {
        return Error { "An interface cannot be joined to itself" };
    }
    // What the view draws as a ball or a socket, as the canvas offers it.
    auto drawn = render(view_id);
    if (!drawn) {
        return drawn.error();
    }
    const auto& symbols = drawn->scene.interface_symbols;
    const auto from = symbols.find(dropped), to = symbols.find(onto);
    for (const auto& [id, found] : { std::pair { &dropped, from }, std::pair { &onto, to } }) {
        if (found == symbols.end()) {
            return Error { "\"" + *id
                + "\" is not drawn as a ball or a socket here, so nothing joins it" };
        }
    }
    // Joining connects what provides an interface to what requires it, as the view draws them.
    // Two that are only provided (two balls), or only required (two sockets), would become one
    // with nothing on its other side: UML allows several providers of one interface, and a line can
    // still be reconnected by itself, but this drop connects nothing, so it is refused.
    if (!joining_connects(from->second, to->second)) {
        const bool provided = from->second.provided;
        return Error { std::string("Both interfaces are only ")
            + (provided ? "provided" : "required")
            + ", so joining them connects nothing: join it to a "
            + (provided ? "socket or a ball in a socket" : "ball or a ball in a socket") };
    }
    // As the drawing reads a line: by the library kind it comes down to, whatever the alias
    // (`kind uses = uml:requires`).
    auto interface_line = [](const Model& model, const Relationship& r) {
        if (r.target.relationship || !r.kind) {
            return false;
        }
        const std::string named
            = library_named(model.libraries, relationship_kind_root(model.kinds, *r.kind));
        return named == "uml:provides" || named == "uml:requires";
    };
    // Each step is worked out on, and written to, the text the steps before it give: the ids a
    // step names are those reading that text derives (a line removed renumbers its parallels). The
    // session then takes the last text as one change.
    std::vector<Operation> steps;
    std::optional<dsl::SourceUpdate> last;
    std::vector<op::RenameRelationships::Rename> renamed;
    bool minimal = true;
    auto step = [&](Operation op) -> std::optional<Error> {
        auto update = last ? dsl::update_source(last->source, op, &last->result)
                           : dsl::update_source(source_, op, &parsed_);
        if (!update) {
            return update.error();
        }
        // A line a step renames for its route is named from then on, so no later step renames it
        // again: the steps' renames, one after another, are each from an id of the text before.
        renamed.insert(renamed.end(), update->renamed_lines.begin(), update->renamed_lines.end());
        minimal = minimal && update->minimal;
        last = std::move(*update);
        steps.push_back(std::move(op));
        return std::nullopt;
    };
    auto now = [&]() -> const dsl::ParseResult& { return last ? last->result : parsed_; };
    // Bounded by the lines there are: each step moves or removes one.
    for (std::size_t left = parsed_.model.relationships.size(); left > 0; --left) {
        const dsl::ParseResult& parsed = now();
        const Model& model = parsed.model;
        const Relationship* line = nullptr;
        for (const auto& r : model.relationships) {
            if (r.target.element == dropped && interface_line(model, r)) {
                line = &r;
                break;
            }
        }
        if (!line) {
            break;
        }
        // It repeats a line already there, word for word, and nothing names it or hangs from it: it
        // goes. Anything else is moved.
        const auto written = parsed.source_map.relationships.find(line->id);
        const bool named
            = written == parsed.source_map.relationships.end() || written->second.id.has_value();
        const bool held = std::ranges::any_of(model.relationships, [&](const Relationship& r) {
            return r.source.relationship == line->id || r.target.relationship == line->id;
        });
        const bool repeated = !named && !held
            && std::ranges::any_of(model.relationships, [&](const Relationship& r) {
                   if (r.target.element != onto || r.target.relationship) {
                       return false;
                   }
                   Relationship same = *line;
                   same.id = r.id;
                   same.target = r.target;
                   return same == r;
               });
        std::optional<Operation> op;
        if (repeated) {
            op = delete_operation(model, Selection { { }, { line->id } });
        } else {
            auto moved = IdRename(parsed).reconnect(line->id, End::Target, Endpoint { onto });
            if (!moved) {
                return moved.error();
            }
            op = std::move(*moved);
        }
        if (!op) {
            break;
        }
        if (auto failed = step(std::move(*op))) {
            return *failed;
        }
    }
    if (steps.empty()) {
        return Error { "No line provides or requires \"" + dropped
            + "\", so it has nothing to join" };
    }
    if (stands_alone(now().model, dropped, view_id)) {
        if (auto removed = delete_operation(now().model, Selection { { dropped }, { } })) {
            if (auto failed = step(std::move(*removed))) {
                return *failed;
            }
        }
    }
    last->edits = dsl::diff_edit(source_, last->source);
    last->renamed_lines = std::move(renamed);
    last->minimal = minimal;
    return adopt(op::Batch { std::move(steps) }, std::move(*last));
}

Result<std::optional<dsl::SourceUpdate>> Session::move_decoration(
    std::string_view view_id, std::size_t index, Point at)
{
    auto op = ViewEdit(model_, view_id).move_decoration(index, at);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto update = apply(**op);
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

Result<dsl::SourceUpdate> Session::draw_arrow(
    std::string_view view_id, const ArrowTarget& from, const ArrowTarget& to)
{
    auto op = ViewEdit(model_, view_id).draw_arrow(from, to);
    if (!op) {
        return op.error();
    }
    return apply(*op);
}

Result<std::optional<dsl::SourceUpdate>> Session::reconnect_arrow(
    std::string_view view_id, std::size_t index, End end, const ArrowTarget& onto)
{
    auto op = ViewEdit(model_, view_id).reconnect_arrow(index, end, onto);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto update = apply(**op);
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

Result<std::optional<dsl::SourceUpdate>> Session::move(
    std::string_view view_id, const std::vector<ElementId>& ids, Point offset)
{
    auto last = last_geometry(view_id);
    if (!last) {
        return last.error();
    }
    // Rows go with their tables.
    std::vector<ElementId> moved;
    for (const auto& id : ids) {
        if (!(*last)->row_tables.count(id)) {
            moved.push_back(id);
        }
    }
    if (moved.empty()) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto op = ViewEdit(model_, view_id).move(**last, moved, offset);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto update = apply(**op);
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

Result<std::optional<dsl::SourceUpdate>> Session::remove(
    const Selection& selection, std::string_view view)
{
    auto op = delete_operation(model_, selection, view);
    if (!op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto update = apply(*op);
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

Result<std::optional<dsl::SourceUpdate>> Session::remove_from_view(
    std::string_view view_id, const Selection& selection)
{
    auto op = remove_from_view_operation(model_, view_id, selection, kind_bases(art_.kinds));
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto update = apply(**op);
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

namespace {

    Result<const View*> fixed_view(
        const Model& model, std::string_view view_id, std::string_view what)
    {
        const View* view = model.views.find(view_id);
        if (!view) {
            return fail("View \"", view_id, "\" not found");
        }
        if (view->layout.algorithm != "fixed") {
            return fail(
                what, " works in views with `layout fixed`; this one is laid out automatically");
        }
        return view;
    }

} // namespace

Result<std::optional<dsl::SourceUpdate>> Session::resize(
    std::string_view view_id, const ElementId& id, const Box& box)
{
    if (drawn_only(id)) {
        return std::optional<dsl::SourceUpdate> { }; // the notation sizes it
    }
    const View* found = model_.views.find(view_id);
    if (!found) {
        return Error { "View \"" + std::string(view_id) + "\" not found" };
    }
    if (!model_.elements.contains(id)) {
        return Error { "Element \"" + id + "\" not found" };
    }
    if (placed_row(view_id, id)) {
        return std::optional<dsl::SourceUpdate> { }; // its table sizes it
    }
    if (found->layout.algorithm != "fixed") {
        auto op = ViewEdit(model_, view_id).size(id, Size { box.width, box.height });
        if (!op) {
            return op.error();
        }
        if (!*op) {
            return std::optional<dsl::SourceUpdate> { };
        }
        auto update = apply(**op);
        if (!update) {
            return update.error();
        }
        return std::optional<dsl::SourceUpdate> { std::move(*update) };
    }
    auto view = fixed_view(model_, view_id, "Resizing");
    if (!view) {
        return view.error();
    }
    const NamedLooks looks(model_.styles);
    if (const Element* e = model_.elements.find(id); e && anchor_of(*e, looks)) {
        // An adornment keeps its spot on its parent: the new corner goes into its anchor offset and
        // the new size into `size`.
        auto last = last_geometry(view_id);
        if (!last) {
            return last.error();
        }
        if (AdornmentMove adorned = adornment_move(model_, looks, **last, id, { box.x, box.y });
            adorned.adornment) {
            auto sized = ViewEdit(model_, view_id).size(id, Size { box.width, box.height });
            if (!sized) {
                return sized.error();
            }
            std::vector<Operation> steps;
            if (adorned.change) {
                steps.push_back(std::move(*adorned.change));
            }
            if (*sized) {
                steps.push_back(std::move(**sized));
            }
            if (steps.empty()) {
                return std::optional<dsl::SourceUpdate> { };
            }
            auto update = apply(steps.size() == 1 ? std::move(steps.front())
                                                  : Operation { op::Batch { std::move(steps) } });
            if (!update) {
                return update.error();
            }
            return std::optional<dsl::SourceUpdate> { std::move(*update) };
        }
    }
    PinAtHint pin { id, js_round(box.x), js_round(box.y), std::max(1.0, js_round(box.width)),
        std::max(1.0, js_round(box.height)) };
    const auto& hints = (*view)->hints;
    for (std::size_t i = hints.size(); i-- > 0;) {
        if (hint_places(hints[i], id)) {
            if (hints[i] == LayoutHint { pin }) {
                return std::optional<dsl::SourceUpdate> { };
            }
            break;
        }
    }
    auto op = ViewEdit(model_, view_id).place(id, std::move(pin));
    if (!op) {
        return op.error();
    }
    auto update = apply(*op);
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

Result<std::optional<dsl::SourceUpdate>> Session::fit(
    std::string_view view_id, const std::vector<ElementId>& ids)
{
    std::vector<ElementId> written;
    for (const auto& id : ids) {
        if (!drawn_only(id)) {
            written.push_back(id);
        }
    }
    if (written.empty()) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto op = ViewEdit(model_, view_id).fit(written, kind_bases(art_.kinds));
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto update = apply(**op);
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

Result<std::optional<dsl::SourceUpdate>> Session::rotate(
    std::string_view view_id, const ElementId& id, double degrees)
{
    if (drawn_only(id) || placed_row(view_id, id)) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto op = ViewEdit(model_, view_id).rotate(id, degrees);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto update = apply(**op);
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

Result<std::optional<dsl::SourceUpdate>> Session::reroute(
    std::string_view view_id, const RelationshipId& relationship, const std::vector<Point>& points)
{
    if (drawn_only(relationship)) {
        return std::optional<dsl::SourceUpdate> { }; // a half of a line drawn as a node
    }
    auto view = fixed_view(model_, view_id, "Moving bend points");
    if (!view) {
        return view.error();
    }
    // A line from a row is drawn from the row's side, square; bend points would be ignored.
    // Clearing a route (no points) is still allowed, so a leftover one can go.
    if (const Relationship* r = model_.relationships.find(relationship); r && !points.empty()
        && (placed_row(view_id, r->source.element) || placed_row(view_id, r->target.element))) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto op = ViewEdit(model_, view_id).route(relationship, points);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto update = apply(**op);
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

Result<std::optional<dsl::SourceUpdate>> Session::set_connector(std::string_view view_id,
    const RelationshipId& relationship, const std::optional<std::string>& label)
{
    auto op = ViewEdit(model_, view_id).connector(relationship, label);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto update = apply(**op);
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

Result<std::optional<Session::Reconnected>> Session::reconnect(
    const RelationshipId& id, End end, const Endpoint& to)
{
    if (drawn_only(id) || drawn_only(to.element)
        || (to.relationship && drawn_only(*to.relationship))) {
        return std::optional<Reconnected> { };
    }
    auto op = IdRename(parsed_).reconnect(id, end, to);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<Reconnected> { };
    }
    const auto& reconnect = std::get<op::ReconnectRelationship>(**op);
    auto renamed = reconnect.renames.find(id);
    RelationshipId after = renamed == reconnect.renames.end() ? id : renamed->second;
    auto update = apply(**op);
    if (!update) {
        return update.error();
    }
    after = follow_line_renames(std::move(after), update->renamed_lines);
    return std::optional<Reconnected> { Reconnected { std::move(after), std::move(*update) } };
}

std::vector<TagLook> Session::tag_looks(std::string_view view_id) const
{
    return view_tag_looks(model_, view_id, art_.themes);
}

Result<std::optional<dsl::SourceUpdate>> Session::set_tag_look(
    std::string_view view_id, const Selection& selection, const std::string& tag)
{
    auto op = tag_look_operation(model_, selection, tag_looks(view_id), tag);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto update = apply(**op);
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

Result<std::optional<dsl::SourceUpdate>> Session::update_element(const Element& element)
{
    const Element* existing = model_.elements.find(element.id);
    if (!existing) {
        return Error { "Element \"" + element.id + "\" not found" };
    }
    if (*existing == element) {
        return std::optional<dsl::SourceUpdate> { };
    }
    if (element.kind != existing->kind) {
        if (auto clash = kind_name_problem(model_, element.kind)) {
            return Error { std::move(*clash) };
        }
        // The new kind may not go in its parent, nor contain what is in the element: the text would
        // leave that out.
        if (element.parent) {
            if (auto problem = containment_problem(*element.parent, element.kind)) {
                return std::move(*problem);
            }
        }
        const KindBaseResolver bases = kind_bases(art_.kinds);
        if (!dd::can_contain(model_.kinds, element.kind, bases)) {
            if (const Element* inside = contained_in(model_, element.id, bases)) {
                return Error { cannot_contain(element, inside->id) + ": move it out first" };
            }
        }
    }
    if (auto problem = group_problem(model_, element, kind_bases(art_.kinds))) {
        return Error { std::move(*problem) };
    }
    auto update = apply(op::UpdateElement { element });
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

void Session::follow_in_layouts(const ElementId& id, const ElementId& to,
    const std::map<RelationshipId, RelationshipId>& relationships,
    const std::map<GroupId, GroupId>& groups)
{
    std::vector<std::pair<std::string, std::string>> nodes;
    for (auto& [from, now] : parsed_.model.renamed_ids(id, to)) {
        nodes.emplace_back(from, std::move(now));
    }
    for (const auto& [from, now] : groups) {
        nodes.emplace_back(group_node_id(from), group_node_id(now));
    }
    std::vector<std::pair<std::string, std::string>> edges(
        relationships.begin(), relationships.end());
    for (auto& [view, geometry] : last_) {
        // At once: groups may renumber in a chain (`z/G` becomes `z/G#2` as `a/G` becomes `z/G`).
        geometry.nodes.rename_all(nodes);
        geometry.rotations.rename_all(nodes);
        geometry.attachments.rename_all(nodes);
        geometry.edges.rename_all(edges);
        std::map<std::string, std::string, std::less<>> rows;
        auto renamed_id = [&](const std::string& old) {
            auto it = std::find_if(
                nodes.begin(), nodes.end(), [&](const auto& n) { return n.first == old; });
            return it == nodes.end() ? old : it->second;
        };
        for (const auto& [row, table] : geometry.row_tables) {
            rows.emplace(renamed_id(row), renamed_id(table));
        }
        geometry.row_tables = std::move(rows);
    }
}

namespace {

    /// How a view draws an element: whether it does, and the nearest box it draws round it.
    struct DrawnPlace {
        bool shown = false;
        std::optional<ElementId> container;
        bool operator==(const DrawnPlace&) const = default;
    };

    /// Where `view` of `model` draws the element `id`.
    DrawnPlace drawn_place(
        const Model& model, const View& view, const ElementId& id, const KindBaseResolver& bases)
    {
        const ViewMembers members = ViewResolver(model, view, bases).members();
        const bool shown = members.shown.contains(id);
        const Element* e = model.elements.find(id);
        // No more steps than elements: parents read from JSON may form a cycle.
        for (std::size_t steps = 0; e && e->parent && steps < model.elements.size(); ++steps) {
            if (members.shown.contains(*e->parent)) {
                return { shown, e->parent };
            }
            e = model.elements.find(*e->parent);
        }
        return { shown, std::nullopt };
    }

} // namespace

Result<std::optional<Session::Reparented>> Session::reparent(std::string_view view_id,
    const ElementId& id, const std::optional<ElementId>& parent, const std::optional<Box>& dropped,
    bool freeform)
{
    // A box a notation draws for a line, and an adornment riding on its parent, move as drops do.
    const Element* element = model_.elements.find(id);
    auto as_drop = [&]() -> Result<std::optional<Reparented>> {
        if (!dropped) {
            return std::optional<Reparented> { };
        }
        auto update = drop(view_id, id, *dropped, freeform);
        if (!update) {
            return update.error();
        }
        if (!*update) {
            return std::optional<Reparented> { };
        }
        return std::optional<Reparented> { Reparented { id, std::move(**update) } };
    };
    if (!element && !drawn_only(id)) {
        return Error { "Element \"" + id + "\" not found" };
    }
    if (drawn_only(id) || (element->parent && anchor_of(*element, NamedLooks(model_.styles)))) {
        return as_drop();
    }
    if (is_port(id)) {
        return Error { "A port stays on its element: move the element instead" };
    }
    if (parent && is_port(*parent)) {
        return Error { "A port holds nothing: drop it on an element" };
    }
    if (parent && element->parent != parent) {
        if (auto problem = containment_problem(*parent, element->kind)) {
            return std::move(*problem);
        }
    }
    ElementId to;
    auto op = IdRename(parsed_).move_element(id, parent, &to);
    if (!op) {
        return op.error();
    }
    // Already there (a notation can draw an element in another parent than the model's): a drop.
    if (!*op) {
        return as_drop();
    }
    const auto& move = std::get<op::MoveElement>(**op);
    std::vector<Operation> steps { **op };
    std::vector<Operation> removals;
    // Where it was says nothing about its new container, so the layout places it there. A fixed
    // view has no such place: it is pinned where it was let go.
    auto moved = apply_operation(model_, **op);
    if (!moved) {
        return moved.error();
    }
    const KindBaseResolver bases = kind_bases(art_.kinds);
    for (const View& view : moved->model.views) {
        std::optional<Operation> place;
        if (view.layout.algorithm != "fixed") {
            auto cleared = ViewEdit(moved->model, view.id).unplace(to);
            if (!cleared) {
                return cleared.error();
            }
            // Another view may draw it in the same container as before, or in neither. Asked only
            // where there is something to remove: it resolves the view twice.
            const View* before = model_.views.find(view.id);
            if (*cleared && view.id != view_id && before
                && drawn_place(model_, *before, id, bases)
                    == drawn_place(moved->model, view, to, bases)) {
                continue;
            }
            place = std::move(*cleared);
        } else if (dropped && view.id == view_id) {
            auto pin = ViewEdit(moved->model, view_id)
                           .place(to,
                               PinAtHint { to, js_round(dropped->x), js_round(dropped->y),
                                   std::nullopt, std::nullopt });
            if (!pin) {
                return pin.error();
            }
            place = std::move(*pin);
        }
        if (!place) {
            continue;
        }
        // One flat batch: the text patches each step in place (a nested batch would be printed).
        // Every view's removals after every rewrite, so that each sort is one run, and one parse.
        auto add = [&](Operation&& step) {
            auto& to_steps = std::holds_alternative<op::RemoveHint>(step) ? removals : steps;
            to_steps.push_back(std::move(step));
        };
        if (auto* inner = std::get_if<op::Batch>(&*place)) {
            for (Operation& step : inner->operations) {
                add(std::move(step));
            }
        } else {
            add(std::move(*place));
        }
    }
    steps.insert(steps.end(), std::make_move_iterator(removals.begin()),
        std::make_move_iterator(removals.end()));
    const bool placed = steps.size() > 1;
    Operation change
        = placed ? Operation { op::Batch { std::move(steps) } } : std::move(steps.front());
    auto prepared = prepare(change);
    // As a rename does, a move the text cannot write in place is refused rather than printing the
    // whole file again: a reference the moved name would hide, for one. When only the views' hints
    // are what the text cannot patch, or cannot say at all (a pin that would not read back), the
    // move alone is written; it meets any refusal that is about the move.
    if (placed && (!prepared || !prepared->second.minimal)) {
        prepared = prepare(**op);
    }
    if (!prepared) {
        return prepared.error();
    }
    if (!prepared->second.minimal) {
        return Error { "\"" + id
            + "\" cannot move there in the text as it is written: move it in the text" };
    }
    // The last layouts follow the new ids, so the view starts from where everything was.
    follow_in_layouts(id, to, move.relationships, move.groups);
    auto& [written, text] = *prepared;
    auto update = adopt(written, std::move(text));
    return std::optional<Reparented> { Reparented { std::move(to), std::move(update) } };
}

Result<std::optional<ElementRename>> Session::rename_element(
    const ElementId& id, std::string_view to)
{
    auto renamed = editor::rename_element(source_, parsed_, id, to);
    if (!renamed) {
        return renamed.error();
    }
    if (!*renamed) {
        return std::optional<ElementRename> { };
    }
    // Last layouts follow the new ids, so the next layout starts from where everything was.
    const op::ChangeElementId& change = (*renamed)->operation;
    follow_in_layouts(id, change.to, change.relationships, change.groups);
    (*renamed)->update = adopt(change, std::move((*renamed)->update));
    return renamed;
}

Result<std::optional<dsl::SourceUpdate>> Session::update_relationship(
    const Relationship& relationship, const std::optional<std::string>& name,
    RelationshipId* renamed)
{
    auto op = update_relationship_operation(model_, relationship, name, renamed);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto update = apply(**op);
    if (!update) {
        return update.error();
    }
    if (renamed) {
        *renamed = follow_line_renames(std::move(*renamed), update->renamed_lines);
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

} // namespace dd::editor
