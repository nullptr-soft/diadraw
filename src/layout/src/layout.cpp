// The `layout` entry point: a view laid out by its engine, then the steps every layout shares.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <variant>
#include <vector>

#include "diadraw/render/svg.hpp"

#include "layout_steps.hpp"

namespace dd {

namespace {

    /// Reports in `g.ignored_hints` a container's `size` that does nothing: its children with its
    /// padding take at least as much room both ways (container_size). Its last `size` is the one
    /// reported, in the order the view writes them. A container in `exact` (pinned in a fixed view)
    /// takes its pinned box, sized by the pin or else by its `size` exactly, so its `size` is never
    /// unused there.
    void report_unused_container_sizes(Geometry& g, const LayoutGraph& graph,
        const std::vector<LayoutHint>& hints,
        const std::unordered_set<std::string_view>* exact = nullptr)
    {
        // The sized nodes that wrap children; an adornment neither makes a container nor sizes one.
        std::map<std::string_view, const LayoutNode*, std::less<>> sized;
        for (const auto& n : graph.nodes) {
            if (n.sized && !(exact && exact->contains(n.id))) {
                sized.emplace(n.id, &n);
            }
        }
        if (sized.empty()) {
            return;
        }
        std::map<std::string_view, Box, std::less<>> extent; // of each one's children
        for (const auto& n : graph.nodes) {
            const Box* b = g.nodes.find(n.id);
            if (!b || !n.parent || n.anchor || !sized.contains(*n.parent)) {
                continue;
            }
            auto [it, fresh] = extent.emplace(*n.parent, *b);
            if (!fresh) {
                const double x1 = std::max(it->second.x + it->second.width, b->x + b->width);
                const double y1 = std::max(it->second.y + it->second.height, b->y + b->height);
                it->second.x = std::min(it->second.x, b->x);
                it->second.y = std::min(it->second.y, b->y);
                it->second.width = x1 - it->second.x;
                it->second.height = y1 - it->second.y;
            }
        }
        std::map<std::string_view, const SizeHint*, std::less<>> last;
        for (const auto& h : hints) {
            if (const auto* size = std::get_if<SizeHint>(&h)) {
                last[size->element] = size;
            }
        }
        for (const auto& h : hints) {
            const auto* size = std::get_if<SizeHint>(&h);
            if (!size || last.at(size->element) != size) {
                continue;
            }
            auto kids = extent.find(size->element);
            if (kids == extent.end()) {
                continue;
            }
            const LayoutNode& node = *sized.at(size->element);
            const ContainerPadding pad = container_padding(node);
            const Size wrapped { std::max(
                                     kids->second.width + pad.left + pad.right, node.least_width),
                kids->second.height + pad.top + pad.bottom };
            constexpr double kSlack = 0.5; // a size written in whole units
            if (size->width <= wrapped.width + kSlack && size->height <= wrapped.height + kSlack) {
                g.ignored_hints.push_back(h);
            }
        }
    }

} // namespace

Result<Geometry> layout(const ResolvedView& view, const Measure& measure)
{
    Geometry g = layout_nodes(view, measure);
    place_decorations(g, view, measure);
    return g;
}

namespace {

    /// Whether a style holds a key that changes a node's size (Measure::node_in_look): only
    /// `kindText false` does, since the kind's text is drawn by default.
    bool sizes_nodes(const Style& style)
    {
        const std::string* v = style.find("kindText");
        return v && *v == "0";
    }

    /// `measure` with its `node` reading the look the view's style blocks give each element over
    /// its declared kinds' (Measure::node_in_look), or nullopt when no block and no declared kind
    /// sets a key that changes a node's size, which leaves the layout as fast as before. An
    /// element's own style reaches `node` without it.
    std::optional<Measure> with_style_blocks(const ResolvedView& view, const Measure& measure)
    {
        if (!measure.node_in_look || (std::ranges::none_of(view.styles, [](const StyleRule& r) {
                return sizes_nodes(r.style);
            }) && std::ranges::none_of(view.kinds, [](const KindDef& k) {
                return sizes_nodes(k.style);
            }))) {
            return std::nullopt;
        }
        // The rules, and each written kind's declared look, worked out once (as the renderer's
        // rules_for does). Shared, since a Measure is copied; they refer to the view's blocks and
        // kinds, which outlive the layout, and are used on one thread.
        struct Looks {
            RuleIndex rules;
            std::map<std::string, Style, std::less<>> kinds;
        };
        auto looks = std::make_shared<Looks>(
            Looks { RuleIndex(view.styles, view.kinds, measure.kind_bases), { } });
        Measure out = measure;
        out.node = [looks, &view, node = measure.node_in_look](const Element& e) {
            // The element's own kindText wins over its blocks (draws_kind_text).
            if (e.style && e.style->find("kindText")) {
                return node(e, Style { });
            }
            auto kind = looks->kinds.find(e.written_kind());
            if (kind == looks->kinds.end()) {
                kind = looks->kinds.emplace(e.written_kind(), kind_style(view.kinds, e)).first;
            }
            return node(e, rule_style(looks->rules, e, kind->second));
        };
        return out;
    }

} // namespace

Geometry layout_nodes(const ResolvedView& view, const Measure& measure_in, const Geometry* previous,
    LayeredRouting routing)
{
    const std::optional<Measure> ruled = with_style_blocks(view, measure_in);
    const Measure& measure = ruled ? *ruled : measure_in;
    const auto& algorithm = view.view.layout.algorithm;
    Geometry g;
    if (algorithm == "sequence") {
        // Participants take their `size`; they are not turned.
        Measure sized = measure;
        std::map<std::string, Size, std::less<>> sizes;
        for (const auto& h : view.view.hints) {
            if (const auto* size = std::get_if<SizeHint>(&h)) {
                sizes[size->element] = { size->width, size->height };
            }
        }
        if (!sizes.empty()) {
            sized.node = [&measure, sizes](const Element& e) {
                auto it = sizes.find(e.id);
                return it == sizes.end() ? measure.node(e) : it->second;
            };
        }
        g = sequence_layout(view, sized);
    } else if (algorithm == "fixed") {
        // Connectors have no `pin`: they go beside their ends once those are placed.
        LayoutGraph whole = to_layout_graph(view, measure);
        std::vector<LayoutNode> connectors;
        std::vector<LayoutEdge> stubs;
        if (!view.connectors.empty()) {
            // to_layout_graph appends them, so a stable partition keeps every other node in its
            // order.
            auto node_cut = std::stable_partition(whole.nodes.begin(), whole.nodes.end(),
                [](const LayoutNode& n) { return !connector_of(n.id); });
            connectors.assign(
                std::make_move_iterator(node_cut), std::make_move_iterator(whole.nodes.end()));
            whole.nodes.erase(node_cut, whole.nodes.end());
            auto edge_cut = std::stable_partition(whole.edges.begin(), whole.edges.end(),
                [](const LayoutEdge& e) { return !connector_of(e.id); });
            stubs.assign(
                std::make_move_iterator(edge_cut), std::make_move_iterator(whole.edges.end()));
            whole.edges.erase(edge_cut, whole.edges.end());
        }
        // A table is at least as large as its rows, a pinned size too, before any line is routed to
        // it. Copied only when there are tables to raise.
        std::optional<std::vector<LayoutHint>> raised;
        if (!whole.rows.empty()) {
            raised = view.view.hints;
            std::map<std::string_view, const LayoutNode*, std::less<>> tables;
            for (const auto& row : whole.rows) {
                tables.emplace(row.table, nullptr);
            }
            for (const auto& n : whole.nodes) {
                if (auto t = tables.find(n.id); t != tables.end()) {
                    t->second = &n;
                }
            }
            for (auto& h : *raised) {
                if (auto* at = std::get_if<PinAtHint>(&h)) {
                    if (auto t = tables.find(at->element); t != tables.end() && t->second) {
                        if (at->width) {
                            at->width = std::max(*at->width, t->second->width);
                        }
                        if (at->height) {
                            at->height = std::max(*at->height, t->second->height);
                        }
                    }
                }
            }
        }
        const std::vector<LayoutHint>& hints = raised ? *raised : view.view.hints;
        // A group without a `pin … at` of its own goes round its members, as in the other engines;
        // a pinned one, and a pinned container, stay where they are pinned.
        std::unordered_set<std::string_view> pinned; // hashed: O(pins + nodes)
        for (const auto& h : view.view.hints) {
            if (const auto* at = std::get_if<PinAtHint>(&h)) {
                pinned.insert(at->element);
            }
        }
        GroupOptions options;
        options.keep = &pinned;
        // Every box as placed, pinned, so the lines to groups keep their `route`, ends and labels.
        options.reroute = [&](const LayoutGraph& graph, const Geometry& placed) {
            std::vector<LayoutHint> all = hints;
            all.reserve(all.size() + placed.nodes.size());
            for (const auto& id : placed.nodes.keys()) {
                const Box& b = *placed.nodes.find(id);
                all.push_back(PinAtHint { id, b.x, b.y, b.width, b.height });
            }
            return fixed_layout(graph, all);
        };
        g = layout_around_groups(
            whole, [&](const LayoutGraph& graph) { return fixed_layout(graph, hints); }, options);
        report_unused_container_sizes(g, whole, view.view.hints, &pinned);
        LayoutFinish finish { .g = g, .graph = whole, .view = view, .measure = measure };
        finish.place_rows();
        finish.place_ports();
        finish.place_sets();
        finish.turn_lines_back();
        finish.place_fixed_connectors(connectors, stubs);
        finish.separate_parallel_lines();
        finish.route_lines_on_lines();
        finish.place_label_spots();
    } else {
        // tree, grid, radial and force have engines of their own; every other name runs layered.
        LayoutGraph graph = to_layout_graph(view, measure);
        // A turned node takes the room of its turned shape: the engine places a box that size, and
        // the node sits in its middle. A `pin … at` is where the node goes, so its slot is moved by
        // as much as it is larger.
        const auto rotations = view_rotations(graph, view.view.hints);
        std::map<std::string, Size, std::less<>> unturned;
        for (auto& n : graph.nodes) {
            auto it = rotations.find(n.id);
            if (it == rotations.end()) {
                continue;
            }
            unturned[n.id] = { n.width, n.height };
            Box slot = Box { 0, 0, n.width, n.height }.rotated(it->second);
            n.width = slot.width;
            n.height = slot.height;
        }
        std::vector<LayoutHint> hints = view.view.hints;
        for (auto& h : hints) {
            if (auto* at = std::get_if<PinAtHint>(&h); at && unturned.count(at->element)) {
                const Size& size = unturned.at(at->element);
                Box slot = Box { at->x, at->y, size.width, size.height }.rotated(
                    rotations.at(at->element));
                at->x = slot.x;
                at->y = slot.y;
            }
        }
        g = graph_layout(graph, hints, previous, routing);
        report_unused_container_sizes(g, graph, view.view.hints);
        for (const auto& [id, size] : unturned) {
            const Box* slot = g.nodes.find(id);
            if (!slot) {
                continue;
            }
            Point c = slot->center();
            g.nodes.set(
                id, Box { c.x - size.width / 2, c.y - size.height / 2, size.width, size.height });
            g.rotations.set(id, rotations.at(id));
        }
        // Hints the engine reported were weighed against the slots; report them as written.
        for (auto& h : g.ignored_hints) {
            if (auto* at = std::get_if<PinAtHint>(&h)) {
                for (const auto& written : view.view.hints) {
                    if (const auto* w = std::get_if<PinAtHint>(&written);
                        w && w->element == at->element) {
                        *at = *w;
                    }
                }
            }
        }
        LayoutFinish finish { .g = g, .graph = graph, .view = view, .measure = measure };
        finish.route_by_edge_style();
        finish.clip_to_outlines();
        finish.place_rows();
        finish.place_ports();
        finish.place_sets();
        // A tree's lines to the children of one node share its stem as an org chart draws them.
        if (spreads_parallel_lines(algorithm)) {
            finish.separate_parallel_lines();
        }
        // After the pass that reads each route's ends as the engine laid them out.
        finish.turn_lines_back();

        finish.route_lines_on_lines();
        finish.place_label_spots();
    }
    // A turn the drawing does not show (a container's, or in a sequence view) is reported, and so
    // is a connector the view cannot draw (neither end shown, or a sequence view).
    for (const auto& h : view.view.hints) {
        if (const auto* turn = std::get_if<RotateHint>(&h); turn
            && std::fmod(turn->degrees, 360) != 0 && !g.rotations.contains(turn->element)
            && std::find(g.ignored_hints.begin(), g.ignored_hints.end(), h)
                == g.ignored_hints.end()) {
            g.ignored_hints.push_back(h);
        }
        if (const auto* cut = std::get_if<ConnectorHint>(&h); cut
            && std::none_of(
                view.connectors.begin(), view.connectors.end(), [&](const ResolvedConnector& c) {
                    return c.relationship.id == cut->relationship;
                })) {
            g.ignored_hints.push_back(h);
        }
    }
    return g;
}

} // namespace dd
