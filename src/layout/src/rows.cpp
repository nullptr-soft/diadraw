// The rows of tables, placed in their boxes.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "layout_steps.hpp"

namespace dd {

/// Places each table's rows in its box, and carries each line written on a row on to that row.
void LayoutFinish::place_rows()
{
    if (graph.rows.empty()) {
        return;
    }
    // A row's table places and sizes it: a hint that would move, size or turn it does nothing.
    std::set<std::string_view, std::less<>> rows;
    for (const auto& row : graph.rows) {
        rows.insert(row.id);
    }
    for (const auto& h : view.view.hints) {
        const ElementId* on = std::visit(
            [](const auto& hint) -> const ElementId* {
                using H = std::decay_t<decltype(hint)>;
                if constexpr (std::is_same_v<H, PinHint> || std::is_same_v<H, PinAtHint>
                    || std::is_same_v<H, SizeHint> || std::is_same_v<H, RotateHint>) {
                    return &hint.element;
                } else {
                    return nullptr;
                }
            },
            h);
        if (on && rows.count(*on)
            && std::find(g.ignored_hints.begin(), g.ignored_hints.end(), h)
                == g.ignored_hints.end()) {
            g.ignored_hints.push_back(h);
        }
    }
    // A table is at least as large as its rows and the room under the last one, whatever size a pin
    // gave it (as to_layout_graph sizes it).
    std::map<std::string_view, Size, std::less<>> least;
    for (const auto& row : graph.rows) {
        Size& size = least[row.table];
        size.width = std::max(size.width, std::ceil(row.width));
        size.height = std::max(size.height, row.y + row.height + kTableFooter);
    }
    for (const auto& [id, size] : least) {
        if (const Box* table = g.nodes.find(id);
            table && (table->width < size.width || table->height < size.height)) {
            g.nodes.set(std::string(id),
                Box { table->x, table->y, std::max(table->width, size.width),
                    std::max(table->height, size.height) });
        }
    }
    for (const auto& row : graph.rows) {
        if (const Box* table = g.nodes.find(row.table)) {
            g.nodes.set(row.id,
                Box { table->x + row.indent, table->y + row.y, table->width - row.indent,
                    row.height });
            g.row_tables.emplace(row.id, row.table);
        }
    }
    // A line written to a row is drawn square from the row's side, ignoring the engine's route:
    // that one was made for the table as a whole and would cross it. A `route` for it is reported.
    // Lines between the same two tables each get a lane of their own, kLaneGap apart.
    constexpr double kLaneGap = 10;
    std::map<std::pair<std::string_view, std::string_view>, int, std::less<>> lanes;
    for (const auto& e : graph.edges) {
        if (!e.source_row && !e.target_row) {
            continue;
        }
        const EdgeRoute* found = g.edges.find(e.id);
        if (!found) {
            continue;
        }
        // Row ends first, so a row-to-box line is always worked out from its row's side.
        const bool flip = !e.source_row;
        const std::string& near_id = flip ? *e.target_row : *e.source_row;
        const std::optional<std::string>& far_row = flip ? e.source_row : e.target_row;
        const Box* near_row = g.nodes.find(near_id);
        const Box* near = g.nodes.find(flip ? e.target : e.source);
        const Box* far = g.nodes.find(flip ? e.source : e.target);
        const Box* far_row_box = far_row ? g.nodes.find(*far_row) : nullptr;
        if (!near_row || !near || !far || (far_row && !far_row_box)) {
            continue;
        }
        for (const auto& h : view.view.hints) {
            if (const auto* route = std::get_if<RouteHint>(&h); route && route->relationship == e.id
                && std::find(g.ignored_hints.begin(), g.ignored_hints.end(), h)
                    == g.ignored_hints.end()) {
                g.ignored_hints.push_back(h);
            }
        }
        const std::string_view a = e.source, b = e.target;
        const int lane = lanes[a < b ? std::pair { a, b } : std::pair { b, a }]++;
        const double y1 = near_row->y + near_row->height / 2;
        const double y2
            = far_row_box ? far_row_box->y + far_row_box->height / 2 : far->y + far->height / 2;
        const double near_right = near->x + near->width, far_right = far->x + far->width;
        std::vector<Point> pts;
        if (near->x < far_right && far->x < near_right) {
            // One above the other, or the same table: a bracket out to the right of both.
            const double x = std::max(near_right, far_right) + kRowStub + lane * kLaneGap;
            pts = { { near_right, y1 }, { x, y1 }, { x, y2 }, { far_right, y2 } };
        } else {
            const bool right = far->x >= near_right;
            const double from = right ? near_right : near->x;
            const double to = right ? far->x : far_right;
            if (far_row_box || (y1 >= far->y && y1 <= far->y + far->height)) {
                // Side to side, with a step halfway when the two are not level (lanes either side
                // of it).
                const double y_end = far_row_box ? y2 : y1;
                const double lo = std::min(from, to), hi = std::max(from, to);
                const int lanes_out = (lane + 1) / 2; // lanes go 0, 1, 1, 2, 2, … either side
                const double mid
                    = std::clamp((from + to) / 2 + lanes_out * kLaneGap * (lane % 2 ? 1 : -1),
                        std::min(lo + kRowStub / 2, (lo + hi) / 2),
                        std::max(hi - kRowStub / 2, (lo + hi) / 2));
                pts = { { from, y1 } };
                if (std::abs(y_end - y1) >= kLayoutTolerance) {
                    pts.push_back({ mid, y1 });
                    pts.push_back({ mid, y_end });
                }
                pts.push_back({ to, y_end });
            } else {
                // Out of the row, then down or up into the box's top or bottom.
                const double cx = far->x + far->width / 2 + lane * kLaneGap;
                pts = { { from, y1 }, { cx, y1 },
                    { cx, y1 < far->y ? far->y : far->y + far->height } };
            }
        }
        if (flip) {
            std::reverse(pts.begin(), pts.end());
        }
        EdgeRoute route { std::move(pts), std::nullopt };
        if (e.label) {
            route.label = e.label_anchor ? label_at(route.points, *e.label, *e.label_anchor)
                                         : label_on_route(route.points, *e.label);
        }
        g.edges.set(e.id, std::move(route));
    }
}

} // namespace dd
