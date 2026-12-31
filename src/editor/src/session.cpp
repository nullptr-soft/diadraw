// The Session facade: the text and its model, the renders and exports of its views, and the edits
// the apps make through it, each written back into the text (with the lines the edits renamed).

#include "diadraw/editor/editor.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/base/overloaded.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/notation_check.hpp"
#include "diadraw/dsl/print.hpp"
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
    ahead_.reset(); // laid out for the model and the shapes as they were
    shown_current_ = false;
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
        return;
    }
    // An edit that imports a file reads it as the parse before says.
    parsed_.options.file = base_.file;
    parsed_.options.imports = base_.imports;
    parsed_.options.import_cache = base_.import_cache;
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

namespace {

    /// Whether the layout of a fixed view places this end of `r` itself, wherever a route would fix
    /// it on its box (see Session::fix_end).
    bool layout_places(
        const ResolvedView& view, const Geometry& geometry, const Relationship& r, End end)
    {
        if (r.source.relationship || r.target.relationship
            || r.source.element == r.target.element) {
            return true;
        }
        const ElementId& id = (end == End::Source ? r.source : r.target).element;
        if (view.is_port(id) || geometry.row_tables.contains(r.source.element)
            || geometry.row_tables.contains(r.target.element)) {
            return true;
        }
        // The end the lines of a category set share is at the set's circle: the set has a stem.
        return std::ranges::any_of(r.member_of, [&](const std::string& set) {
            if (!geometry.stems.contains(set) || !r.line_in(set)) {
                return false;
            }
            const auto shared = view.shared_ends.find(set);
            return shared != view.shared_ends.end() && shared->second.element == id
                && shared->second.target == (end == End::Target);
        });
    }

} // namespace

Result<Session::LaidOut> Session::lay_out(
    const Model& model, std::string_view view_id, const LayOutOptions& options)
{
    ++layouts_;
    auto view = resolve_view(model, view_id, kind_bases(art_.kinds));
    if (!view) {
        return view.error();
    }
    if (!options.in_notation) {
        view->view.notation.reset();
    }
    if (!options.turned) {
        drop_turns(view->view);
    }
    std::optional<LibraryArt> drawn;
    if (const auto& n = view->view.notation; n && art_.notations && art_.notations(*n)) {
        drawn = notation_art(art_, n);
    }
    const LibraryArt& art = drawn ? *drawn : art_;
    draw_in_notation(*view, art); // which can nest an element by its lines
    if (!options.lines) {
        view->relationships.clear();
        view->connectors.clear();
    }
    // Labels are measured in the theme's font sizes.
    Theme theme = theme_for(*view, art.themes);
    const Theme& base = default_theme();
    bool own_measure = drawn.has_value() || theme.font_size != base.font_size
        || theme.small_font_size != base.small_font_size;
    Measure themed = own_measure ? create_measure(theme, art.shapes, art.kinds) : Measure { };
    const Measure& measure = own_measure ? themed : measure_;
    auto last = last_.find(view_id);
    Geometry geometry = layout_nodes(*view, measure, last == last_.end() ? nullptr : &last->second);
    std::vector<std::pair<ElementId, NodeOutline>> outlines;
    if (view->view.layout.algorithm == "fixed" && options.lines) {
        for (const Element& e : view->elements) {
            if (const NodeOutline outline = element_outline(measure, e);
                outline != NodeOutline::Box) {
                outlines.emplace_back(e.id, outline);
            }
        }
    }
    return LaidOut { std::move(*view), std::move(drawn), std::move(theme), std::move(geometry),
        options.lines, std::move(outlines) };
}

Result<ViewRender> Session::render(std::string_view view_id, bool in_notation, bool turned)
{
    const bool on_canvas = in_notation && turned;
    std::optional<Ahead> ahead;
    if (on_canvas && ahead_ && ahead_->view == view_id) {
        ahead = std::exchange(ahead_, std::nullopt);
    }
    auto laid_out = ahead
        ? Result<LaidOut>(std::move(ahead->laid_out))
        : lay_out(model_, view_id, LayOutOptions { .in_notation = in_notation, .turned = turned });
    if (!laid_out) {
        return laid_out.error();
    }
    auto& [view, own_art, theme, geometry, lines, outlines] = *laid_out;
    const LibraryArt& art = own_art ? *own_art : art_;
    place_decorations(geometry, view, measure_);
    // The view as the canvas draws it is the next layout's start, not a drawing for an export.
    if (on_canvas) {
        last_.insert_or_assign(std::string(view_id), geometry);
        shown_ = view_id;
        shown_current_ = true;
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
    SvgScene scene = render_scene(view, geometry, options);
    std::vector<std::pair<RelationshipId, End>> placed_ends;
    if (view.view.layout.algorithm == "fixed") {
        for (const Relationship& r : view.relationships) {
            for (End end : { End::Source, End::Target }) {
                if (!r.implied && layout_places(view, geometry, r, end)) {
                    placed_ends.emplace_back(r.id, end);
                }
            }
        }
    }
    return ViewRender { std::move(view), std::move(geometry), std::move(scene), std::move(outlines),
        std::move(placed_ends) };
}

namespace {

    /// Whether an operation (or any step of a batch) changes the view with this id. One on the
    /// model counts when `in_model` does: it can change how any view is drawn.
    bool touches_view(const Operation& op, std::string_view id, bool in_model = false)
    {
        return std::visit(
            [&](const auto& o) -> bool {
                using T = std::decay_t<decltype(o)>;
                if constexpr (std::is_same_v<T, op::Batch>) {
                    return std::ranges::any_of(o.operations,
                        [&](const Operation& step) { return touches_view(step, id, in_model); });
                } else if constexpr (requires { std::string_view(o.view); }) {
                    return std::string_view(o.view) == id;
                } else {
                    return in_model;
                }
            },
            static_cast<const Operation::variant&>(op));
    }

    /// The first view an operation (or a step of a batch) names, if any.
    std::string_view named_view(const Operation& op)
    {
        return std::visit(
            [](const auto& o) -> std::string_view {
                using T = std::decay_t<decltype(o)>;
                if constexpr (std::is_same_v<T, op::Batch>) {
                    for (const Operation& step : o.operations) {
                        if (const std::string_view view = named_view(step); !view.empty()) {
                            return view;
                        }
                    }
                } else if constexpr (requires { std::string_view(o.view); }) {
                    return o.view;
                }
                return { };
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

std::string Session::edited_view(const Operation& op) const
{
    const bool in_shown = !shown_.empty() && touches_view(op, shown_, true);
    return in_shown ? shown_ : std::string(named_view(op));
}

Result<dsl::SourceUpdate> Session::apply_shown(
    Operation op, std::string_view view_id, const std::vector<ElementId>& elements)
{
    auto after = apply_operation(model_, op);
    if (!after) {
        return after.error();
    }
    auto show = show_in_view_operation(*after, view_id, elements, kind_bases(art_.kinds));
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
    op = detail::follow_names(parsed_.model, parsed_.options, std::move(op));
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
    (*change)->update = adopt(op::Batch { }, std::move((*change)->update), std::nullopt, shown_);
    return change;
}

Result<std::optional<StepChange>> Session::edit_steps_on_canvas(
    std::string_view id, const StepGesture& gesture)
{
    auto change = edit_scenario_on_canvas(source_, parsed_, id, gesture);
    if (!change || !*change) {
        return change;
    }
    (*change)->update = adopt(op::Batch { }, std::move((*change)->update), std::nullopt, shown_);
    return change;
}

dsl::SourceUpdate Session::adopt(const Operation& op, dsl::SourceUpdate update,
    std::optional<Ahead> ahead, std::string_view in_view)
{
    ahead = settle_hints(
        op, update, std::move(ahead), in_view.empty() ? edited_view(op) : std::string(in_view));
    return adopt_checked(op, std::move(update), std::move(ahead));
}

dsl::SourceUpdate Session::adopt_checked(
    const Operation& op, dsl::SourceUpdate update, std::optional<Ahead> ahead)
{
    std::string before = std::exchange(source_, update.source);
    parsed_ = update.result;
    keep_imports_of(parsed_);
    // An edit of the library imports may change the libraries the text is read with.
    if (options_provider_ && !options_.contains(library_uses_key(parsed_.model.libraries))
        && ask_parse_options(parsed_.model)) {
        parsed_ = parse_with_options();
        update.result = parsed_;
        ahead.reset();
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
        if (shown_ == from) {
            shown_ = to;
        }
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
    ahead_ = std::move(ahead); // before the listener, which may change the text again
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

namespace {

    /// Which of `groups`, those that something is in, are lanes in `geometry`, sorted: what shares
    /// a layer or a place in the text's order is in the same ones.
    std::vector<std::string_view> lanes_among(
        const Geometry& geometry, const std::vector<std::string>& groups)
    {
        std::vector<std::string_view> lanes;
        std::ranges::copy_if(groups, std::back_inserter(lanes),
            [&](const std::string& group) { return geometry.lanes.contains(group); });
        std::ranges::sort(lanes);
        return lanes;
    }

} // namespace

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
    const auto self = std::ranges::find(graph.nodes, id, &LayoutNode::id);
    if (self == graph.nodes.end() || self->grouping != Grouping::None || lanes.contains(id)) {
        return std::nullopt;
    }
    const auto in = lanes_among(last, self->in);
    // The way the box's own level flows: a container's `layout of`, else the view's.
    DropLayer layer { FlowDirections(graph, view.view.hints).around(id), { }, false };
    for (const auto& n : graph.nodes) {
        // Group and connector nodes are not the model's elements.
        if (n.id != id && n.grouping == Grouping::None && !lanes.contains(n.id)
            && n.parent == self->parent && model_.elements.contains(n.id)
            && lanes_among(last, n.in) == in) {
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
        // Radial and force layouts have no layers (layer_of); only the layered one has ends to
        // pin a box first or last at.
        const std::string& algorithm = view->view.layout.algorithm;
        std::optional<DropLayer> layer;
        if (!is_flowless_layout(algorithm)) {
            layer = layer_of(graph, *view, **last, id);
            if (layer) {
                layer->ends = runs_layered(algorithm);
            }
        }
        drop_layer_ = DropLayerCache { std::string(view_id), id, std::move(layer),
            drop_candidates(graph, visible, id, view->ports) };
    }
    return hint_for_drop(**last, id, dropped, drop_layer_->candidates, false, drop_layer_->layer);
}

Result<std::string> Session::export_svg(std::string_view view_id)
{
    // An export does not change which view is on the canvas.
    const std::string shown = shown_;
    const bool current = shown_current_;
    auto r = render(view_id);
    if (!r) {
        return r.error();
    }
    shown_ = shown;
    shown_current_ = current;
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

namespace {

    /// Calls `visit` with every pin at a point that `op` writes.
    template <class Op, class Visit>
        requires std::same_as<std::remove_const_t<Op>, Operation>
    void for_each_pin(Op& op, const Visit& visit)
    {
        auto in = [&](auto& hint) {
            if (auto* at = std::get_if<PinAtHint>(&hint)) {
                visit(*at);
            }
        };
        if (auto* batch = std::get_if<op::Batch>(&op)) {
            for (Op& step : batch->operations) {
                for_each_pin(step, visit);
            }
        } else if (auto* added = std::get_if<op::AddHint>(&op)) {
            in(added->hint);
        } else if (auto* replaced = std::get_if<op::ReplaceHint>(&op)) {
            in(replaced->hint);
        }
    }

    /// Looks for the pin that draws an element at a point although the pin moves its container too:
    /// one that makes a turned container larger also moves the middle it turns about.
    class PinSearch {
    public:
        /// The pin to try after `pin`, which drew the element `off` short of the point.
        Point next(Point pin, Point off)
        {
            // Broyden's method: what the last step did says how far a step goes.
            const Point step { pin.x - pin_.x, pin.y - pin_.y };
            const Point went { off_.x - off.x, off_.y - off.y };
            const Point expected = far(went);
            const Point back { step.x * xx_ + step.y * yx_, step.x * xy_ + step.y * yy_ };
            const double scale = back.x * went.x + back.y * went.y;
            if (tried_ && std::abs(scale) > 0.05 * (step.x * step.x + step.y * step.y)) {
                const Point missed { (step.x - expected.x) / scale, (step.y - expected.y) / scale };
                xx_ += missed.x * back.x;
                xy_ += missed.x * back.y;
                yx_ += missed.y * back.x;
                yy_ += missed.y * back.y;
            }
            tried_ = true;
            pin_ = pin;
            off_ = off;
            const Point by = far(off);
            return { pin.x + by.x, pin.y + by.y };
        }

    private:
        /// How far to move the pin for the element to go `by`.
        [[nodiscard]] Point far(Point by) const
        {
            return { xx_ * by.x + xy_ * by.y, yx_ * by.x + yy_ * by.y };
        }

        double xx_ = 1, xy_ = 0, yx_ = 0, yy_ = 1;
        Point pin_, off_;
        bool tried_ = false;
    };

    /// Tells the containers whose corner the layout decides: `view` does not pin one or a box round
    /// it in `geometry`, the view's last layout, or turns one.
    class LooseBoxes {
    public:
        /// Notes what the view pins. The view and the geometry must outlive this.
        LooseBoxes(const View& view, const Geometry& geometry)
            : geometry_(geometry)
        {
            for (const LayoutHint& h : view.hints) {
                if (const auto* at = std::get_if<PinAtHint>(&h)) {
                    pinned_.insert(at->element);
                }
            }
        }

        /// Whether the layout decides where the container's corner is.
        [[nodiscard]] bool contains(std::string_view container) const
        {
            // No more steps than elements: parents read from JSON may form a cycle.
            for (std::size_t steps = 0; steps <= geometry_.pin_frames.size(); ++steps) {
                if (!pinned_.contains(container) || geometry_.rotations.contains(container)) {
                    return true;
                }
                const auto up = geometry_.pin_frames.find(container);
                if (up == geometry_.pin_frames.end()) {
                    return false;
                }
                container = up->second;
            }
            return true;
        }

    private:
        const Geometry& geometry_;
        std::unordered_set<std::string_view> pinned_; ///< into the view's hints
    };

    /// Sets the bends `op`, a move by `offset` of what `was` draws, writes in `view`: where they go
    /// with their boxes once the view is laid out as `now`, whose containers may be larger and turn
    /// about other middles.
    void move_bends(Operation& op, const Model& model, const View& view, const Geometry& was,
        const Geometry& now, Point offset)
    {
        detail::BoxesRound boxes(model, was);
        auto rebend = [&](Operation& step) {
            auto* replaced = std::get_if<op::ReplaceHint>(&step);
            auto* route = replaced ? std::get_if<RouteHint>(&replaced->hint) : nullptr;
            // Each rewrites a hint of the view, all before any that is removed.
            const auto* written = route && replaced->index < view.hints.size()
                ? std::get_if<RouteHint>(&view.hints[replaced->index])
                : nullptr;
            const Relationship* r = written && written->points.size() == route->points.size()
                ? model.relationships.find(route->relationship)
                : nullptr;
            const std::string* round = r ? boxes.of(*r) : nullptr;
            const Box* box = round ? was.nodes.find(*round) : nullptr;
            if (!box) {
                return;
            }
            const Point at = box->center();
            const Point from = before_turns(was, round, at);
            const Point to = before_turns(now, round, { at.x + offset.x, at.y + offset.y });
            for (std::size_t i = 0; i < route->points.size(); ++i) {
                const Point& p = written->points[i];
                route->points[i] = { js_round(p.x + to.x - from.x), js_round(p.y + to.y - from.y) };
            }
        };
        if (auto* batch = std::get_if<op::Batch>(&op)) {
            std::ranges::for_each(batch->operations, rebend);
        } else {
            rebend(op);
        }
    }

    /// Whether `op` writes a pin that is measured from a loose box.
    bool in_loose_box(const View& view, const Geometry& geometry, const Operation& op)
    {
        const LooseBoxes boxes(view, geometry);
        bool loose = false;
        for_each_pin(op, [&](const PinAtHint& pin) {
            const auto frame = geometry.pin_frames.find(pin.element);
            loose = loose || (frame != geometry.pin_frames.end() && boxes.contains(frame->second));
        });
        return loose;
    }

} // namespace

std::optional<Session::LaidOut> Session::land(Operation& op, const Model& model,
    std::string_view view_id, const std::map<ElementId, Box, std::less<>>& wanted)
{
    // How far off a box may be drawn: a pin has whole numbers.
    constexpr double kNear = 0.5;
    struct Try {
        Operation op;
        std::optional<LaidOut> laid_out;
        double miss = 0;
    };
    std::optional<Try> best;
    std::map<ElementId, PinSearch, std::less<>> searches;
    Operation next = op;
    for (int round = 0, rounds = 1; round < rounds; ++round) {
        const auto after = apply_operation(model, next);
        const View* view = after ? after->views.find(view_id) : nullptr;
        if (!view) {
            break;
        }
        // A fixed layout is cheap and follows a pin step by step. The others lay out the whole
        // view, and may answer a pin with another arrangement.
        const bool fixed = view->layout.algorithm == "fixed";
        rounds = fixed ? 6 : 4;
        auto drawn = lay_out(*after, view_id, LayOutOptions { .lines = !fixed });
        if (!drawn) {
            break;
        }
        Try now { next, std::nullopt, 0 };
        bool again = false;
        for_each_pin(next, [&](PinAtHint& pin) {
            const auto to = wanted.find(pin.element);
            if (to == wanted.end()) {
                return;
            }
            const Point at = pin_point(drawn->geometry, pin.element, to->second);
            const Point off { at.x - pin.x, at.y - pin.y };
            const double miss = std::max(std::abs(off.x), std::abs(off.y));
            if (miss <= kNear) {
                return;
            }
            now.miss = std::isfinite(miss) ? std::max(now.miss, miss)
                                           : std::numeric_limits<double>::infinity();
            const Point tried = searches[pin.element].next({ pin.x, pin.y }, off);
            const double x = js_round(tried.x), y = js_round(tried.y);
            if (!std::isfinite(x) || !std::isfinite(y)) {
                return;
            }
            again = again || x != pin.x || y != pin.y;
            pin.x = x;
            pin.y = y;
        });
        const bool nearer = !best || now.miss < best->miss;
        if (nearer) {
            now.laid_out = std::move(*drawn);
            best = std::move(now);
        }
        if (!again || (!nearer && !fixed)) {
            break;
        }
    }
    if (!best) {
        return std::nullopt;
    }
    op = std::move(best->op);
    return std::move(best->laid_out);
}

Result<dsl::SourceUpdate> Session::apply_landed(
    const Operation& op, std::string_view view_id, std::optional<LaidOut> laid_out)
{
    auto prepared = prepare(op);
    if (!prepared) {
        return prepared.error();
    }
    auto& [written, update] = *prepared;
    // The text reads back as the model that was laid out, unless the edit does more to it.
    std::optional<Ahead> ahead;
    if (laid_out && laid_out->lines && parsed_.model.views.contains(view_id) && update.minimal
        && update.renamed_lines.empty()) {
        ahead = Ahead { std::string(view_id), std::move(*laid_out) };
    }
    return adopt(written, std::move(update), std::move(ahead), view_id);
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
        // As a move of it alone: a container takes along what it holds.
        if (const Box* box = (*last)->nodes.find(id);
            box && !(*last)->row_tables.contains(id) && !is_port(id)) {
            return move(view_id, { id }, Point { dropped.x - box->x, dropped.y - box->y });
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
    const ViewEdit view_edit(model_, view_id, kind_bases(art_.kinds));
    Result<Operation> op
        = lifeline ? view_edit.order(std::move(**hint)) : view_edit.place(id, std::move(**hint));
    if (!op) {
        return op.error();
    }
    // An `order` the text already says (one the layout did not follow) changes nothing.
    if (const auto* batch = std::get_if<op::Batch>(&*op); batch && batch->operations.empty()) {
        return std::optional<dsl::SourceUpdate> { };
    }
    std::optional<LaidOut> laid_out;
    if (const View* view = model_.views.find(view_id);
        view && drawn != last_.end() && in_loose_box(*view, drawn->second, *op)) {
        laid_out = land(*op, model_, view_id, { { id, dropped } });
    }
    auto update = apply_landed(*op, view_id, std::move(laid_out));
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

namespace {

    /// A change made of steps, each worked out on, and written to, the text the steps before it
    /// give: the ids a step names are those reading that text derives (a line removed or named
    /// renumbers its parallels). The session then takes the last text as one change.
    class StepWriter {
    public:
        /// `source` and its parse outlive the writer.
        StepWriter(const std::string& source, const dsl::ParseResult& parsed)
            : source_(source)
            , parsed_(parsed)
        {
        }
        StepWriter(const std::string&, dsl::ParseResult&&) = delete;

        /// The text as the steps so far leave it, read back.
        [[nodiscard]] const dsl::ParseResult& now() const
        {
            return last_ ? last_->result : parsed_;
        }
        /// The text that the steps so far give.
        [[nodiscard]] const std::string& text() const { return last_ ? last_->source : source_; }
        /// Whether no step was taken.
        [[nodiscard]] bool empty() const { return steps_.empty(); }
        /// Line `id` of the first text by its id now, when the steps so far only named lines.
        [[nodiscard]] RelationshipId follow(RelationshipId id) const
        {
            return follow_line_renames(std::move(id), renamed_);
        }

        /// Line `id`, as the last step's operation leaves it, by its id now: a step can name a line
        /// for a route (SourceUpdate::renamed_lines).
        [[nodiscard]] RelationshipId after_last(RelationshipId id) const
        {
            return follow_line_renames(std::move(id), last_named_);
        }

        /// Writes `op`; why it cannot be, when it cannot.
        [[nodiscard]] std::optional<Error> step(Operation op)
        {
            auto update = last_ ? dsl::update_source(last_->source, op, &last_->result)
                                : dsl::update_source(source_, op, &parsed_);
            if (!update) {
                return update.error();
            }
            if (const auto* naming = std::get_if<op::RenameRelationships>(&op)) {
                follow_on(naming->renames);
            }
            follow_on(update->renamed_lines);
            last_named_ = update->renamed_lines;
            minimal_ = minimal_ && update->minimal;
            last_ = std::move(*update);
            steps_.push_back(std::move(op));
            return std::nullopt;
        }

        /// Gives line `id`, by its id after the steps so far, a name to refer to it by when it has
        /// none: the one print would write for a route that needs it, for the line with the ends
        /// of `as` when it is about to have others. The name it has then.
        [[nodiscard]] Result<RelationshipId> name_line(
            const RelationshipId& id, const Relationship* as = nullptr)
        {
            const Model& model = now().model;
            const Relationship* line = model.relationships.find(id);
            if (!line) {
                return Error { "Relationship \"" + id + "\" not found" };
            }
            if (line->imported_from) {
                return Error { dsl::open_imported_file(
                    "A line ends only on a line of its own file, and \"" + line->label.value_or(id)
                        + "\" is declared",
                    now().options.file, *line->imported_from) };
            }
            if (dsl::is_identifier(id)) {
                return id;
            }
            dsl::LineNamer namer(model, dsl::names_on_error_lines(text(), now()));
            std::string name = namer.routed(as ? *as : *line);
            if (auto failed = step(namer.rederive_ids({ { id, name } }))) {
                return *failed;
            }
            return name;
        }

        /// The steps as one operation, and what they make of the first text. There is one at least.
        [[nodiscard]] std::pair<Operation, dsl::SourceUpdate> finish() &&
        {
            assert(last_);
            if (steps_.size() > 1) {
                last_->edits = dsl::diff_edit(source_, last_->source);
            }
            last_->renamed_lines = std::move(renamed_);
            last_->minimal = minimal_;
            return { op::Batch { std::move(steps_) }, std::move(*last_) };
        }

    private:
        /// `renames`, from ids of the text now, as renames from ids of the first text.
        void follow_on(const std::vector<op::RenameRelationships::Rename>& renames)
        {
            std::vector<op::RenameRelationships::Rename> added;
            for (const auto& r : renames) {
                auto before
                    = std::ranges::find(renamed_, r.from, &op::RenameRelationships::Rename::to);
                added.push_back({ before == renamed_.end() ? r.from : before->from, r.to });
            }
            std::erase_if(renamed_, [&](const auto& r) {
                return std::ranges::find(added, r.from, &op::RenameRelationships::Rename::from)
                    != added.end();
            });
            renamed_.insert(renamed_.end(), added.begin(), added.end());
        }

        const std::string& source_;
        const dsl::ParseResult& parsed_;
        std::vector<Operation> steps_;
        std::optional<dsl::SourceUpdate> last_;
        std::vector<op::RenameRelationships::Rename> renamed_; // from the first text's ids
        std::vector<op::RenameRelationships::Rename> last_named_; // by the last step, from its own
        bool minimal_ = true;
    };

    /// `end` as the text says it: the line for a part of one that only a view's notation draws
    /// (written_line). Nothing for what only the drawing has.
    std::optional<Endpoint> written_end(const Model& model, const Endpoint& end)
    {
        const std::string& id = end.relationship ? *end.relationship : end.element;
        if (!drawn_only(id)) {
            return end;
        }
        auto line = written_line(model, id);
        return line ? std::optional(Endpoint { { }, std::move(*line) }) : std::nullopt;
    }

    /// The error for an end on a line whose name finds an element first.
    Error line_name_taken(const RelationshipId& line, const ElementId& element)
    {
        return { "A line cannot end on the line \"" + line
            + "\" here: that name finds the element \"" + element
            + "\" first; give one of them another name" };
    }

    /// The error for a line that would begin and end on one line.
    Error one_line_at_both_ends()
    {
        return { "The two ends of a line cannot be on the same line" };
    }

} // namespace

std::optional<RelationshipId> written_line(const Model& model, std::string_view id)
{
    if (!drawn_only(id)) {
        return std::nullopt;
    }
    id.remove_prefix(1);
    for (const std::string_view half : { ":source", ":target" }) {
        if (id.ends_with(half)) {
            id.remove_suffix(half.size());
            break;
        }
    }
    return model.relationships.contains(id) ? std::optional<RelationshipId>(id) : std::nullopt;
}

Result<dsl::SourceUpdate> Session::connect(
    const Endpoint& source, const Endpoint& target, const std::optional<std::string>& label)
{
    StepWriter steps(source_, parsed_);
    std::optional<Endpoint> ends[] { written_end(model_, source), written_end(model_, target) };
    for (auto& end : ends) {
        if (!end) {
            return Error { "The view's notation draws this, and the text has nothing there for a "
                           "line to end on" };
        }
    }
    if (ends[0]->relationship && ends[0]->relationship == ends[1]->relationship) {
        return one_line_at_both_ends();
    }
    for (auto& end : ends) {
        if (end->relationship) {
            auto name = steps.name_line(steps.follow(*end->relationship));
            if (!name) {
                return name.error();
            }
            // The new line is written at the top level.
            if (auto element = detail::named_instead(steps.now().model, { }, *name)) {
                return line_name_taken(*name, *element);
            }
            end->relationship = std::move(*name);
        }
    }
    if (auto failed = steps.step(connect_operation(steps.now().model, *ends[0], *ends[1], label,
            art_.line_connections, kind_bases(art_.kinds)))) {
        return *failed;
    }
    auto [all, update] = std::move(steps).finish();
    return adopt(all, std::move(update));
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
        return selected;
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
    const KindTable kinds(model_.kinds, kind_bases(art_.kinds));
    std::vector<ElementId> out;
    for (const Element& e : render.view.elements) {
        if (!kinds.can_contain(e.kind)) {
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
    return dd::takes_body_fill(drawn, holds, model_.kinds, art_.kinds);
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
    const NameSet others = dsl::names_on_error_lines(source_, parsed_);
    // A library kind's element is named after the kind's label, or not at all when it hides it.
    std::optional<std::string> named = name;
    if (!named && art_.kinds && kind.find(':') != std::string::npos) {
        if (auto art = art_.kinds(kind)) {
            named = new_element_name(model_.fresh_element_id(kind_name(kind), parent, others),
                art->label, art->hide_name);
        }
    }
    Created c = create_operation(model_, kind, parent, named, shape, others);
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
    const NameSet others = dsl::names_on_error_lines(source_, parsed_);
    const std::string name = new_element_name(model_.fresh_element_id("interface", parent, others),
        named ? std::string_view(named->label) : std::string_view("Interface"),
        named && named->hide_name);
    Created c = create_operation(model_, *alias + ":interface", parent, name, std::nullopt, others);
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
        std::string provides = *alias + ":provides", requires_ = *alias + ":requires";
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
                } else if (const auto* end = std::get_if<PinEndHint>(&hint)) {
                    if (names(end->elements)) {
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
    // The components whose lines move, whose written names follow them.
    std::set<ElementId, std::less<>> moving;
    {
        library::LineRows rows = detail::line_rows(model_, parsed_.options);
        for (const Relationship& r : model_.relationships) {
            if (!r.target.relationship && r.target.element == dropped) {
                if (const auto row = rows.of(r)) {
                    moving.insert(row->element->id);
                }
            }
        }
    }
    StepWriter steps(source_, parsed_);
    // Bounded by the lines there are: each step moves or removes one.
    for (std::size_t left = parsed_.model.relationships.size(); left > 0; --left) {
        const dsl::ParseResult& parsed = steps.now();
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
        if (auto failed = steps.step(std::move(*op))) {
            return *failed;
        }
    }
    if (steps.empty()) {
        return Error { "No line provides or requires \"" + dropped
            + "\", so it has nothing to join" };
    }
    {
        const Model& model = steps.now().model;
        const Element* was = model.elements.find(dropped);
        const Element* now = model.elements.find(onto);
        if (was && now) {
            for (Element& e : detail::with_names_followed(
                     model, parsed_.options, { { onto, was->name, now->name } }, &moving)) {
                if (auto failed = steps.step(op::UpdateElement { std::move(e) })) {
                    return *failed;
                }
            }
        }
    }
    if (stands_alone(steps.now().model, dropped, view_id)) {
        if (auto removed = delete_operation(steps.now().model, Selection { { dropped }, { } })) {
            if (auto failed = steps.step(std::move(*removed))) {
                return *failed;
            }
        }
    }
    auto [all, update] = std::move(steps).finish();
    return adopt(all, std::move(update));
}

Result<std::optional<dsl::SourceUpdate>> Session::apply_change(
    const Result<std::optional<Operation>>& change)
{
    if (!change) {
        return change.error();
    }
    if (!*change) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto update = apply(**change);
    if (!update) {
        return update.error();
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

Result<std::optional<dsl::SourceUpdate>> Session::move_decoration(
    std::string_view view_id, std::size_t index, Point at)
{
    return apply_change(ViewEdit(model_, view_id).move_decoration(index, at));
}

Result<std::optional<dsl::SourceUpdate>> Session::resize_decoration(
    std::string_view view_id, std::size_t index, const Box& box)
{
    return apply_change(ViewEdit(model_, view_id).resize_decoration(index, box));
}

Result<std::optional<dsl::SourceUpdate>> Session::fit_decoration(
    std::string_view view_id, std::size_t index)
{
    return apply_change(ViewEdit(model_, view_id).fit_decoration(index));
}

Result<std::optional<dsl::SourceUpdate>> Session::attach_decoration(
    std::string_view view_id, std::size_t index, const ElementId& element, Placement side)
{
    return apply_change(ViewEdit(model_, view_id).attach_decoration(index, element, side));
}

namespace {

    /// The names that a decoration of the view is not to be given on its own: an arrow with an
    /// error has them.
    std::vector<std::string> names_in_errors(
        const dsl::ParseResult& parsed, std::string_view view_id)
    {
        const auto view = parsed.source_map.views.find(view_id);
        return view == parsed.source_map.views.end() ? std::vector<std::string> { }
                                                     : view->second.names_in_errors;
    }

} // namespace

Result<dsl::SourceUpdate> Session::draw_arrow(
    std::string_view view_id, const ArrowTarget& from, const ArrowTarget& to)
{
    auto op = ViewEdit(model_, view_id).draw_arrow(from, to, names_in_errors(parsed_, view_id));
    if (!op) {
        return op.error();
    }
    return apply(*op);
}

Result<std::optional<dsl::SourceUpdate>> Session::reconnect_arrow(
    std::string_view view_id, std::size_t index, End end, const ArrowTarget& onto)
{
    auto op = ViewEdit(model_, view_id)
                  .reconnect_arrow(index, end, onto, names_in_errors(parsed_, view_id));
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
    auto op = ViewEdit(model_, view_id, kind_bases(art_.kinds)).move(**last, moved, offset);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    std::optional<LaidOut> laid_out;
    if (const View* view = model_.views.find(view_id); view && in_loose_box(*view, **last, **op)) {
        std::map<ElementId, Box, std::less<>> wanted;
        for (const auto& id : moved) {
            if (const Box* box = (*last)->nodes.find(id)) {
                wanted.insert_or_assign(
                    id, Box { box->x + offset.x, box->y + offset.y, box->width, box->height });
            }
        }
        laid_out = land(**op, model_, view_id, wanted);
        // Only a fixed view has bends, and lays out without lines here.
        if (laid_out && !laid_out->lines && !(*last)->rotations.empty()) {
            move_bends(**op, model_, *view, **last, laid_out->geometry, offset);
        }
    }
    auto update = apply_landed(**op, view_id, std::move(laid_out));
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

    /// The view, or an error when there is none or its layout is not `fixed`. `what` begins the
    /// message.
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
        return apply_size(view_id, **op);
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
    auto last = last_geometry(view_id);
    if (!last) {
        return last.error();
    }
    auto op = ViewEdit(model_, view_id, kind_bases(art_.kinds)).resize(**last, id, box);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    // A turn moves what is written only when it is the box's own or one round it, which is loose.
    if ((*last)->rotations.contains(id) || in_loose_box(**view, **last, **op)) {
        // Without a layout to land in, the bends stay as they are written.
        const auto landed = land(**op, model_, view_id, { { id, box } });
        // Before the steps that add and remove hints, which change the hints' indices.
        if (auto* batch = std::get_if<op::Batch>(&**op); landed && batch) {
            auto bends = detail::keep_bends(model_, **view, **last, landed->geometry, id);
            batch->operations.insert(batch->operations.begin(),
                std::make_move_iterator(bends.begin()), std::make_move_iterator(bends.end()));
        }
    }
    return apply_size(view_id, **op);
}

Result<std::optional<dsl::SourceUpdate>> Session::apply_size(
    std::string_view view_id, const Operation& requested)
{
    auto prepared = prepare(requested);
    if (!prepared) {
        return prepared.error();
    }
    auto& [op, update] = *prepared;
    auto ahead = settle_hints(op, update, std::nullopt, std::string(view_id));
    const View* before = model_.views.find(view_id);
    const View* after = update.result.model.views.find(view_id);
    if (before && after && before->hints == after->hints) {
        return std::optional<dsl::SourceUpdate> { };
    }
    return std::optional<dsl::SourceUpdate> { adopt_checked(
        op, std::move(update), std::move(ahead)) };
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
    auto op = ViewEdit(model_, view_id).fit(written);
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
    // Drawn inside a turned container, the line's bends are written as they are before the turn.
    std::vector<Point> written = points;
    if (const Relationship* r = model_.relationships.find(relationship); r && !points.empty()) {
        auto last = last_geometry(view_id);
        if (!last) {
            return last.error();
        }
        if (!(*last)->rotations.empty()) {
            const ElementId* round = detail::BoxesRound(model_, **last).of(*r);
            for (Point& p : written) {
                p = before_turns(**last, round, p);
            }
        }
    }
    return write_line_hint(
        view_id, relationship, [&](const ViewEdit& edit, const RelationshipId& line) {
            return edit.route(line, written);
        });
}

Result<std::optional<dsl::SourceUpdate>> Session::fix_end(std::string_view view_id,
    const RelationshipId& relationship, End end, const std::optional<Point>& at)
{
    if (drawn_only(relationship)) {
        return std::optional<dsl::SourceUpdate> { }; // a half of a line drawn as a node
    }
    auto view = fixed_view(model_, view_id, "Fixing a line's end");
    if (!view) {
        return view.error();
    }
    // An end the layout places (layout_places) can still be let go, so a leftover `from` or `to`
    // can go.
    if (const Relationship* r = model_.relationships.find(relationship); r && at) {
        auto drawn = last_geometry(view_id);
        if (!drawn) {
            return drawn.error();
        }
        auto resolved = resolve_view(model_, view_id, kind_bases(art_.kinds));
        if (!resolved) {
            return resolved.error();
        }
        if (layout_places(*resolved, **drawn, *r, end)) {
            return std::optional<dsl::SourceUpdate> { };
        }
    }
    // A line that ends on a line has no end to fix (layout_places), so none takes a name here.
    return write_line_hint(
        view_id, relationship, [&](const ViewEdit& edit, const RelationshipId& line) {
            return edit.fix_end(line, end, at);
        });
}

Result<std::optional<dsl::SourceUpdate>> Session::set_connector(std::string_view view_id,
    const RelationshipId& relationship, const std::optional<std::string>& label)
{
    return write_line_hint(
        view_id, relationship, [&](const ViewEdit& edit, const RelationshipId& line) {
            return edit.connector(line, label);
        });
}

Result<std::optional<dsl::SourceUpdate>> Session::write_line_hint(std::string_view view_id,
    const RelationshipId& id,
    const std::function<Result<std::optional<Operation>>(const ViewEdit&, const RelationshipId&)>&
        edit)
{
    auto op = edit(ViewEdit(model_, view_id), id);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<dsl::SourceUpdate> { };
    }
    const View* view = model_.views.find(view_id);
    const Relationship* line = model_.relationships.find(id);
    const auto misread = view && line && !dsl::is_identifier(id)
        ? detail::misread_end(model_, *view, *line)
        : std::nullopt;
    if (!misread) {
        auto update = apply(**op);
        if (!update) {
            return update.error();
        }
        return std::optional<dsl::SourceUpdate> { std::move(*update) };
    }
    if (line->imported_from) {
        const std::string why = "This line needs a name to be routed or connected in view \""
            + std::string(view_id) + "\", where \"" + misread->line
            + "\", which it ends on, is the element \"" + misread->element
            + "\"; the line is declared";
        return Error { dsl::open_imported_file(why, parsed_.options.file, *line->imported_from) };
    }
    // A view with a scope is one the text has, so none is to be written out first (prepare).
    assert(parsed_.model.views.contains(view_id));
    StepWriter steps(source_, parsed_);
    auto name = steps.name_line(id);
    if (!name) {
        return name.error();
    }
    op = edit(ViewEdit(steps.now().model, view_id), *name);
    if (!op) {
        return op.error();
    }
    if (*op) {
        if (auto failed = steps.step(std::move(**op))) {
            return *failed;
        }
    }
    auto [all, update] = std::move(steps).finish();
    return std::optional<dsl::SourceUpdate> { adopt(all, std::move(update)) };
}

Result<std::optional<Session::Reconnected>> Session::reconnect(
    const RelationshipId& id, End end, const Endpoint& to)
{
    std::optional<Endpoint> onto = written_end(model_, to);
    if (drawn_only(id) || !onto || onto->relationship == id) {
        return std::optional<Reconnected> { };
    }
    StepWriter steps(source_, parsed_);
    RelationshipId line = id;
    if (onto->relationship) {
        if (const Relationship* moved = model_.relationships.find(id); moved
            && (end == End::Source ? moved->target : moved->source).relationship
                == onto->relationship) {
            return one_line_at_both_ends();
        }
        auto name = steps.name_line(*onto->relationship);
        if (!name) {
            return name.error();
        }
        onto->relationship = std::move(*name);
        line = steps.follow(id);
        const dsl::ParseResult& now = steps.now();
        if (auto at = now.source_map.relationships.find(line);
            at != now.source_map.relationships.end()) {
            if (auto element = detail::named_instead(
                    now.model, join(at->second.scope, "."), *onto->relationship)) {
                return line_name_taken(*onto->relationship, *element);
            }
        }
        // A view that names the moved line by its ends, and would misread them once it is moved:
        // the line takes a name too, and the view goes by that.
        if (const Relationship* before = now.model.relationships.find(line);
            before && !dsl::is_identifier(line)) {
            Relationship moved = *before;
            (end == End::Source ? moved.source : moved.target) = *onto;
            if (std::ranges::any_of(now.model.views, [&](const View& view) {
                    return std::ranges::any_of(view.hints, [&](const LayoutHint& hint) {
                        const RelationshipId* of = hint_line(hint);
                        return of && *of == line;
                    }) && detail::misread_end(now.model, view, moved);
                })) {
                auto own = steps.name_line(line, &moved);
                if (!own) {
                    return own.error();
                }
                line = std::move(*own);
            }
        }
    }
    auto op = IdRename(steps.now()).reconnect(line, end, *onto);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<Reconnected> { };
    }
    RelationshipId after = line;
    {
        const auto& renames = std::get<op::ReconnectRelationship>(**op).renames;
        if (auto renamed = renames.find(line); renamed != renames.end()) {
            after = renamed->second;
        }
    }
    // The routes that fix the end let it go first, while they still name the line as it was.
    op::Batch batch;
    const Model& model = steps.now().model;
    for (const auto& view : model.views) {
        if (std::ranges::none_of(view.hints, [&](const LayoutHint& hint) {
                const auto* route = std::get_if<RouteHint>(&hint);
                return route && route->relationship == line
                    && (end == End::Source ? route->exit : route->entry);
            })) {
            continue;
        }
        auto free = ViewEdit(model, view.id).fix_end(line, end, std::nullopt);
        if (!free) {
            return free.error();
        }
        if (*free) {
            batch.operations.push_back(std::move(**free));
        }
    }
    if (!batch.operations.empty()) {
        batch.operations.push_back(std::move(**op));
        *op = Operation { std::move(batch) };
    }
    if (auto failed = steps.step(std::move(**op))) {
        return *failed;
    }
    after = steps.after_last(std::move(after));
    auto [all, update] = std::move(steps).finish();
    return std::optional<Reconnected> { Reconnected {
        std::move(after), adopt(all, std::move(update)) } };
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
    const std::unordered_map<std::string_view, std::string_view> now_named(
        nodes.begin(), nodes.end());
    auto renamed_id = [&](const std::string& old) {
        const auto it = now_named.find(old);
        return it == now_named.end() ? old : std::string(it->second);
    };
    auto rename_in = [&](auto& boxes) {
        std::remove_reference_t<decltype(boxes)> now;
        for (const auto& [inner, outer] : boxes) {
            now.emplace(renamed_id(inner), renamed_id(outer));
        }
        boxes = std::move(now);
    };
    for (auto& [view, geometry] : last_) {
        geometry.nodes.rename_all(nodes);
        geometry.rotations.rename_all(nodes);
        geometry.attachments.rename_all(nodes);
        rename_in(geometry.row_tables);
        rename_in(geometry.pin_frames);
    }
    follow_in_layouts(relationships, groups);
}

void Session::follow_in_layouts(const std::map<RelationshipId, RelationshipId>& relationships,
    const std::map<GroupId, GroupId>& groups)
{
    if (relationships.empty() && groups.empty()) {
        return;
    }
    std::vector<std::pair<std::string, std::string>> nodes;
    for (const auto& [from, now] : groups) {
        nodes.emplace_back(group_node_id(from), group_node_id(now));
    }
    const std::vector<std::pair<std::string, std::string>> edges(
        relationships.begin(), relationships.end());
    for (auto& [view, geometry] : last_) {
        // At once: groups may renumber in a chain (`z/G` becomes `z/G#2` as `a/G` becomes `z/G`).
        geometry.nodes.rename_all(nodes);
        geometry.edges.rename_all(edges);
    }
}

namespace {

    /// How a view draws an element: whether it does, and the box it draws round it, its parent's
    /// if it shows that.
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
        const Element* e = model.elements.find(id);
        return { members.shown.contains(id),
            e && e->parent && members.shown.contains(*e->parent) ? e->parent : std::nullopt };
    }

} // namespace

Result<Operation> Session::reparented_pin(const Model& moved, std::string_view view_id,
    const ElementId& id, const ElementId& to, const Box& dropped)
{
    auto last = last_geometry(view_id);
    if (!last) {
        return last.error();
    }
    // The box it is drawn in now, which the last layout has unless the view does not draw it.
    const Element* element = moved.elements.find(to);
    const ElementId* frame = element && element->parent && (*last)->nodes.contains(*element->parent)
        ? &*element->parent
        : nullptr;
    const Point at = pin_point_in(**last, frame, dropped);
    auto place
        = ViewEdit(moved, view_id, kind_bases(art_.kinds))
              .place(
                  to, PinAtHint { to, js_round(at.x), js_round(at.y), std::nullopt, std::nullopt });
    if (!place) {
        return place.error();
    }
    // A notation may draw it in another box than its parent.
    std::optional<LaidOut> landed;
    if (const View* view = moved.views.find(view_id);
        view && (view->notation || (frame && LooseBoxes(*view, **last).contains(*frame)))) {
        landed = land(*place, moved, view_id, { { to, dropped } });
    }
    // The bend points of a line between what moves shift with it, as in ViewEdit::move.
    Point by;
    if (const Box* box = (*last)->nodes.find(id)) {
        const Point now = box->center();
        const auto was_in = (*last)->pin_frames.find(id);
        const Point from = before_turns(
            **last, was_in == (*last)->pin_frames.end() ? nullptr : &was_in->second, now);
        // A container it makes larger turns about another middle.
        const Point here = before_turns(landed ? landed->geometry : **last, frame,
            { now.x + dropped.x - box->x, now.y + dropped.y - box->y });
        by = { here.x - from.x, here.y - from.y };
    }
    const View* before = model_.views.find(view_id);
    const View* after = moved.views.find(view_id);
    if (!before || !after || (by.x == 0 && by.y == 0)) {
        return std::move(*place);
    }
    auto with_it = [&](const ElementId& e) { return e == id || model_.is_inside(e, id); };
    std::vector<Operation> steps;
    for (std::size_t i = 0; i < before->hints.size() && i < after->hints.size(); ++i) {
        const auto* route = std::get_if<RouteHint>(&before->hints[i]);
        const auto* renamed = std::get_if<RouteHint>(&after->hints[i]);
        if (!route || !renamed || route->points.empty()) {
            continue;
        }
        const Relationship* r = model_.relationships.find(route->relationship);
        if (!r || !with_it(r->source.element) || !with_it(r->target.element)) {
            continue;
        }
        RouteHint shifted = *renamed;
        for (Point& p : shifted.points) {
            p = { js_round(p.x + by.x), js_round(p.y + by.y) };
        }
        steps.emplace_back(op::ReplaceHint { before->id, i, std::move(shifted) });
    }
    for (Operation& step : std::get<op::Batch>(*place).operations) {
        steps.push_back(std::move(step));
    }
    return Operation { op::Batch { std::move(steps) } };
}

Result<std::optional<Session::Reparented>> Session::dropped_there(
    std::string_view view_id, const ElementId& id, const std::optional<Box>& dropped, bool freeform)
{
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
}

std::optional<Result<std::optional<Session::Reparented>>> Session::stays_in_place(
    std::string_view view_id, const ElementId& id, const std::optional<Box>& dropped, bool freeform)
{
    const Element* element = model_.elements.find(id);
    if (!element && !drawn_only(id)) {
        return Error { "Element \"" + id + "\" not found" };
    }
    // A box a notation draws for a line, and an adornment riding on its parent, move as drops do.
    if (!element || drawn_only(id)
        || (element->parent && anchor_of(*element, NamedLooks(model_.styles)))) {
        return dropped_there(view_id, id, dropped, freeform);
    }
    if (is_port(id)) {
        return Error { "A port stays on its element: move the element instead" };
    }
    return std::nullopt;
}

Result<std::optional<Session::Reparented>> Session::reparent(std::string_view view_id,
    const ElementId& id, const std::optional<ElementId>& parent, const std::optional<Box>& dropped,
    bool freeform)
{
    if (auto stays = stays_in_place(view_id, id, dropped, freeform)) {
        return std::move(*stays);
    }
    if (parent && is_port(*parent)) {
        return Error { "A port holds nothing: drop it on an element" };
    }
    const Element* element = model_.elements.find(id);
    if (parent && element->parent != parent) {
        if (auto problem = containment_problem(*parent, element->kind)) {
            return std::move(*problem);
        }
    }
    auto op = IdRename(parsed_).move_element(id, parent);
    if (!op) {
        return op.error();
    }
    // Already there (a notation can draw an element in another parent than the model's): a drop.
    return *op ? put_in(view_id, std::get<op::MoveElement>(**op), dropped)
               : dropped_there(view_id, id, dropped, freeform);
}

Result<std::optional<Session::Reparented>> Session::regroup(std::string_view view_id,
    const ElementId& id, const std::optional<GroupId>& group, const std::optional<Box>& dropped,
    bool freeform)
{
    if (auto stays = stays_in_place(view_id, id, dropped, freeform)) {
        return std::move(*stays);
    }
    if (placed_row(view_id, id)) {
        return Error { "A table keeps its rows: move the table instead" };
    }
    auto op = IdRename(parsed_).regroup_element(id, group);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return dropped_there(view_id, id, dropped, freeform);
    }
    const auto& move = std::get<op::MoveElement>(**op);
    const Element* element = model_.elements.find(id);
    if (move.parent && element->parent != move.parent) {
        if (auto problem = containment_problem(*move.parent, element->kind)) {
            return std::move(*problem);
        }
    }
    return put_in(view_id, move, dropped);
}

Session::TextNeighbours Session::neighbours_in_text(std::string_view view_id, const ElementId& id)
{
    const Element* element = model_.elements.find(id);
    const auto last = last_geometry(view_id);
    if (!element || element->imported_from || !last || (*last)->sequence) {
        return { };
    }
    const Geometry& geometry = **last;
    const NamedLooks looks(model_.styles);
    const KindBaseResolver bases = kind_bases(art_.kinds);
    // What each is drawn as: a row of a table, a port on a side of its element, a lane, or a box.
    // An adornment is placed by its element, whatever stands beside it in the text.
    enum class Drawn { Not, Row, Port, Lane, Box };
    auto drawn_as = [&](const Element& e) {
        if (!geometry.nodes.contains(e.id) || (e.parent && anchor_of(e, looks))) {
            return Drawn::Not;
        }
        return geometry.row_tables.contains(e.id)       ? Drawn::Row
            : geometry.lanes.contains(e.id)             ? Drawn::Lane
            : is_port_kind(model_.kinds, e.kind, bases) ? Drawn::Port
                                                        : Drawn::Box;
    };
    const Drawn as = drawn_as(*element);
    if (as == Drawn::Not) {
        return { };
    }
    const Box* owner
        = as == Drawn::Port && element->parent ? geometry.nodes.find(*element->parent) : nullptr;
    auto side_of = [&](const Element& e) {
        return nearest_side(*owner, geometry.nodes.find(e.id)->center());
    };
    const std::optional<PortSide> side = owner ? std::optional(side_of(*element)) : std::nullopt;
    const auto lanes = lanes_among(geometry, element->member_of);
    auto drawn_beside = [&](const Element* e) {
        return drawn_as(*e) == as && (!side || side_of(*e) == side)
            && lanes_among(geometry, e->member_of) == lanes;
    };
    // Those this document declares in the same body and group, and where it is among them.
    std::vector<const Element*> siblings;
    std::ptrdiff_t at = 0;
    for (const Element& e : model_.elements) {
        if (&e == element) {
            at = std::ssize(siblings);
        } else if (e.parent == element->parent && e.group == element->group && !e.imported_from) {
            siblings.push_back(&e);
        }
    }
    const auto middle = siblings.begin() + at;
    const auto before
        = std::find_if(std::make_reverse_iterator(middle), siblings.rend(), drawn_beside);
    const auto after = std::find_if(middle, siblings.end(), drawn_beside);
    return {
        before == siblings.rend() ? std::nullopt : std::optional((*before)->id),
        after == siblings.end() ? std::nullopt : std::optional((*after)->id),
    };
}

std::vector<Reorder> Session::reorders_between(
    std::string_view view_id, const ElementId& id, const TextNeighbours& neighbours)
{
    std::vector<Reorder> out;
    if (neighbours.before) {
        out.push_back(Reorder::Up);
    }
    if (neighbours.after) {
        out.push_back(Reorder::Down);
    }
    const Element* row = placed_row(view_id, id) ? model_.elements.find(id) : nullptr;
    if (row && !row->imported_from) {
        if (neighbours.before && !containment_problem(*neighbours.before, row->kind)) {
            out.push_back(Reorder::In);
        }
        if (row->parent && placed_row(view_id, *row->parent)) {
            out.push_back(Reorder::Out);
        }
    }
    return out;
}

std::vector<Reorder> Session::reorders(std::string_view view_id, const ElementId& id)
{
    return reorders_between(view_id, id, neighbours_in_text(view_id, id));
}

Result<std::optional<Session::Reparented>> Session::reorder(
    std::string_view view_id, const ElementId& id, Reorder way)
{
    const TextNeighbours beside = neighbours_in_text(view_id, id);
    const std::vector<Reorder> ways = reorders_between(view_id, id, beside);
    if (std::ranges::find(ways, way) == ways.end()) {
        return std::optional<Reparented> { };
    }
    if (way == Reorder::In) {
        return reparent(view_id, id, beside.before);
    }
    const IdRename ids(parsed_);
    const auto op = way == Reorder::Out ? ids.move_after(id, *model_.elements.find(id)->parent)
        : way == Reorder::Up            ? ids.move_in_front(id, *beside.before)
                                        : ids.move_after(id, *beside.after);
    if (!op) {
        return op.error();
    }
    if (way == Reorder::Out) {
        return put_in(view_id, *op, std::nullopt);
    }
    auto prepared = prepare(*op);
    if (!prepared) {
        return prepared.error();
    }
    auto& [written, text] = *prepared;
    if (!text.minimal) {
        return Error { "\"" + id
            + "\" cannot move there in the text as it is written: move it in the text" };
    }
    follow_in_layouts(op->relationships, op->groups);
    return std::optional<Reparented> { Reparented {
        id, adopt(written, std::move(text), std::nullopt, view_id) } };
}

Result<dsl::SourceUpdate> Session::move_view(const ViewId& id, const ViewId& past)
{
    for (const ViewId* view : { &id, &past }) {
        if (model_.views.contains(*view) && !parsed_.model.views.contains(*view)) {
            return fail(
                "View \"", *view, "\" is not written in the text, so it has no place there");
        }
    }
    auto prepared = prepare(op::MoveView { id, past });
    if (!prepared) {
        return prepared.error();
    }
    auto& [op, update] = *prepared;
    if (!update.minimal) {
        return fail("View \"", id,
            "\" cannot move there in the text as it is written: move it in the text");
    }
    return adopt(op, std::move(update));
}

Result<std::optional<dsl::SourceUpdate>> Session::set_scenario_title(
    const ElementId& id, std::string_view title)
{
    const Scenario* scenario = parsed_.model.scenarios.find(id);
    if (!scenario) {
        return fail("Scenario \"", id, "\" not found");
    }
    const std::string_view typed = trim(title);
    const std::string_view name = typed.empty() ? last_name(id) : typed;
    if (name == scenario->name) {
        return std::optional<dsl::SourceUpdate> { };
    }
    op::ReplaceScenario titled { *scenario };
    titled.scenario.name = name;
    auto prepared = prepare(std::move(titled));
    if (!prepared) {
        return prepared.error();
    }
    auto& [op, update] = *prepared;
    if (!update.minimal) {
        return fail("The title of scenario \"", id,
            "\" cannot change in the text as it is written: change it in the text");
    }
    return std::optional { adopt(op, std::move(update)) };
}

Result<dsl::SourceUpdate> Session::remove_scenario(const ElementId& id)
{
    auto prepared = prepare(op::RemoveScenario { id });
    if (!prepared) {
        return prepared.error();
    }
    auto& [op, update] = *prepared;
    if (!update.minimal) {
        return fail("Scenario \"", id,
            "\" cannot be removed from the text as it is written: remove it in the text");
    }
    return adopt(op, std::move(update));
}

namespace {

    /// `group` of `model` and the groups round it that hold nothing else, if it holds nothing: no
    /// element and no group but those.
    std::vector<GroupId> emptied_groups(const Model& model, const std::optional<GroupId>& group)
    {
        std::unordered_map<std::string_view, std::size_t> held; // elements and groups in each
        auto count = [&](const std::optional<GroupId>& in) {
            if (in) {
                ++held[*in];
            }
        };
        for (const Element& e : model.elements) {
            count(e.group);
        }
        for (const Group& g : model.groups) {
            count(g.parent);
        }
        std::vector<GroupId> out;
        const Group* at = group ? model.groups.find(*group) : nullptr;
        // One that goes is still counted in the one round it.
        while (at && held[at->id] == (out.empty() ? 0U : 1U)) {
            out.push_back(at->id);
            at = at->parent ? model.groups.find(*at->parent) : nullptr;
        }
        return out;
    }

    /// Whether the block of `group` in `text` holds more than the model says: a statement with an
    /// error. One that is never closed may, and the text patch dissolves none of those.
    bool holds_an_error(const dsl::SourceUpdate& text, const GroupId& group)
    {
        const auto source = text.result.source_map.groups.find(group);
        if (source == text.result.source_map.groups.end()) {
            return false;
        }
        const dsl::Span& body = source->second.body;
        return body.to < body.from + 2 || text.source[body.to - 1] != '}'
            || std::ranges::any_of(
                text.result.diagnostics,
                [&](const dsl::Diagnostic& d) {
                    return d.severity == dsl::Severity::Error
                        && source->second.decl.from <= d.span.from && d.span.from < body.to;
                });
    }

    /// The steps of `op`: those of a batch, or itself.
    std::vector<Operation> steps_of(Operation op)
    {
        if (auto* batch = std::get_if<op::Batch>(&op)) {
            return std::move(batch->operations);
        }
        std::vector<Operation> out;
        out.push_back(std::move(op));
        return out;
    }

} // namespace

Result<std::optional<Session::Reparented>> Session::put_in(
    std::string_view view_id, const op::MoveElement& move, const std::optional<Box>& dropped)
{
    const ElementId& id = move.id;
    const ElementId to = moved_id(id, move.parent);
    std::vector<Operation> steps { move };
    // Nothing is drawn for a group that is left empty, so nothing in a view could remove it: its
    // block goes with what it held. The text says which ids that changes.
    std::optional<GroupId> left = model_.elements.find(id)->group;
    if (left) {
        const auto now = move.groups.find(*left);
        left = now == move.groups.end() ? left : now->second;
    }
    auto moved = apply_operation(model_, move);
    if (!moved) {
        return moved.error();
    }
    if (auto emptied = emptied_groups(*moved, left); !emptied.empty()) {
        const auto written = dsl::update_source(source_, move, &parsed_);
        if (!written) {
            return written.error();
        }
        // Not one with something in it that the model does not have.
        const auto kept = std::ranges::find_if(
            emptied, [&](const GroupId& group) { return holds_an_error(*written, group); });
        emptied.erase(kept, emptied.end());
        if (!emptied.empty()) {
            auto dissolved = ungroup_operation(written->result, { { }, { }, std::move(emptied) });
            if (!dissolved) {
                return dissolved.error();
            }
            moved = apply_operation(*moved, *dissolved);
            if (!moved) {
                return moved.error();
            }
            for (Operation& step : steps_of(std::move(*dissolved))) {
                if (auto* ungroup = std::get_if<op::Ungroup>(&step)) {
                    ungroup->emptied = true;
                }
                steps.push_back(std::move(step));
            }
        }
    }
    const std::size_t about_it = steps.size();
    std::vector<Operation> removals;
    // Where it was says nothing about its new container, so the layout places it there. The fixed
    // view it was dropped in pins it where it was let go.
    const KindBaseResolver bases = kind_bases(art_.kinds);
    const bool at_a_point = dropped && std::isfinite(dropped->x) && std::isfinite(dropped->y);
    for (const View& view : moved->views) {
        const bool here = view.id == view_id;
        if (!here && to == id) {
            continue; // in another group of the same container, where its hints still hold
        }
        std::optional<Operation> place;
        if (here && at_a_point && view.layout.algorithm == "fixed") {
            auto pin = reparented_pin(*moved, view.id, id, to, *dropped);
            if (!pin) {
                return pin.error();
            }
            place = std::move(*pin);
        } else {
            auto cleared = ViewEdit(*moved, view.id).unplace(to);
            if (!cleared) {
                return cleared.error();
            }
            // Another view may draw it in the same container as before, or in neither. Asked only
            // where there is something to remove: it resolves the view twice.
            const View* before = model_.views.find(view.id);
            if (*cleared && !here && before
                && drawn_place(model_, *before, id, bases)
                    == drawn_place(*moved, view, to, bases)) {
                continue;
            }
            place = std::move(*cleared);
        }
        if (!place) {
            continue;
        }
        // One flat batch: the text patches each step in place (a nested batch would be printed).
        // Every view's removals after every rewrite, so that each sort is one run, and one parse.
        for (Operation& step : steps_of(std::move(*place))) {
            auto& to_steps = std::holds_alternative<op::RemoveHint>(step) ? removals : steps;
            to_steps.push_back(std::move(step));
        }
    }
    std::ranges::move(removals, std::back_inserter(steps));
    // The first `count` of the steps as one operation.
    auto change = [&](std::size_t count) {
        return count == 1 ? steps.front()
                          : Operation { op::Batch { { steps.begin(),
                                steps.begin() + static_cast<std::ptrdiff_t>(count) } } };
    };
    const bool placed = steps.size() > about_it;
    auto prepared = prepare(change(steps.size()));
    // As a rename does, a move the text cannot write in place is refused rather than printing the
    // whole file again: a reference the moved name would hide, for one. When only the views' hints
    // are what the text cannot patch, or cannot say at all (a pin that would not read back), the
    // move alone is written; it meets any refusal that is about the move.
    // Not in a text with an error, which may be what is in the way: the hints would stay, with the
    // old place.
    const bool beside_an_error = !prepared
        && std::ranges::any_of(parsed_.diagnostics,
            [](const dsl::Diagnostic& d) { return d.severity == dsl::Severity::Error; });
    if (placed && !beside_an_error && (!prepared || !prepared->second.minimal)) {
        prepared = prepare(change(about_it));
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
    for (std::size_t i = 1; i < about_it; ++i) {
        follow_groups(steps[i]);
    }
    auto& [written, text] = *prepared;
    auto update = adopt(written, std::move(text), std::nullopt, view_id);
    return std::optional<Reparented> { Reparented { to, std::move(update) } };
}

void Session::follow_groups(const Operation& step)
{
    std::visit(
        overloaded {
            [&](const op::GroupElements& o) { follow_in_layouts(o.relationships, o.groups); },
            [&](const op::Ungroup& o) {
                std::unordered_set<std::string> gone;
                for (const GroupId& id : o.ids) {
                    gone.insert(group_node_id(id));
                }
                for (auto& [view, geometry] : last_) { // first: another may take the id
                    geometry.nodes.erase_if(
                        [&](const auto& id, const Box&) { return gone.contains(id); });
                }
                follow_in_layouts(o.relationships, o.groups);
            },
            [&](const op::RenameGroup& o) { follow_in_layouts({ }, o.groups); },
            [](const auto&) { },
        },
        static_cast<const Operation::variant&>(step));
}

Result<dsl::SourceUpdate> Session::apply_to_groups(const Operation& op)
{
    auto prepared = prepare(op);
    if (!prepared) {
        return prepared.error();
    }
    auto& [written, update] = *prepared;
    if (!update.minimal) {
        return Error { "The text cannot be changed in place here: change the group in the text" };
    }
    if (const auto* steps = std::get_if<op::Batch>(&written)) {
        std::ranges::for_each(
            steps->operations, [&](const Operation& step) { follow_groups(step); });
    } else {
        follow_groups(written);
    }
    return adopt(written, std::move(update));
}

Result<Session::Regrouped> Session::group(
    std::string_view view_id, const Selection& selection, std::string_view name)
{
    auto change = group_operation(parsed_, selection, name);
    if (!change) {
        return change.error();
    }
    for (const ElementId& id : std::get<op::GroupElements>(change->operation).elements) {
        if (is_port(id)) {
            return Error { "A port stays on its element: select the element instead" };
        }
        if (placed_row(view_id, id)) {
            return Error { "A table keeps its rows: select the table instead" };
        }
    }
    auto update = apply_to_groups(change->operation);
    if (!update) {
        return update.error();
    }
    return Regrouped { std::move(change->id), std::move(*update) };
}

Result<dsl::SourceUpdate> Session::ungroup(const Selection& selection)
{
    const auto op = ungroup_operation(parsed_, selection);
    return op ? apply_to_groups(*op) : op.error();
}

Result<std::optional<Session::Regrouped>> Session::rename_group(
    const GroupId& id, std::string_view name)
{
    auto change = rename_group_operation(parsed_, id, name);
    if (!change) {
        return change.error();
    }
    if (!*change) {
        return std::optional<Regrouped> { };
    }
    auto update = apply_to_groups((*change)->operation);
    if (!update) {
        return update.error();
    }
    return std::optional<Regrouped> { Regrouped { std::move((*change)->id), std::move(*update) } };
}

Result<std::optional<dsl::SourceUpdate>> Session::layer(std::string_view view_id,
    LayerCommand command, const std::vector<ElementId>& ids, const std::optional<std::string>& tag)
{
    auto change = ViewEdit(model_, view_id, kind_bases(art_.kinds)).layer(command, ids, tag);
    if (!change) {
        return change.error();
    }
    if (!*change) {
        return std::optional<dsl::SourceUpdate> { };
    }
    auto prepared = prepare((*change)->operation);
    if (!prepared) {
        return prepared.error();
    }
    auto& [op, update] = *prepared;
    bool still_unmet = false;
    auto ahead = settle_hints(op, update, std::nullopt, std::string(view_id), &still_unmet);
    if (still_unmet) {
        return fail("The layout cannot put these shapes there with the view's other hints");
    }
    return std::optional<dsl::SourceUpdate> { adopt_checked(
        op, std::move(update), std::move(ahead)) };
}

std::vector<LayerChoice> Session::layer_choices(
    std::string_view view_id, const std::vector<ElementId>& ids) const
{
    return ViewEdit(model_, view_id, kind_bases(art_.kinds)).layer_choices(ids);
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
    (*renamed)->update = adopt((*renamed)->written, std::move((*renamed)->update));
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
