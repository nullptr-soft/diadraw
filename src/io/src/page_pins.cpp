#include "page_pins.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <memory>
#include <unordered_set>
#include <utility>
#include <variant>

#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"

namespace dd::io {

namespace {

    /// `model` without its elements, lines, groups, views and scenarios.
    Model declarations_of(const Model& model)
    {
        Model out;
        out.libraries = model.libraries;
        out.theme = model.theme;
        out.styles = model.styles;
        out.themes = model.themes;
        out.kinds = model.kinds;
        return out;
    }

    /// Where each `pin … at` puts its element, as written; the last of an element's wins. The keys
    /// are the elements' ids in `hints`.
    std::unordered_map<std::string_view, Point> pinned_corners(const std::vector<LayoutHint>& hints)
    {
        std::unordered_map<std::string_view, Point> out;
        for (const LayoutHint& h : hints) {
            if (const auto* at = std::get_if<PinAtHint>(&h)) {
                out.insert_or_assign(at->element, Point { at->x, at->y });
            }
        }
        return out;
    }

} // namespace

PagePins::PagePins(const Model& model)
    : model_(model)
    , bases_(library::builtin_kind_bases(model.libraries))
    , page_(declarations_of(model))
{
}

bool PagePins::nests(const View& view) const
{
    return view.layout.algorithm == "fixed"
        && std::ranges::any_of(view.hints, [&](const LayoutHint& h) {
               const auto* at = std::get_if<PinAtHint>(&h);
               const Element* e = at ? model_.elements.find(at->element) : nullptr;
               return e && e->parent;
           });
}

std::optional<std::vector<LayoutHint>> PagePins::from_page(const View& view)
{
    const PinFrames in = nests(view) ? frames(view) : PinFrames { };
    if (in.empty()) {
        return std::nullopt;
    }
    std::vector<LayoutHint> hints = view.hints;
    std::unordered_map<std::string_view, Point> corners = pinned_corners(view.hints);
    // The containers without a place round what has one: what of that is directly in each and not
    // done yet, and the corner round what is.
    struct Loose {
        std::size_t left = 0;
        Point least { std::numeric_limits<double>::infinity(),
            std::numeric_limits<double>::infinity() };
    };
    std::unordered_map<std::string_view, Loose> loose;
    std::unordered_set<std::string_view> seen;
    std::vector<std::string_view> placed; // from the inside out
    for (const LayoutHint& h : view.hints) {
        const auto* at = std::get_if<PinAtHint>(&h);
        if (!at || !seen.insert(at->element).second) {
            continue;
        }
        placed.push_back(at->element);
        // Ends at a container seen already, so also in a cycle of parents.
        for (auto up = in.find(at->element); up != in.end(); up = in.find(up->second)) {
            if (corners.contains(up->second)) {
                break;
            }
            ++loose[up->second].left;
            if (!seen.insert(up->second).second) {
                break;
            }
        }
    }
    if (!loose.empty()) {
        std::unordered_map<std::string_view, ContainerPadding> pads;
        const std::optional<ResolvedView> resolved = drawn(view);
        const LayoutGraph graph
            = resolved ? to_layout_graph(*resolved, measure(view)) : LayoutGraph { };
        // An adornment stands on its parent's box, wherever what is in it is.
        std::unordered_map<std::string_view, Box> boxes;
        std::unordered_set<std::string_view> adornments;
        for (const LayoutHint& h : view.hints) {
            if (const auto* at = std::get_if<PinAtHint>(&h); at && at->width && at->height) {
                boxes.insert_or_assign(at->element, Box { at->x, at->y, *at->width, *at->height });
            }
        }
        for (const LayoutNode& n : graph.nodes) {
            const auto it = loose.find(n.id);
            if (it != loose.end()) {
                pads.emplace(it->first, container_padding(n));
            }
            const auto carrier = n.anchor && n.parent ? boxes.find(*n.parent) : boxes.end();
            if (carrier == boxes.end()) {
                continue;
            }
            const Box box = anchored_box(*n.anchor, carrier->second, Size { n.width, n.height });
            boxes.insert_or_assign(n.id, box);
            if (it != loose.end()) {
                adornments.insert(it->first);
                corners.emplace(it->first, Point { box.x, box.y });
            }
        }
        std::vector<LayoutHint> added;
        for (std::size_t i = 0; i < placed.size(); ++i) {
            const auto up = in.find(placed[i]);
            const auto around = up == in.end() ? loose.end() : loose.find(up->second);
            const auto drawn = corners.find(placed[i]);
            if (around == loose.end() || drawn == corners.end()) {
                continue;
            }
            Loose& box = around->second;
            const Point at = drawn->second;
            box.least = { std::min(box.least.x, at.x), std::min(box.least.y, at.y) };
            if (--box.left > 0) {
                continue;
            }
            if (adornments.contains(around->first)) {
                placed.push_back(around->first);
                continue;
            }
            const auto pad = pads.find(around->first);
            const ContainerPadding room
                = pad == pads.end() ? container_padding(ContainerHeader::Top) : pad->second;
            const Point corner { std::floor(box.least.x - room.left),
                std::floor(box.least.y - room.top) };
            corners.emplace(around->first, corner);
            placed.push_back(around->first);
            added.emplace_back(PinAtHint {
                std::string(around->first), corner.x, corner.y, std::nullopt, std::nullopt });
        }
        // The outer ones first.
        hints.insert(hints.begin(), std::make_move_iterator(added.rbegin()),
            std::make_move_iterator(added.rend()));
    }
    for (LayoutHint& h : hints) {
        auto* at = std::get_if<PinAtHint>(&h);
        const auto up = at ? in.find(at->element) : in.end();
        if (up == in.end()) {
            continue;
        }
        if (const auto corner = corners.find(up->second); corner != corners.end()) {
            at->x = pin_coordinate(at->x - corner->second.x);
            at->y = pin_coordinate(at->y - corner->second.y);
        }
    }
    return hints;
}

std::vector<LayoutHint> PagePins::to_page(const View& view)
{
    std::vector<LayoutHint> hints = view.hints;
    const PinFrames in = nests(view) ? frames(view) : PinFrames { };
    if (in.empty()) {
        return hints;
    }
    const std::unordered_map<std::string_view, Point> written = pinned_corners(view.hints);
    std::optional<Geometry> laid_out; // for a container without a pin, which the layout places
    auto corner_of = [&](std::string_view id) {
        if (!laid_out) {
            laid_out.emplace();
            if (std::optional<ResolvedView> resolved = drawn(view)) {
                drop_turns(resolved->view);
                resolved->relationships.clear();
                resolved->connectors.clear();
                *laid_out = layout_nodes(*resolved, measure(view));
            }
        }
        const Box* box = laid_out->nodes.find(id);
        return box ? Point { box->x, box->y } : Point { 0, 0 };
    };
    for (LayoutHint& h : hints) {
        auto* at = std::get_if<PinAtHint>(&h);
        if (!at) {
            continue;
        }
        // No more steps than there are containers: parents read from JSON may form a cycle.
        std::size_t steps = 0;
        for (auto up = in.find(at->element); up != in.end() && steps++ < in.size();
            up = in.find(up->second)) {
            const auto pin = adorns(up->second) ? written.end() : written.find(up->second);
            const Point corner = pin == written.end() ? corner_of(up->second) : pin->second;
            at->x += corner.x;
            at->y += corner.y;
            if (pin == written.end()) {
                break; // where the layout has it on the page
            }
        }
    }
    return hints;
}

bool PagePins::adorns(std::string_view id)
{
    if (!looks_) {
        looks_.emplace(model_.styles);
    }
    const Element* e = model_.elements.find(id);
    return e && e->parent && anchor_of(*e, *looks_);
}

PinFrames PagePins::frames(const View& view)
{
    if (view.notation) { // which can draw an element outside its parent, so ask the layout
        const std::optional<ResolvedView> resolved = drawn(view);
        return resolved ? pin_frames_of(*resolved) : PinFrames { };
    }
    // As the layout works them out (Geometry::pin_frames), without resolving the view.
    const Model& model = around(view);
    const ViewMembers members = ViewResolver(model, view, bases_).members();
    PinFrames out;
    for (const LayoutHint& h : view.hints) {
        const auto* at = std::get_if<PinAtHint>(&h);
        for (const Element* e = at ? model.elements.find(at->element) : nullptr; e && e->parent
            && members.shown.contains(e->id) && members.shown.contains(*e->parent)
            && out.emplace(e->id, *e->parent).second;) {
            e = model.elements.find(*e->parent);
        }
    }
    return out;
}

std::optional<ResolvedView> PagePins::drawn(const View& view)
{
    auto resolved = resolve_view(around(view), view.id, bases_);
    if (!resolved) {
        return std::nullopt;
    }
    draw_in_notation(*resolved, view.notation ? notation_art(art(), view.notation) : art());
    return std::move(*resolved);
}

Measure PagePins::measure(const View& view)
{
    const LibraryArt& all = art();
    if (view.notation) {
        const LibraryArt own = notation_art(all, view.notation);
        return create_measure(default_theme(), own.shapes, own.kinds);
    }
    return create_measure(default_theme(), all.shapes, all.kinds);
}

const LibraryArt& PagePins::art()
{
    if (!art_) {
        art_ = library::resolve_uses(
            model_.libraries.value_or(std::vector<LibraryUse> { }), { library::builtin_source() })
                   .set.renderer();
    }
    return *art_;
}

const Model& PagePins::around(const View& view)
{
    // A `*`, a kind, a scope or a scenario picks from the whole model.
    const bool named = !view.scope && !view.scenario && view.exclude.empty()
        && !view.include.empty() && std::ranges::all_of(view.include, [&](const Selector& s) {
               return model_.elements.contains(s);
           });
    if (!named) {
        return model_;
    }
    page_.elements = { };
    page_.relationships = { };
    page_.views = { };
    for (const Selector& s : view.include) {
        add_to_page(s);
    }
    // A pin can place a port, which its owner brings.
    for (const LayoutHint& h : view.hints) {
        if (const auto* at = std::get_if<PinAtHint>(&h)) {
            add_to_page(at->element);
        }
    }
    if (view.notation) { // which can nest an element by its lines
        if (!lines_from_) {
            lines_from_.emplace();
            for (const Relationship& r : model_.relationships) {
                (*lines_from_)[r.source.element].push_back(r.id);
            }
        }
        for (const Element& e : page_.elements) {
            const auto lines = lines_from_->find(e.id);
            if (lines == lines_from_->end()) {
                continue;
            }
            for (std::string_view id : lines->second) {
                auto line = model_.relationships.get(id);
                if (line && page_.elements.contains(line->target.element)) {
                    page_.relationships.set(std::string(id), std::move(line));
                }
            }
        }
    }
    page_.views.set(view.id, view);
    return page_;
}

/// Adds an element and what it is in, outermost first, as a model declares them.
void PagePins::add_to_page(std::string_view id)
{
    std::vector<std::shared_ptr<const Element>> chain;
    // No more steps than elements: parents may form a cycle in a model read from JSON.
    for (auto e = model_.elements.get(id);
        e && !page_.elements.contains(e->id) && chain.size() < model_.elements.size();
        e = e->parent ? model_.elements.get(*e->parent) : nullptr) {
        chain.push_back(e);
    }
    for (auto e = chain.rbegin(); e != chain.rend(); ++e) {
        page_.elements.set((*e)->id, *e);
    }
}

} // namespace dd::io
