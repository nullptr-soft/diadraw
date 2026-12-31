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
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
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
        if (std::ranges::none_of(graph.nodes, &LayoutNode::sized)) {
            return;
        }
        const NodeIndex index(graph.nodes);
        std::vector<const SizeHint*> last(graph.nodes.size(), nullptr); // each node's
        for (const auto& h : hints) {
            if (const auto* size = std::get_if<SizeHint>(&h)) {
                if (const int v = index.find(size->element); v >= 0) {
                    last[v] = size;
                }
            }
        }
        // Round what is in the node `v`; an adornment neither makes a container nor sizes one.
        auto extent = [&](int v) {
            std::optional<Box> out;
            for (const int k : index.children(v)) {
                const Box* b = g.nodes.find(graph.nodes[k].id);
                if (b && !graph.nodes[k].anchor) {
                    out = out ? out->united(*b) : *b;
                }
            }
            return out;
        };
        for (const auto& h : hints) {
            const auto* size = std::get_if<SizeHint>(&h);
            const int v = size ? index.find(size->element) : -1;
            if (v < 0 || last[v] != size || !graph.nodes[v].sized
                || (exact && exact->contains(size->element))) {
                continue;
            }
            const std::optional<Box> kids = extent(v);
            if (!kids) {
                continue;
            }
            const LayoutNode& node = graph.nodes[v];
            const ContainerPadding pad = container_padding(node);
            const Size wrapped { std::max(kids->width + pad.left + pad.right, node.least_width),
                kids->height + pad.top + pad.bottom };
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

    /// layout_nodes for a view that turns only elements with nothing drawn in them.
    Geometry layout_upright(const ResolvedView& view, const Measure& measure,
        const Geometry* previous, LayeredRouting routing);

} // namespace

namespace {

    /// Puts each hint with selectors, which was weighed by the elements they pick, as it is
    /// written. Lines that pick the same are one to the layout: of the `align`s each is unmet, and
    /// of the `pin`s at an end the last, which is the one that decides.
    void report_as_written(const ResolvedView& view, std::vector<LayoutHint>& ignored)
    {
        if (view.written_hints.empty() || ignored.empty()) {
            return;
        }
        auto listed = [](const LayoutHint& h) -> const std::vector<Selector>* {
            if (const auto* align = std::get_if<AlignHint>(&h)) {
                return &align->elements;
            }
            const auto* end = std::get_if<PinEndHint>(&h);
            return end ? &end->elements : nullptr;
        };
        // Of the whole hint, so that lines of the same elements another way are not among its like.
        auto hash = [](const LayoutHint& h, const std::vector<Selector>& elements) {
            const auto* align = std::get_if<AlignHint>(&h);
            std::size_t out = h.index() * 31
                + (align ? static_cast<std::size_t>(align->axis)
                         : static_cast<std::size_t>(std::get<PinEndHint>(h).end));
            for (const Selector& s : elements) {
                out = out * 31 + std::hash<Selector> { }(s);
            }
            return out;
        };
        const std::vector<LayoutHint>& hints = view.view.hints;
        std::unordered_map<std::size_t, std::vector<std::size_t>> places; // by what they say
        for (std::size_t i = 0; i < hints.size(); ++i) {
            if (const auto* elements = listed(hints[i])) {
                places[hash(hints[i], *elements)].push_back(i);
            }
        }
        auto as_written = [&](std::size_t i) -> const LayoutHint& {
            const auto it = std::ranges::lower_bound(
                view.written_hints, i, { }, &std::pair<std::size_t, LayoutHint>::first);
            return it != view.written_hints.end() && it->first == i ? it->second : hints[i];
        };
        std::vector<LayoutHint> out;
        std::unordered_set<std::size_t> said;
        for (LayoutHint& h : ignored) {
            const auto* elements = listed(h);
            const auto at = elements ? places.find(hash(h, *elements)) : places.end();
            if (at == places.end()) {
                out.push_back(std::move(h));
                continue;
            }
            // Where it is written, the last first.
            auto same = at->second | std::views::reverse
                | std::views::filter([&](std::size_t i) { return hints[i] == h; });
            const auto last = same.begin();
            if (last == same.end()) {
                out.push_back(std::move(h));
            } else if (!said.insert(*last).second) {
                continue; // reported once more: each place of it is said
            } else if (std::holds_alternative<PinEndHint>(h)) {
                out.push_back(as_written(*last));
            } else {
                for (std::size_t i : same) {
                    out.push_back(as_written(i));
                }
            }
        }
        ignored = std::move(out);
    }

} // namespace

Geometry layout_nodes(const ResolvedView& view, const Measure& measure_in, const Geometry* previous,
    LayeredRouting routing)
{
    const std::optional<Measure> ruled = with_style_blocks(view, measure_in);
    const Measure& measure = ruled ? *ruled : measure_in;
    const auto turned = turned_wholes(view, measure);
    Geometry g = turned.empty() ? layout_upright(view, measure, previous, routing)
                                : layout_turned(view, measure, turned, previous,
                                      [&](const ResolvedView& frame, const Geometry* before) {
                                          return layout_upright(frame, measure, before, routing);
                                      });
    report_as_written(view, g.ignored_hints);
    return g;
}

namespace {

    Geometry layout_upright(const ResolvedView& view, const Measure& measure,
        const Geometry* previous, LayeredRouting routing)
    {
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
            // A table is at least as large as its rows, a pinned size too, before any line is
            // routed to it. Copied only when there are tables to raise.
            std::optional<std::vector<LayoutHint>> raised;
            if (!whole.rows.empty()) {
                raised = view.view.hints;
                const NodeIndex index(whole.nodes);
                std::vector<bool> is_table(whole.nodes.size(), false);
                for (const auto& row : whole.rows) {
                    if (const int v = index.find(row.table); v >= 0) {
                        is_table[v] = true;
                    }
                }
                for (auto& h : *raised) {
                    auto* at = std::get_if<PinAtHint>(&h);
                    const int v = at ? index.find(at->element) : -1;
                    if (v < 0 || !is_table[v]) {
                        continue;
                    }
                    if (at->width) {
                        at->width = std::max(*at->width, whole.nodes[v].width);
                    }
                    if (at->height) {
                        at->height = std::max(*at->height, whole.nodes[v].height);
                    }
                }
            }
            const std::vector<LayoutHint>& hints = raised ? *raised : view.view.hints;
            // A group without a `pin … at` of its own goes round its members, as in the other
            // engines; a pinned one stays where it is pinned, and a pinned container keeps the
            // size the view gives it.
            std::unordered_set<std::string_view> settled; // hashed: O(pins + nodes)
            for (const auto& n : whole.nodes) {
                if (n.sized || n.grouping != Grouping::None) {
                    settled.insert(n.id);
                }
            }
            std::unordered_set<std::string_view> pinned;
            for (const auto& h : view.view.hints) {
                if (const auto* at = std::get_if<PinAtHint>(&h);
                    at && ((at->width && at->height) || settled.contains(at->element))) {
                    pinned.insert(at->element);
                }
            }
            GroupOptions options;
            options.keep = &pinned;
            options.corners = true;
            // The lines to groups keep their `route`, ends and labels.
            options.reroute = [&](const LayoutGraph& graph, const Geometry& placed) {
                Geometry lines;
                lines.nodes = placed.nodes;
                lines.rotations = placed.rotations;
                route_fixed_lines(lines, graph, hints, open_boxes(graph));
                return lines;
            };
            g = layout_around_groups(
                whole, [&](const LayoutGraph& graph) { return fixed_layout(graph, hints); },
                options);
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
            g.pin_frames = std::move(whole.pin_frames);
        } else {
            // tree, grid, radial and force have engines of their own; every other name runs
            // layered.
            LayoutGraph graph = to_layout_graph(view, measure);
            // A turned node takes the room of its turned shape: the engine places a box that size,
            // and the node sits in its middle. A `pin … at` is where the node goes, so its slot is
            // moved by as much as it is larger.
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
                g.nodes.set(id,
                    Box { c.x - size.width / 2, c.y - size.height / 2, size.width, size.height });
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
            g.pin_frames = std::move(graph.pin_frames);
        }
        // A turn the drawing does not show (a group's or a row's, or in a sequence view) is
        // reported, and so is a connector the view cannot draw (neither end shown, or a sequence
        // view).
        for (const auto& h : view.view.hints) {
            if (const auto* turn = std::get_if<RotateHint>(&h); turn
                && std::fmod(turn->degrees, 360) != 0 && !g.rotations.contains(turn->element)
                && std::find(g.ignored_hints.begin(), g.ignored_hints.end(), h)
                    == g.ignored_hints.end()) {
                g.ignored_hints.push_back(h);
            }
            if (const auto* cut = std::get_if<ConnectorHint>(&h); cut
                && std::none_of(view.connectors.begin(), view.connectors.end(),
                    [&](const ResolvedConnector& c) {
                        return c.relationship.id == cut->relationship;
                    })) {
                g.ignored_hints.push_back(h);
            }
        }
        return g;
    }

} // namespace

} // namespace dd
