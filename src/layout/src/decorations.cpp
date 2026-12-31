// Decorations (notes, boxes, text and legends) placed round the diagram.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "diadraw/render/svg.hpp"

#include "constants.hpp"
#include "layout_steps.hpp"

namespace dd {

namespace {

    constexpr double kDecorationGap = 24;
    constexpr double kBoxPadding = 20;
    // A line round a shape at the edge of a container or a framing box must keep off its outline.
    static_assert(kRouteMargin < kContainerPadding && kRouteMargin < kBoxPadding);
    constexpr double kBoxHeader = 20;

    /// A legend's size without a renderer, which alone knows what it lists.
    constexpr Size kLegendEstimate { 160, 120 };

    /// Size without a renderer: each line in Inter at the default theme's size, 16 px a line.
    Size estimate(const Decoration& d)
    {
        static const double size = default_theme().font_size;
        const TextLines text
            = text_lines(d.text ? std::string_view(*d.text) : std::string_view(), Face::Inter);
        return { std::max(40.0, std::ceil(text.widest_ems * size) + 24),
            static_cast<double>(text.count) * 16 + 16 };
    }

    /// Draws each arrow between decorations as a straight line between its ends' outlines, once
    /// the other decorations have their boxes. One whose end is not drawn is left out.
    void place_arrows(Geometry& g, const ResolvedView& view);

} // namespace

void place_decorations(Geometry& g, const ResolvedView& view, const Measure& measure)
{
    g.decorations.clear();
    const auto& decorations = view.view.decorations;
    if (decorations.empty()) {
        return;
    }
    auto size_of = [&](const Decoration& d) {
        Size s = d.kind != DecorationKind::Legend
            ? (measure.decoration ? measure.decoration(d) : estimate(d))
            : measure.legend ? measure.legend(d, view)
                             : kLegendEstimate;
        if (d.width) {
            s.width = *d.width;
        }
        if (d.height) {
            s.height = *d.height;
        }
        return s;
    };
    // Placed notes and text must not cover nodes, edge labels or each other; boxes may (that is
    // their job).
    auto turn = [&](std::string_view id) {
        const double* degrees = g.rotations.find(id);
        return degrees ? *degrees : 0.0;
    };
    std::vector<Box> taken; // turned boxes as they are drawn
    for (const auto& id : g.nodes.keys()) {
        if (id.rfind("group:", 0) != 0) {
            const Box& b = *g.nodes.find(id);
            taken.push_back(g.rotations.empty() ? b : b.rotated(turn(id)));
        }
    }
    for (const auto& e : g.edges) {
        if (e.label) {
            taken.push_back(*e.label);
        }
    }
    auto clear = [&](const Box& b, const Box* except) {
        for (const auto& t : taken) {
            if (!(except && t == *except) && b.overlaps(t)) {
                return false;
            }
        }
        return true;
    };
    // Arrows are drawn last, between what the others place.
    auto anchored = [&](const Decoration& d) {
        return d.kind == DecorationKind::Box || d.kind == DecorationKind::Arrow || d.at
            || (d.placement && d.reference && g.nodes.find(*d.reference));
    };

    // First everything with a place of its own: boxes, positioned items and attached ones.
    for (std::size_t i = 0; i < decorations.size(); ++i) {
        const Decoration& d = decorations[i];
        if (!anchored(d) || d.kind == DecorationKind::Arrow) {
            continue;
        }
        DecorationGeometry out;
        out.index = i;
        if (d.kind == DecorationKind::Box) {
            if (!d.around.empty()) {
                double x0 = kInf, y0 = kInf, x1 = -kInf, y1 = -kInf;
                for (const auto& id : d.around) {
                    const Box* placed = g.nodes.find(id);
                    if (!placed) {
                        continue;
                    }
                    const Box b = placed->rotated(turn(id));
                    x0 = std::min(x0, b.x);
                    y0 = std::min(y0, b.y);
                    x1 = std::max(x1, b.x + b.width);
                    y1 = std::max(y1, b.y + b.height);
                }
                if (x0 == kInf) {
                    continue; // nothing it frames is in the view
                }
                double header = d.text && !d.text->empty() ? kBoxHeader : 0;
                out.box = { x0 - kBoxPadding, y0 - kBoxPadding - header, x1 - x0 + 2 * kBoxPadding,
                    y1 - y0 + 2 * kBoxPadding + header };
            } else if (d.at && d.width && d.height) {
                out.box = { d.at->x, d.at->y, *d.width, *d.height };
            } else {
                continue;
            }
            g.decorations.push_back(std::move(out));
            continue;
        }
        Size size = size_of(d);
        if (d.at) {
            out.box = { d.at->x, d.at->y, size.width, size.height };
        } else {
            const Box& on = *g.nodes.find(*d.reference);
            const Box r = on.rotated(turn(*d.reference));
            Box b { 0, 0, size.width, size.height };
            switch (*d.placement) {
            case Placement::Below:
                b.x = r.x + r.width / 2 - size.width / 2;
                b.y = r.y + r.height + kDecorationGap;
                break;
            case Placement::Above:
                b.x = r.x + r.width / 2 - size.width / 2;
                b.y = r.y - kDecorationGap - size.height;
                break;
            case Placement::RightOf:
                b.x = r.x + r.width + kDecorationGap;
                b.y = r.y + r.height / 2 - size.height / 2;
                break;
            case Placement::LeftOf:
                b.x = r.x - kDecorationGap - size.width;
                b.y = r.y + r.height / 2 - size.height / 2;
                break;
            }
            // Step outwards, away from the element, until nothing is covered.
            for (int step = 0; step < 100 && !clear(b, &r); ++step) {
                switch (*d.placement) {
                case Placement::Below:
                    b.y += 8;
                    break;
                case Placement::Above:
                    b.y -= 8;
                    break;
                case Placement::RightOf:
                    b.x += 8;
                    break;
                case Placement::LeftOf:
                    b.x -= 8;
                    break;
                }
            }
            out.box = b;
            if (d.kind == DecorationKind::Note) {
                Point from = b.center(), to = r.center();
                out.connector
                    = { b.boundary_point(to), on.boundary_point(from, turn(*d.reference)) };
            }
        }
        taken.push_back(out.box);
        g.decorations.push_back(std::move(out));
    }

    // Then the rest, around the extent of everything so far: text above, notes and legends in a
    // column on the right.
    double min_x = kInf, min_y = kInf, max_x = -kInf;
    auto extend = [&](const Box& b) {
        min_x = std::min(min_x, b.x);
        min_y = std::min(min_y, b.y);
        max_x = std::max(max_x, b.x + b.width);
    };
    if (g.rotations.empty()) {
        for (const auto& b : g.nodes) {
            extend(b);
        }
    } else {
        for (const auto& id : g.nodes.keys()) {
            extend(g.nodes.find(id)->rotated(turn(id)));
        }
    }
    for (const auto& e : g.edges) {
        if (e.label) {
            extend(*e.label);
        }
    }
    for (const auto& d : g.decorations) {
        extend(d.box);
    }
    if (g.sequence) {
        min_x = std::min(min_x, g.sequence->left);
        max_x = std::max(max_x, g.sequence->right);
    }
    if (min_x == kInf) {
        min_x = min_y = max_x = 0;
    }
    double text_height = 0;
    for (const auto& d : decorations) {
        if (d.kind == DecorationKind::Text && !anchored(d)) {
            text_height += size_of(d).height + 8;
        }
    }
    double text_y = min_y - kDecorationGap - text_height + 8;
    double note_y = min_y;
    for (std::size_t i = 0; i < decorations.size(); ++i) {
        const Decoration& d = decorations[i];
        if (anchored(d)) {
            continue;
        }
        Size size = size_of(d);
        DecorationGeometry out;
        out.index = i;
        if (d.kind == DecorationKind::Text) {
            out.box = { min_x, text_y, size.width, size.height };
            text_y += size.height + 8;
        } else {
            Box b { max_x + kDecorationGap * 2, note_y, size.width, size.height };
            while (!clear(b, nullptr)) {
                b.y += 8;
            }
            out.box = b;
            note_y = b.y + size.height + 12;
        }
        taken.push_back(out.box);
        g.decorations.push_back(std::move(out));
    }
    place_arrows(g, view);
    std::stable_sort(g.decorations.begin(), g.decorations.end(),
        [](const auto& a, const auto& b) { return a.index < b.index; });
}

namespace {

    void place_arrows(Geometry& g, const ResolvedView& view)
    {
        const auto& decorations = view.view.decorations;
        if (std::none_of(decorations.begin(), decorations.end(),
                [](const Decoration& d) { return d.kind == DecorationKind::Arrow; })) {
            return;
        }
        // The placed decorations' boxes by name, the first of a name as a scan would find it. The
        // names point into the view, which outlives this call.
        std::unordered_map<std::string_view, Box> placed;
        for (const auto& p : g.decorations) {
            const Decoration& d = decorations[p.index];
            if (d.name && d.kind != DecorationKind::Arrow) {
                placed.try_emplace(*d.name, p.box);
            }
        }
        // Where each end is: a placed decoration's box by its name, else an element's.
        auto box_of = [&](const DecorationEnd& end) -> std::optional<Box> {
            if (!end.decoration) {
                const Box* b = g.nodes.find(end.id);
                return b ? std::optional<Box>(*b) : std::nullopt;
            }
            auto it = placed.find(end.id);
            return it != placed.end() ? std::optional<Box>(it->second) : std::nullopt;
        };
        for (std::size_t i = 0; i < decorations.size(); ++i) {
            const Decoration& d = decorations[i];
            if (d.kind != DecorationKind::Arrow || !d.from || !d.to) {
                continue;
            }
            auto from = box_of(*d.from);
            auto to = box_of(*d.to);
            if (!from || !to) {
                continue; // an end the view does not draw (lowering warns)
            }
            // A straight line between the two outlines, along the line between their middles.
            const Point a = from->center(), b = to->center();
            if (a.x == b.x && a.y == b.y) {
                continue;
            }
            auto turn = [&](const DecorationEnd& end) {
                const double* degrees = end.decoration ? nullptr : g.rotations.find(end.id);
                return degrees ? *degrees : 0.0;
            };
            const Point start = from->boundary_point(b, turn(*d.from)),
                        end = to->boundary_point(a, turn(*d.to));
            DecorationGeometry out;
            out.index = i;
            out.connector = { start, end };
            out.box = { std::min(start.x, end.x), std::min(start.y, end.y),
                std::abs(end.x - start.x), std::abs(end.y - start.y) };
            g.decorations.push_back(std::move(out));
        }
    }

} // namespace

} // namespace dd
