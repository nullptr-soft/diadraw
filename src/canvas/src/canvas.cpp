#include "diadraw/canvas/canvas.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/render/svg.hpp"

namespace dd::canvas {

namespace {

    constexpr double kDragThreshold = 4; ///< view pixels before a press becomes a move
    constexpr double kHandleRadius = 7;
    constexpr double kGrip = 4.5; ///< half the side of a resize handle, half a bend handle's width
    constexpr double kMinSize = 10; ///< the smallest box a resize leaves
    constexpr double kStraighten = 6; ///< view pixels: a bend this near its neighbours' line goes
    constexpr double kEndRadius = 6; ///< the handles on the ends of a selected line
    constexpr double kEdgeTolerance = 5; ///< view pixels
    constexpr double kRotateReach
        = 17; ///< from a node's top-right corner to its rotate handle (view pixels when zoomed out)
    constexpr double kSnapStep = 15; ///< degrees a turn snaps to…
    constexpr double kSnapWithin = 5; ///< …when it is this close
    constexpr double kGuideReach
        = 6; ///< view pixels within which a dragged box lines up with another
    constexpr double kGuideOverhang = 8; ///< view pixels a guide runs past the boxes it lines up
    constexpr double kGuideMark = 3.5; ///< view pixels: half the side of a guide's cross
    constexpr draw::Rgb kGuide { 0.882, 0.114, 0.282 }; // #e11d48
    constexpr draw::Rgb kAccent { 0.145, 0.388, 0.922 }; // #2563eb
    constexpr double kBezier = 0.5522847498;

    /// Whether `p` is in `b` turned `degrees` about its centre.
    bool inside_turned(const Box& b, double degrees, Point p)
    {
        return b.contains(p.rotated(b.center(), -degrees));
    }

    std::string trim_ascii_space(const std::string& s)
    {
        auto space = [](unsigned char c) {
            return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
        };
        std::size_t a = 0, b = s.size();
        while (a < b && space(s[a])) {
            ++a;
        }
        while (b > a && space(s[b - 1])) {
            --b;
        }
        return s.substr(a, b - a);
    }

    // ── Overlay shapes ──

    std::vector<draw::Segment> rounded_rect(double x, double y, double w, double h, double r)
    {
        r = std::min({ r, w / 2, h / 2 });
        double k = r * kBezier;
        using S = draw::Segment;
        return {
            S { S::Move, { { x + r, y } } },
            S { S::Line, { { x + w - r, y } } },
            S { S::Cubic, { { x + w - r + k, y }, { x + w, y + r - k }, { x + w, y + r } } },
            S { S::Line, { { x + w, y + h - r } } },
            S { S::Cubic,
                { { x + w, y + h - r + k }, { x + w - r + k, y + h }, { x + w - r, y + h } } },
            S { S::Line, { { x + r, y + h } } },
            S { S::Cubic, { { x + r - k, y + h }, { x, y + h - r + k }, { x, y + h - r } } },
            S { S::Line, { { x, y + r } } },
            S { S::Cubic, { { x, y + r - k }, { x + r - k, y }, { x + r, y } } },
            S { S::Close, { } },
        };
    }

    /// A path turned `degrees` about `about` (an affine map keeps Bézier curves).
    std::vector<draw::Segment> turn_path(
        std::vector<draw::Segment> path, Point about, double degrees)
    {
        if (degrees == 0) {
            return path;
        }
        for (auto& seg : path) {
            for (auto& pt : seg.p) {
                pt = pt.rotated(about, degrees);
            }
        }
        return path;
    }

    std::vector<draw::Segment> ellipse(const Box& b)
    {
        return rounded_rect(b.x, b.y, b.width, b.height, std::min(b.width, b.height) / 2);
    }

    std::vector<draw::Segment> polyline(const std::vector<Point>& points)
    {
        std::vector<draw::Segment> out;
        for (std::size_t i = 0; i < points.size(); ++i) {
            out.push_back({ i ? draw::Segment::Line : draw::Segment::Move,
                { { points[i].x, points[i].y } } });
        }
        return out;
    }

    /// The line drawn for each of `ids` in `list`: the line's first painted item, when that is an
    /// unfilled path outside any transform, so its line as drawn (curved, rounded or straight). A
    /// line not painted itself (`strokeWidth 0`, `stroke none`) has its arrowheads' art (under a
    /// transform) or its label's box first, and maps to null, as does an id the list does not draw.
    /// One pass over the list, one hash per item of a line, stopping once every line is decided.
    using DrawnLines
        = std::unordered_map<std::string_view, std::optional<const std::vector<draw::Segment>*>>;
    DrawnLines drawn_lines(const draw::DisplayList& list, const std::vector<std::string>& ids)
    {
        DrawnLines out; // nullopt until the line's first painted item is seen
        if (ids.empty()) {
            return out;
        }
        out.reserve(ids.size());
        for (const auto& id : ids) {
            out.emplace(id, std::nullopt);
        }
        std::size_t left = out.size();
        for (const draw::Item& item : list.items) {
            if (item.owner_kind != "edge"
                || (item.kind != draw::Item::Path && item.kind != draw::Item::Transform)) {
                continue;
            }
            auto line = out.find(item.owner);
            if (line == out.end() || line->second) {
                continue;
            }
            line->second = item.kind == draw::Item::Path && !item.paint.fill && !item.path.empty()
                ? &item.path
                : nullptr;
            if (--left == 0) {
                break;
            }
        }
        return out;
    }

    /// Whether `path` runs from the first of `points` to the last, as a line's drawn path does. One
    /// with qualifiers at an end starts or ends at their box instead, so its highlight is its
    /// route.
    bool runs_along(const std::vector<draw::Segment>& path, const std::vector<Point>& points)
    {
        if (path.empty() || points.empty() || path.front().op != draw::Segment::Move) {
            return false;
        }
        const draw::Segment& last = path.back();
        const Point end = last.op == draw::Segment::Cubic ? last.p[2] : last.p[0];
        auto near = [](Point a, Point b) {
            return std::abs(a.x - b.x) < 0.5 && std::abs(a.y - b.y) < 0.5;
        };
        return last.op != draw::Segment::Close && near(path.front().p[0], points.front())
            && near(end, points.back());
    }

    draw::Item stroke(std::vector<draw::Segment> path, double width, double alpha,
        std::vector<double> dash = { }, std::optional<draw::Rgb> fill = std::nullopt,
        double fill_alpha = 1)
    {
        draw::Item item;
        item.kind = draw::Item::Path;
        item.path = std::move(path);
        item.paint.stroke = kAccent;
        item.paint.stroke_width = width;
        item.paint.stroke_alpha = alpha;
        item.paint.dash = std::move(dash);
        item.paint.fill = fill;
        item.paint.fill_alpha = fill_alpha;
        item.paint.join = draw::LineJoin::Round;
        item.paint.cap = draw::LineCap::Round;
        return item;
    }

    /// The decoration of index `index` in `drawn`, which is in the view's order, so by index.
    const editor::DrawnDecoration* find_decoration(
        const std::vector<editor::DrawnDecoration>& drawn, std::size_t index)
    {
        auto it = std::lower_bound(drawn.begin(), drawn.end(), index,
            [](const editor::DrawnDecoration& d, std::size_t i) { return d.index < i; });
        return it != drawn.end() && it->index == index ? &*it : nullptr;
    }

    /// `base` with the ids of `add` it lacks appended after its own (each holds every id once).
    editor::Selection merged(const editor::Selection& base, editor::Selection add)
    {
        editor::Selection out = base;
        // The lookups go over `base`, which nothing appends to, so the views stay valid.
        auto append = [](std::vector<std::string>& into, const std::vector<std::string>& have,
                          std::vector<std::string>& from) {
            std::unordered_set<std::string_view> known(have.begin(), have.end());
            for (auto& id : from) {
                if (!known.count(id)) {
                    into.push_back(std::move(id));
                }
            }
        };
        append(out.elements, base.elements, add.elements);
        append(out.relationships, base.relationships, add.relationships);
        append(out.groups, base.groups, add.groups);
        const std::unordered_set<std::size_t> known(
            base.decorations.begin(), base.decorations.end());
        for (std::size_t d : add.decorations) {
            if (!known.count(d)) {
                out.decorations.push_back(d);
            }
        }
        return out;
    }

} // namespace

std::string describe_hint(
    const LayoutHint& hint, const std::function<std::string(const std::string&)>& name)
{
    if (const auto* pin = std::get_if<PinHint>(&hint)) {
        const char* where = pin->placement == Placement::Below ? "below"
            : pin->placement == Placement::Above               ? "above"
            : pin->placement == Placement::LeftOf              ? "left of"
                                                               : "right of";
        return std::string(where) + " " + name(pin->reference);
    }
    if (const auto* at = std::get_if<PinAtHint>(&hint)) {
        return "at " + js_number_string(at->x) + ", " + js_number_string(at->y);
    }
    if (const auto* align = std::get_if<AlignHint>(&hint)) {
        return std::string("align ")
            + (align->axis == Axis::Horizontal ? "with row of " : "with column of ")
            + (align->elements.empty() ? "" : name(align->elements[0]));
    }
    if (const auto* order = std::get_if<OrderHint>(&hint)) {
        std::string out = "order ";
        for (std::size_t i = 0; i < order->elements.size(); ++i) {
            out += (i ? ", " : "") + name(order->elements[i]);
        }
        return out;
    }
    if (const auto* route = std::get_if<RouteHint>(&hint)) {
        return "route " + route->relationship;
    }
    if (const auto* connector = std::get_if<ConnectorHint>(&hint)) {
        return "connector " + connector->label;
    }
    return "";
}

// ── Content ──

void Canvas::show(const editor::ViewRender& render)
{
    std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""
        + js_number_string(render.scene.width) + "\" height=\""
        + js_number_string(render.scene.height) + "\" viewBox=\"" + render.scene.view_box + "\">"
        + render.scene.content + "</svg>";
    list_ = draw::display_list_from_svg(svg);
    // The renderer paints the background first, a rect that belongs to no diagram item; with the
    // grid shown it goes under the grid instead.
    background_.reset();
    if (list_) {
        const auto& items = list_->items;
        auto first = std::find_if(items.begin(), items.end(),
            [](const draw::Item& i) { return i.kind == draw::Item::Path; });
        if (first != items.end() && first->owner.empty() && first->paint.fill) {
            background_ = *first;
        }
    }
    split_background();
    geometry_ = render.geometry;
    elements_.clear();
    containers_.clear();
    port_owner_.clear();
    fixed_ = render.view.view.layout.algorithm == "fixed";
    sequence_ = render.view.view.layout.algorithm == "sequence";
    ends_.clear();
    parent_.clear();
    attached_.clear();
    holders_.clear();
    scope_ = render.view.view.scope;
    for (const auto& e : render.view.elements) {
        elements_.push_back(e.id);
        parent_.emplace(e.id, e.parent);
        if (!e.parent) {
            continue;
        }
        if (render.view.is_port(e.id)) {
            port_owner_.emplace(e.id, *e.parent);
        } else {
            containers_.push_back(*e.parent);
        }
    }
    groups_ = editor::drawn_groups(render);
    // A decoration goes by its index in its view's list: kept selected while the same view draws
    // the same kind of decoration with the same label there (a drag moves it and keeps it), not
    // once another view is shown or the text puts another decoration at that index.
    std::vector<editor::DrawnDecoration> drawn = editor::drawn_decorations(render);
    std::vector<std::size_t> kept_decorations;
    if (render.view.view.id == view_id_) {
        for (std::size_t d : selection_.decorations) {
            const editor::DrawnDecoration* before = find_decoration(decorations_, d);
            const editor::DrawnDecoration* after = find_decoration(drawn, d);
            if (before && after && before->kind == after->kind && before->name == after->name) {
                kept_decorations.push_back(d);
            }
        }
    }
    view_id_ = render.view.view.id;
    decorations_ = std::move(drawn);
    auto roles = editor::reparent_roles(render);
    attached_ = std::move(roles.attached);
    holders_ = std::move(roles.holders);
    joinable_ = editor::joinable_interfaces(render);
    lines_.clear();
    auto add_line = [this](const auto& r) {
        if (r.implied) {
            return;
        }
        if (ends_.insert_or_assign(r.id, std::pair { r.source.element, r.target.element }).second) {
            lines_.push_back(r.id);
        }
    };
    for (const auto& r : render.view.relationships) {
        add_line(r);
    }
    // A line drawn as connectors is selected, banded and deleted as any line is.
    for (const auto& c : render.view.connectors) {
        add_line(c.relationship);
    }
    editor::Selection kept;
    for (const auto& id : selection_.elements) {
        if (geometry_.nodes.contains(id)) {
            kept.elements.push_back(id);
        }
    }
    for (const auto& id : selection_.relationships) {
        if (route_of(id)) {
            kept.relationships.push_back(id);
        }
    }
    for (const auto& id : selection_.groups) {
        if (drawn_group(id)) {
            kept.groups.push_back(id);
        }
    }
    kept.decorations = std::move(kept_decorations);
    bool changed = kept.elements.size() != selection_.elements.size()
        || kept.relationships.size() != selection_.relationships.size()
        || kept.groups.size() != selection_.groups.size()
        || kept.decorations.size() != selection_.decorations.size();
    selection_ = kept;
    gesture_ = { };
    place_group_points();
    if (changed && callbacks.selected) {
        callbacks.selected(selection_);
    }
    // A step stays selected while the scenario has its row.
    if (step_) {
        const SequenceGeometry* seq = sequence();
        const bool kept_step
            = seq && std::any_of(seq->lines.begin(), seq->lines.end(), [&](const StepLine& l) {
                  return l.kind != StepLine::Kind::Close && l.row == *step_;
              });
        if (!kept_step) {
            pick_step(std::nullopt);
        }
    }
}

void Canvas::clear()
{
    list_.reset();
    bare_.reset();
    background_.reset();
    geometry_ = { };
    fixed_ = false;
    sequence_ = false;
    elements_.clear();
    containers_.clear();
    groups_.clear();
    group_points_.clear();
    decorations_.clear();
    decoration_points_.clear();
    view_id_.clear();
    parent_.clear();
    attached_.clear();
    holders_.clear();
    scope_.reset();
    ends_.clear();
    lines_.clear();
    gesture_ = { };
    step_.reset();
}

void Canvas::set_zoom(double zoom)
{
    const double before = zoom_;
    zoom_ = std::clamp(zoom, kMinZoom, kMaxZoom);
    // A line's reach is in view pixels, so what a corner touches changes with the zoom.
    if (zoom_ != before) {
        place_group_points();
    }
}

double Canvas::fit_zoom(double width, double height) const
{
    // A view pixel to spare: width / list_->width * list_->width can come out an ulp past `width`,
    // and a drawing that much wider than its scroll view gets a scroll bar.
    width -= 1;
    height -= 1;
    if (!list_ || !(list_->width > 0) || !(list_->height > 0) || !(width > 0) || !(height > 0)) {
        return zoom_;
    }
    const double fit = std::min(width / list_->width, height / list_->height);
    return std::isfinite(fit) ? std::clamp(fit, kMinZoom, kMaxZoom) : zoom_;
}

double Canvas::width() const { return list_ ? list_->width * zoom_ : 0; }
double Canvas::height() const { return list_ ? list_->height * zoom_ : 0; }

void Canvas::select(editor::Selection selection)
{
    selection_ = std::move(selection);
    if (callbacks.selected) {
        callbacks.selected(selection_);
    }
    if (step_) {
        pick_step(std::nullopt);
    }
}

void Canvas::pick_step(std::optional<std::size_t> row)
{
    if (step_ == row) {
        return;
    }
    step_ = row;
    if (callbacks.step_selected) {
        callbacks.step_selected(step_);
    }
}

void Canvas::set_selected_step(std::optional<std::size_t> row)
{
    // Only a sequence view's canvas selects steps; a scenario drawn on boxes keeps its selection.
    if (!sequence_) {
        step_ = std::nullopt;
        return;
    }
    step_ = row;
    if (row && !selection_.empty()) {
        selection_ = { };
        if (callbacks.selected) {
            callbacks.selected(selection_);
        }
    }
}

// ── Geometry ──

Point Canvas::to_user(double x, double y) const
{
    if (!list_) {
        return { };
    }
    const auto& r = list_->root;
    return { (x / zoom_ - r.e) / r.a, (y / zoom_ - r.f) / r.d };
}

Point Canvas::to_view(double x, double y) const
{
    if (!list_) {
        return { };
    }
    const auto& r = list_->root;
    return { (x * r.a + r.e) * zoom_, (y * r.d + r.f) * zoom_ };
}

double Canvas::snap(double v) const { return grid_ > 0 ? js_round(v / grid_) * grid_ : v; }

void Canvas::set_grid(double step)
{
    grid_ = std::isfinite(step) && step > 0 ? step : 0;
    split_background();
}

void Canvas::split_background()
{
    bare_.reset();
    if (!list_ || !background_ || grid_ <= 0) {
        return;
    }
    bare_ = list_;
    auto& items = bare_->items;
    // `show()` took the background from the list's first path.
    auto first = std::find_if(
        items.begin(), items.end(), [](const draw::Item& i) { return i.kind == draw::Item::Path; });
    if (first != items.end()) {
        items.erase(first);
    }
}

double Canvas::units_per_pixel() const { return list_ ? 1 / (list_->root.a * zoom_) : 1; }

std::optional<std::string> Canvas::node_at(Point p, bool leaves_only) const
{
    std::optional<std::string> best;
    double best_area = 0;
    bool best_leaf = false;
    for (const auto& id : elements_) {
        const Box* b = geometry_.nodes.find(id);
        if (!b || !inside_turned(*b, rotation_of(id), p)) {
            continue;
        }
        bool leaf = std::find(containers_.begin(), containers_.end(), id) == containers_.end();
        if (leaves_only && !leaf) {
            continue;
        }
        double area = b->area();
        // The smallest leaf, else the smallest container.
        if (!best || (leaf && !best_leaf) || (leaf == best_leaf && area < best_area)) {
            best = id;
            best_area = area;
            best_leaf = leaf;
        }
    }
    return best;
}

std::optional<std::string> Canvas::edge_at(Point p) const
{
    double tolerance = kEdgeTolerance * units_per_pixel();
    // A connector and the short line to it stand for the line they are drawn for.
    auto line = [](const std::string& id) {
        auto connector = connector_of(id);
        return connector ? std::string(connector->first) : id;
    };
    for (const auto& id : geometry_.edges.keys()) {
        const auto& pts = geometry_.edges.find(id)->points;
        for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
            if (p.distance_to_segment(pts[i], pts[i + 1]) <= tolerance) {
                return line(id);
            }
        }
    }
    for (const auto& id : geometry_.nodes.keys()) {
        if (connector_of(id)) {
            const Box& b = *geometry_.nodes.find(id);
            if (p.x >= b.x && p.x <= b.x + b.width && p.y >= b.y && p.y <= b.y + b.height) {
                return line(id);
            }
        }
    }
    return std::nullopt;
}

Canvas::Hit Canvas::hit(Point p) const
{
    // Notes, text and legends are drawn over everything.
    if (const editor::DrawnDecoration* d = decoration_at(p, true)) {
        return { .decoration = d->index };
    }
    auto node = node_at(p, false);
    auto edge = edge_at(p);
    // A line drawn across a container is on top of it: the line wins, a leaf node still wins.
    bool container
        = node && std::find(containers_.begin(), containers_.end(), *node) != containers_.end();
    if (node && edge && !container) {
        edge.reset();
    }
    if (edge) {
        return { .edge = edge };
    }
    if (node && !container) {
        return { .node = node };
    }
    // A group's box and a `box` are under what is drawn in them: of them and a container the
    // smallest wins, a container on a tie, then a group.
    Hit best { .node = node };
    double best_area = node ? geometry_.nodes.find(*node)->area() : 0;
    auto consider = [&](const Box& b, Hit candidate) {
        if ((best.node || best.group || best.decoration) && b.area() >= best_area) {
            return;
        }
        best = std::move(candidate);
        best_area = b.area();
    };
    if (const editor::DrawnGroup* group = group_at(p)) {
        consider(*geometry_.nodes.find(group->node), { .group = group->id });
    }
    if (const editor::DrawnDecoration* box = decoration_at(p, false)) {
        consider(box->box, { .decoration = box->index });
    }
    return best;
}

const editor::DrawnGroup* Canvas::group_at(Point p) const
{
    const editor::DrawnGroup* best = nullptr;
    double best_area = 0;
    for (const auto& g : groups_) {
        const Box* b = geometry_.nodes.find(g.node);
        if (!b || !b->contains(p)) {
            continue;
        }
        const double area = b->area();
        if (!best || area < best_area) {
            best = &g;
            best_area = area;
        }
    }
    return best;
}

const editor::DrawnDecoration* Canvas::decoration_at(Point p, bool front) const
{
    const editor::DrawnDecoration* best = nullptr;
    for (const auto& d : decorations_) {
        if (d.front == front && d.box.contains(p) && (!best || d.box.area() < best->box.area())) {
            best = &d;
        }
    }
    return best;
}

const editor::DrawnDecoration* Canvas::drawn_decoration(std::size_t index) const
{
    return find_decoration(decorations_, index);
}

const Box* Canvas::decoration_box(std::size_t decoration) const
{
    const editor::DrawnDecoration* d = drawn_decoration(decoration);
    return d ? &d->box : nullptr;
}

std::optional<Point> Canvas::decoration_point(std::size_t decoration) const
{
    const editor::DrawnDecoration* d = drawn_decoration(decoration);
    if (!list_ || !d) {
        return std::nullopt;
    }
    const auto i = static_cast<std::size_t>(d - decorations_.data());
    if (i >= decoration_points_.size()) {
        return std::nullopt;
    }
    return to_view(decoration_points_[i].x, decoration_points_[i].y);
}

const editor::DrawnGroup* Canvas::drawn_group(std::string_view id) const
{
    auto it = std::find_if(
        groups_.begin(), groups_.end(), [&](const editor::DrawnGroup& g) { return g.id == id; });
    return it == groups_.end() ? nullptr : &*it;
}

const Box* Canvas::group_box(const std::string& group) const
{
    const editor::DrawnGroup* g = drawn_group(group);
    return g ? geometry_.nodes.find(g->node) : nullptr;
}

std::optional<Point> Canvas::group_point(const std::string& group) const
{
    if (!list_) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < groups_.size() && i < group_points_.size(); ++i) {
        if (groups_[i].id == group) {
            if (!group_points_[i]) {
                return std::nullopt;
            }
            return to_view(group_points_[i]->x, group_points_[i]->y);
        }
    }
    return std::nullopt;
}

void Canvas::place_group_points()
{
    group_points_.clear();
    decoration_points_.clear();
    if (!list_) {
        return;
    }
    // Just inside a corner, where the layout keeps what is in a group or a box clear (its name is
    // at the top left): the first corner nothing drawn over it takes, as a line may cross one.
    auto inner_corner = [](const Box& b, const auto& takes) {
        const double inset = std::min({ 4.0, b.width / 4, b.height / 4 });
        const std::array<Point, 4> corners { { { b.x + inset, b.y + inset },
            { b.x + b.width - inset, b.y + inset },
            { b.x + b.width - inset, b.y + b.height - inset },
            { b.x + inset, b.y + b.height - inset } } };
        auto clear_corner = std::find_if(corners.begin(), corners.end(), takes);
        return clear_corner != corners.end() ? *clear_corner : corners[0];
    };
    group_points_.reserve(groups_.size());
    for (const auto& g : groups_) {
        const Box* b = geometry_.nodes.find(g.node);
        if (!b) {
            group_points_.emplace_back();
            continue;
        }
        group_points_.emplace_back(
            inner_corner(*b, [&](const Point& c) { return hit(c).group == g.id; }));
    }
    // A note, text or legend is on top, so its middle takes it, unless a smaller one covers that;
    // a box is pressed as a group is.
    decoration_points_.reserve(decorations_.size());
    for (const auto& d : decorations_) {
        auto takes = [&](const Point& c) { return hit(c).decoration == d.index; };
        const Point middle = d.box.center();
        decoration_points_.push_back(
            d.front && takes(middle) ? middle : inner_corner(d.box, takes));
    }
}

std::optional<Box> Canvas::handle_box() const
{
    // A sequence view draws steps, not lines: a message is drawn from one lifeline to another.
    if (sequence_ || selection_.elements.size() != 1) {
        return std::nullopt;
    }
    const Box* found = geometry_.nodes.find(selection_.elements[0]);
    if (!found) {
        return std::nullopt;
    }
    // Just off the middle of the right edge, turned with the node, so it stays clear of the corner
    // grips and the rotate handle whatever the turn.
    const Box* b = found;
    Point c = Point { b->x + b->width + 10, b->y + b->height / 2 }.rotated(
        b->center(), rotation_of(selection_.elements[0]));
    return Box { c.x - kHandleRadius, c.y - kHandleRadius, 2 * kHandleRadius, 2 * kHandleRadius };
}

const EdgeRoute* Canvas::reconnectable() const
{
    if (selection_.relationships.size() != 1 || !selection_.elements.empty()
        || !selection_.groups.empty() || !selection_.decorations.empty()) {
        return nullptr;
    }
    const auto& id = selection_.relationships[0];
    if (!ends_.contains(id)) {
        return nullptr;
    }
    const EdgeRoute* route = geometry_.edges.find(id);
    return route && route->points.size() >= 2 ? route : nullptr;
}

std::optional<Box> Canvas::end_box(editor::End end) const
{
    const EdgeRoute* route = reconnectable();
    if (!route) {
        return std::nullopt;
    }
    const Point& p = end == editor::End::Source ? route->points.front() : route->points.back();
    double r = kEndRadius;
    return Box { p.x - r, p.y - r, 2 * r, 2 * r };
}

std::optional<std::string> Canvas::port_at(Point p) const
{
    const double reach = kEdgeTolerance * units_per_pixel();
    const std::string* best = nullptr;
    double best_distance = 0;
    for (const auto& [id, owner] : port_owner_) {
        const Box* b = geometry_.nodes.find(id);
        if (!b) {
            continue;
        }
        const Box grown = b->inflated(reach);
        if (!inside_turned(grown, rotation_of(id), p)) {
            continue;
        }
        const Point c = b->center();
        const double distance = std::hypot(p.x - c.x, p.y - c.y);
        if (!best || distance < best_distance) {
            best = &id;
            best_distance = distance;
        }
    }
    return best ? std::optional<std::string>(*best) : std::nullopt;
}

std::optional<std::string> Canvas::reconnect_target(Point p) const
{
    auto found = ends_.find(gesture_.id);
    if (found == ends_.end()) {
        return std::nullopt;
    }
    const auto& [source, target] = found->second;
    const std::string& moved = gesture_.end == editor::End::Source ? source : target;
    const std::string& other = gesture_.end == editor::End::Source ? target : source;
    auto node = port_at(p);
    if (!node) {
        node = node_at(p, false);
    }
    if (!node) {
        return std::nullopt;
    }
    // A port stands for its owner when it comes to which element a line is on.
    auto owner = [&](std::string_view id) -> std::string_view {
        auto o = port_owner_.find(id);
        return o != port_owner_.end() ? std::string_view(o->second) : id;
    };
    if (*node == moved || *node == owner(moved) || owner(*node) == owner(other)) {
        return std::nullopt;
    }
    return node;
}

std::optional<std::string> Canvas::joinable_at(const std::string& element, Point p) const
{
    // The smallest under the pointer, other than the one dragged (still drawn where it was).
    const std::string* best = nullptr;
    double best_area = 0;
    for (const auto& id : joinable_) {
        if (id == element) {
            continue;
        }
        const Box* b = geometry_.nodes.find(id);
        if (!b || !inside_turned(*b, rotation_of(id), p)) {
            continue;
        }
        const double area = b->area();
        if (!best || area < best_area) {
            best = &id;
            best_area = area;
        }
    }
    return best ? std::optional<std::string>(*best) : std::nullopt;
}

std::optional<std::string> Canvas::reparent_target(const std::string& element, Point p) const
{
    // A box a notation draws for a line (`~…`) is no element of the text.
    if (sequence_ || element.starts_with('~') || !geometry_.nodes.contains(element)
        || port_owner_.contains(element) || geometry_.row_tables.contains(element)
        || attached_.contains(element)) {
        return std::nullopt;
    }
    auto parent = parent_.find(element);
    if (parent == parent_.end()) {
        return std::nullopt;
    }
    const std::optional<std::string>& now = parent->second;
    // The smallest container under the pointer that can take it: not the node itself or one inside
    // it.
    const std::string* best = nullptr;
    double best_area = 0;
    for (const auto& id : holders_) {
        if (is_within(id, element)) {
            continue;
        }
        const Box* b = geometry_.nodes.find(id);
        if (!b || !inside_turned(*b, rotation_of(id), p)) {
            continue;
        }
        const double area = b->area();
        if (!best || area < best_area) {
            best = &id;
            best_area = area;
        }
    }
    if (best) {
        if (now && *now == *best) {
            return std::nullopt;
        }
        return *best;
    }
    // Over no container: out of the one it is drawn in, to the view's scope. A node whose parent
    // the view does not draw is not in a container here, so it stays.
    if (!now || !geometry_.nodes.contains(*now)) {
        return std::nullopt;
    }
    std::string out = scope_.value_or("");
    if (out == *now) {
        return std::nullopt;
    }
    return out;
}

std::optional<Box> Canvas::moved_box() const
{
    if (gesture_.kind != GestureKind::Move) {
        return std::nullopt;
    }
    // On an axis it lines up on, by the guides' shift; otherwise on the grid, with one shown,
    // unless Command/Ctrl is held.
    const GuideSnap& aligned = gesture_.aligned;
    auto place = [&](double v, const std::optional<double>& shift) {
        return shift ? v + *shift : gesture_.loose ? v : snap(v);
    };
    if (gesture_.decoration) {
        // Where it is let go, lined up or on the grid.
        const editor::DrawnDecoration* d = drawn_decoration(*gesture_.decoration);
        if (!d) {
            return std::nullopt;
        }
        const Box& b = d->box;
        return Box { place(b.x + gesture_.current.x - gesture_.start.x, aligned.dx),
            place(b.y + gesture_.current.y - gesture_.start.y, aligned.dy), b.width, b.height };
    }
    const Box* b = geometry_.nodes.find(gesture_.id);
    if (!b) {
        return std::nullopt;
    }
    double x = b->x + gesture_.current.x - gesture_.start.x;
    // A lifeline's head moves sideways only: its place among the others is all a drop changes.
    double y = sequence_ ? b->y : b->y + gesture_.current.y - gesture_.start.y;
    // A drop placed by its neighbours goes where the layout puts it, so only a plain one snaps.
    if (gesture_.freeform && !sequence_) {
        x = place(x, aligned.dx);
        y = place(y, aligned.dy);
    }
    return Box { x, y, b->width, b->height };
}

std::optional<Box> Canvas::dragged_anchor() const
{
    if (gesture_.kind != GestureKind::Move) {
        return std::nullopt;
    }
    const Box* b = nullptr;
    if (gesture_.decoration) {
        const editor::DrawnDecoration* d = drawn_decoration(*gesture_.decoration);
        b = d ? &d->box : nullptr;
    } else {
        b = geometry_.nodes.find(gesture_.id);
    }
    if (!b) {
        return std::nullopt;
    }
    return Box { b->x + gesture_.current.x - gesture_.start.x,
        b->y + gesture_.current.y - gesture_.start.y, b->width, b->height };
}

std::optional<Box> Canvas::dragged_bounds() const
{
    if (gesture_.kind != GestureKind::Move) {
        return std::nullopt;
    }
    const double dx = gesture_.current.x - gesture_.start.x;
    const double dy = gesture_.current.y - gesture_.start.y;
    auto shifted = [&](const Box& b) { return Box { b.x + dx, b.y + dy, b.width, b.height }; };
    if (gesture_.decoration) {
        const editor::DrawnDecoration* d = drawn_decoration(*gesture_.decoration);
        return d ? std::optional<Box>(shifted(d->box)) : std::nullopt;
    }
    if (!grouped()) {
        const Box* b = geometry_.nodes.find(gesture_.id);
        return b ? std::optional<Box>(shifted(b->rotated(rotation_of(gesture_.id)))) : std::nullopt;
    }
    // The box around everything it carries (and a grabbed group's own box).
    std::optional<Box> all;
    auto add = [&](const Box& b) { all = all ? all->united(b) : b; };
    for (const auto& id : gesture_.carried) {
        if (const Box* b = geometry_.nodes.find(id)) {
            add(b->rotated(rotation_of(id)));
        }
    }
    if (gesture_.group) {
        if (const Box* b = geometry_.nodes.find(gesture_.id)) {
            add(*b);
        }
    }
    return all ? std::optional<Box>(shifted(*all)) : std::nullopt;
}

GuideIndex Canvas::guide_index() const
{
    // What moves: the decoration, or the nodes (with what is inside them, whose ids go on from
    // theirs after a '.').
    std::unordered_set<std::string_view> moving;
    if (!gesture_.decoration) {
        if (grouped()) {
            moving.insert(gesture_.carried.begin(), gesture_.carried.end());
        } else {
            moving.insert(gesture_.id);
        }
    }
    auto moves = [&](std::string_view id) {
        for (;;) {
            if (moving.contains(id)) {
                return true;
            }
            const auto dot = id.rfind('.');
            if (dot == std::string_view::npos) {
                return false;
            }
            id = id.substr(0, dot);
        }
    };
    std::vector<Box> targets;
    targets.reserve(elements_.size() + decorations_.size());
    for (const auto& id : elements_) {
        if (moves(id) || attached_.contains(id) || port_owner_.contains(id)
            || id.starts_with('~')) {
            continue;
        }
        if (geometry_.row_tables.contains(id)) {
            continue; // a table's row is drawn as part of its table
        }
        if (const Box* b = geometry_.nodes.find(id)) {
            targets.push_back(b->rotated(rotation_of(id)));
        }
    }
    // Not the dragged decoration, nor one placed by what moves: it goes with them.
    for (const auto& d : decorations_) {
        if (gesture_.decoration && d.index == *gesture_.decoration) {
            continue;
        }
        if (std::any_of(
                d.follows.begin(), d.follows.end(), [&](const auto& id) { return moves(id); })) {
            continue;
        }
        targets.push_back(d.box);
    }
    return GuideIndex(targets);
}

bool Canvas::grouped() const
{
    // A sequence view places one lifeline at a time, by `order`.
    if (sequence_ || gesture_.kind != GestureKind::Move || gesture_.decoration) {
        return false;
    }
    if (gesture_.group) {
        return true;
    }
    if (selection_.elements.size() + selection_.groups.size() < 2) {
        return false;
    }
    const auto& selected = selection_.elements;
    return std::find(selected.begin(), selected.end(), gesture_.id) != selected.end();
}

std::vector<std::string> Canvas::carried() const
{
    std::vector<std::string> out;
    std::unordered_set<std::string_view> seen;
    auto add = [&](const std::string& id) {
        if (geometry_.nodes.contains(id) && seen.insert(id).second) {
            out.push_back(id);
        }
    };
    auto add_group = [&](const std::string& id) {
        if (const editor::DrawnGroup* g = drawn_group(id)) {
            for (const auto& member : g->members) {
                add(member);
            }
        }
    };
    auto has = [](const std::vector<std::string>& in, const std::string& id) {
        return std::find(in.begin(), in.end(), id) != in.end();
    };
    const bool along = gesture_.group ? has(selection_.groups, *gesture_.group)
                                      : has(selection_.elements, gesture_.id);
    if (along) {
        for (const auto& id : selection_.elements) {
            add(id);
        }
        for (const auto& id : selection_.groups) {
            add_group(id);
        }
    }
    if (gesture_.group) {
        add_group(*gesture_.group);
    } else {
        add(gesture_.id);
    }
    return out;
}

std::optional<Box> Canvas::band() const
{
    if (gesture_.kind != GestureKind::Band || !gesture_.moved) {
        return std::nullopt;
    }
    const auto& a = gesture_.start;
    const auto& b = gesture_.current;
    return Box { std::min(a.x, b.x), std::min(a.y, b.y), std::abs(b.x - a.x), std::abs(b.y - a.y) };
}

editor::Selection Canvas::enclosed(Point a, Point b) const
{
    Box area { std::min(a.x, b.x), std::min(a.y, b.y), std::abs(b.x - a.x), std::abs(b.y - a.y) };
    auto in_band = [&](const Point& p) { return area.contains(p); };
    // Both corners in the band, which for a box of negative size is not Box::within.
    auto encloses = [&](const Box& r) {
        return in_band({ r.x, r.y }) && in_band({ r.x + r.width, r.y + r.height });
    };
    editor::Selection out;
    for (const auto& id : elements_) {
        const Box* box = geometry_.nodes.find(id);
        if (!box) {
            continue;
        }
        if (encloses(box->rotated(rotation_of(id)))) {
            out.elements.push_back(id);
        }
    }
    for (const auto& g : groups_) {
        if (const Box* box = geometry_.nodes.find(g.node); box && encloses(*box)) {
            out.groups.push_back(g.id);
        }
    }
    for (const auto& d : decorations_) {
        if (encloses(d.box)) {
            out.decorations.push_back(d.index);
        }
    }
    auto route_within = [&](const EdgeRoute* route) {
        return route && !route->points.empty()
            && std::all_of(route->points.begin(), route->points.end(), in_band);
    };
    for (const auto& entry : ends_) {
        if (const EdgeRoute* route = geometry_.edges.find(entry.first)) {
            if (route_within(route)) {
                out.relationships.push_back(entry.first);
            }
            continue;
        }
        // A line drawn as connectors: each part it has, the short line and the connector, is
        // inside.
        bool any = false, all = true;
        for (ConnectorEnd end : { ConnectorEnd::Source, ConnectorEnd::Target }) {
            const std::string part = connector_id(entry.first, end);
            const Box* box = geometry_.nodes.find(part);
            if (!box) {
                continue;
            }
            any = true;
            all = all && route_within(geometry_.edges.find(part)) && encloses(*box);
        }
        if (any && all) {
            out.relationships.push_back(entry.first);
        }
    }
    return out;
}

double Canvas::rotation_of(const std::string& element) const
{
    const double* d = geometry_.rotations.find(element);
    return d ? *d : 0;
}

std::optional<std::string> Canvas::resizable() const
{
    if (selection_.elements.size() != 1 || !selection_.relationships.empty()
        || !selection_.groups.empty() || !selection_.decorations.empty()) {
        return std::nullopt;
    }
    const auto& id = selection_.elements[0];
    if (!geometry_.nodes.contains(id)) {
        return std::nullopt;
    }
    // A layout sizes containers around their children; only a fixed view takes theirs as written.
    bool container = std::find(containers_.begin(), containers_.end(), id) != containers_.end();
    if (container && !fixed_) {
        return std::nullopt;
    }
    return id;
}

std::optional<std::string> Canvas::rotatable() const
{
    if (sequence_ || selection_.elements.size() != 1 || !selection_.relationships.empty()
        || !selection_.groups.empty() || !selection_.decorations.empty()) {
        return std::nullopt;
    }
    const auto& id = selection_.elements[0];
    if (!geometry_.nodes.contains(id)) {
        return std::nullopt;
    }
    if (std::find(containers_.begin(), containers_.end(), id) != containers_.end()) {
        return std::nullopt;
    }
    return id;
}

std::optional<Point> Canvas::rotate_handle() const
{
    auto id = rotatable();
    if (!id) {
        return std::nullopt;
    }
    const Box& b = *geometry_.nodes.find(*id);
    // Off the top-right corner, diagonally: clear of the corner's drawn resize handle and of lines
    // that come in at the middle of an edge. The two press areas touch at their far corners,
    // outside the drawn circle; `press` tests the corners first, so there a resize wins.
    double reach = kRotateReach * std::max(1.0, units_per_pixel()) / std::sqrt(2.0);
    return Point { b.x + b.width + reach, b.y - reach }.rotated(b.center(), rotation_of(*id));
}

std::optional<double> Canvas::turned() const
{
    if (gesture_.kind != GestureKind::Rotate || !gesture_.moved) {
        return std::nullopt;
    }
    const Box* b = geometry_.nodes.find(gesture_.id);
    if (!b) {
        return std::nullopt;
    }
    Point c = b->center();
    auto angle
        = [&](Point p) { return std::atan2(p.y - c.y, p.x - c.x) * 180 / 3.14159265358979323846; };
    if (gesture_.current.x == c.x && gesture_.current.y == c.y) {
        return std::nullopt;
    }
    // The node turns as far as the pointer turned about its centre since the press.
    double d = std::fmod(
        rotation_of(gesture_.id) + angle(gesture_.current) - angle(gesture_.start), 360);
    if (d > 180) {
        d -= 360;
    }
    if (d <= -180) {
        d += 360;
    }
    double snapped = js_round(d / kSnapStep) * kSnapStep;
    d = std::abs(d - snapped) <= kSnapWithin ? snapped : js_round(d);
    if (d <= -180) {
        d += 360;
    }
    return d == 0 ? 0.0 : d; // no -0
}

std::optional<std::string> Canvas::bendable() const
{
    if (!fixed_ || selection_.relationships.size() != 1 || !selection_.elements.empty()
        || !selection_.groups.empty() || !selection_.decorations.empty()) {
        return std::nullopt;
    }
    const EdgeRoute* route = geometry_.edges.find(selection_.relationships[0]);
    if (!route || route->points.size() < 2) {
        return std::nullopt;
    }
    return selection_.relationships[0];
}

// ── Sequence views ──

const SequenceGeometry* Canvas::sequence() const
{
    return sequence_ && geometry_.sequence ? &*geometry_.sequence : nullptr;
}

std::optional<std::size_t> Canvas::step_at(Point p) const
{
    const SequenceGeometry* seq = sequence();
    if (!seq) {
        return std::nullopt;
    }
    // A thin part (a message's arrow, an edge) is grabbed a few pixels either side.
    const double reach = 2 * units_per_pixel();
    const StepHit* best = nullptr;
    double best_area = 0;
    for (const auto& h : seq->hits) {
        const Box grown = h.box.inflated(reach);
        if (h.line >= seq->lines.size() || !grown.contains(p)) {
            continue;
        }
        const double area = h.box.area();
        if (!best || area < best_area) {
            best = &h;
            best_area = area;
        }
    }
    return best ? std::optional<std::size_t>(best->line) : std::nullopt;
}

std::optional<std::string> Canvas::lifeline_at(Point p) const
{
    const SequenceGeometry* seq = sequence();
    if (!seq) {
        return std::nullopt;
    }
    const double reach = 3 * kEdgeTolerance * units_per_pixel();
    const std::string* best = nullptr;
    double best_distance = 0;
    const std::vector<std::string> ids = seq->lifelines.keys();
    for (const auto& id : ids) {
        const Lifeline& l = *seq->lifelines.find(id);
        const Box* head = geometry_.nodes.find(id);
        const double distance = std::abs(p.x - l.x);
        const bool on_line = distance <= reach && p.y >= l.top - reach && p.y <= l.bottom + reach;
        if (!on_line && !(head && head->contains(p))) {
            continue;
        }
        if (!best || distance < best_distance) {
            best = &id;
            best_distance = distance;
        }
    }
    return best ? std::optional<std::string>(*best) : std::nullopt;
}

std::optional<std::size_t> Canvas::nearest_gap(double y) const
{
    const SequenceGeometry* seq = sequence();
    if (!seq || seq->gaps.empty()) {
        return std::nullopt;
    }
    std::size_t best = 0;
    for (std::size_t g = 1; g < seq->gaps.size(); ++g) {
        if (std::abs(seq->gaps[g] - y) < std::abs(seq->gaps[best] - y)) {
            best = g;
        }
    }
    return best;
}

std::optional<std::size_t> Canvas::move_gap(double y) const
{
    const SequenceGeometry* seq = sequence();
    const std::size_t line = gesture_.line;
    if (!seq || line >= seq->lines.size() || gesture_.movable.size() != seq->gaps.size()) {
        return std::nullopt;
    }
    const StepLine& l = seq->lines[line];
    // Where it is counts too: near there it stays.
    const std::size_t after = l.kind == StepLine::Kind::Open ? l.end + 1 : line + 1;
    std::optional<std::size_t> best;
    for (std::size_t g = 0; g < seq->gaps.size(); ++g) {
        if (g != line && g != after && !gesture_.movable[g]) {
            continue;
        }
        if (!best || std::abs(seq->gaps[g] - y) < std::abs(seq->gaps[*best] - y)) {
            best = g;
        }
    }
    if (best && (*best == line || *best == after)) {
        return std::nullopt;
    }
    return best;
}

std::optional<std::pair<std::size_t, std::size_t>> Canvas::selected_message() const
{
    const SequenceGeometry* seq = sequence();
    if (!seq || !step_) {
        return std::nullopt;
    }
    for (const auto& h : seq->hits) {
        if (h.message && h.line < seq->lines.size() && seq->lines[h.line].row == *step_
            && *h.message < seq->messages.size()) {
            return std::pair { *h.message, h.line };
        }
    }
    return std::nullopt;
}

std::optional<Box> Canvas::message_end_box(editor::End end) const
{
    auto m = selected_message();
    if (!m) {
        return std::nullopt;
    }
    const auto& points = sequence()->messages[m->first].points;
    if (points.empty()) {
        return std::nullopt;
    }
    const Point& p = end == editor::End::Source ? points.front() : points.back();
    const double r = kEndRadius;
    return Box { p.x - r, p.y - r, 2 * r, 2 * r };
}

std::optional<Point> Canvas::step_point(std::size_t line) const
{
    const SequenceGeometry* seq = sequence();
    if (!seq) {
        return std::nullopt;
    }
    for (const auto& h : seq->hits) {
        if (h.line != line) {
            continue;
        }
        // Its middle, or for a message the middle of its arrow, where nothing smaller is drawn.
        Point c = h.box.center();
        if (h.message && *h.message < seq->messages.size()
            && seq->messages[*h.message].points.size() >= 2) {
            const auto& pts = seq->messages[*h.message].points;
            c = { (pts.front().x + pts[1].x) / 2, pts.front().y };
        }
        if (step_at(c) == line) {
            return to_view(c.x, c.y);
        }
    }
    return std::nullopt;
}

std::optional<Point> Canvas::lifeline_point(const std::string& element, std::size_t gap) const
{
    const SequenceGeometry* seq = sequence();
    if (!seq || gap >= seq->gaps.size()) {
        return std::nullopt;
    }
    const Lifeline* l = !element.empty() ? seq->lifelines.find(element)
        : seq->lifelines.empty()         ? nullptr
                                         : &*seq->lifelines.begin();
    if (!l) {
        return std::nullopt;
    }
    return to_view(l->x, seq->gaps[gap]);
}

namespace {

    /// The corners of a box, clockwise from the top left.
    std::vector<Point> corners(const Box& b)
    {
        return { { b.x, b.y }, { b.x + b.width, b.y }, { b.x + b.width, b.y + b.height },
            { b.x, b.y + b.height } };
    }

    /// The part of a route whose inner points are its bend points: all of it, or a `perpendicular`
    /// line's without the stubs the layout adds at its ends, which are not bends. It is the route
    /// as it was routed, before the line was moved aside from lines on its track
    /// (EdgeRoute::routed), so a drag writes the bends the line was given, not where it is drawn.
    std::span<const Point> bendable_part(const EdgeRoute& route)
    {
        const std::span<const Point> all(route.routed.empty() ? route.points : route.routed);
        return route.stubs && all.size() >= 4 ? all.subspan(1, all.size() - 2) : all;
    }

    /// Bend points (the route's inner points), then the middle of each segment.
    std::vector<Point> bend_handles(std::span<const Point> route)
    {
        std::vector<Point> out(route.begin() + 1, route.end() - 1);
        for (std::size_t i = 0; i + 1 < route.size(); ++i) {
            out.push_back({ (route[i].x + route[i + 1].x) / 2, (route[i].y + route[i + 1].y) / 2 });
        }
        return out;
    }

} // namespace

std::optional<Box> Canvas::resized_box() const
{
    if (gesture_.kind != GestureKind::Resize || !gesture_.moved) {
        return std::nullopt;
    }
    const Box* b = geometry_.nodes.find(gesture_.id);
    if (!b) {
        return std::nullopt;
    }
    double degrees = rotation_of(gesture_.id);
    // The opposite corner stays; the held one follows the pointer. On a turned node this happens in
    // the node's own frame: the pointer's move is turned back first.
    Point fixed = corners(*b)[(gesture_.handle + 2) % 4];
    Point held = corners(*b)[gesture_.handle];
    Point delta
        = Point { gesture_.current.x - gesture_.start.x, gesture_.current.y - gesture_.start.y }
              .rotated({ 0, 0 }, -degrees);
    double x = held.x + delta.x;
    double y = held.y + delta.y;
    bool left = gesture_.handle == 0 || gesture_.handle == 3;
    bool top = gesture_.handle == 0 || gesture_.handle == 1;
    if (gesture_.keep_aspect && b->width > 0 && b->height > 0) {
        // Both sides scale by one factor: the larger of the two the pointer asks for, so the box
        // always reaches the pointer, and at least the smallest size. Off the grid's lines, since a
        // grid step rarely keeps a ratio.
        double sx = (left ? fixed.x - x : x - fixed.x) / b->width;
        double sy = (top ? fixed.y - y : y - fixed.y) / b->height;
        double s = std::max({ sx, sy, kMinSize / b->width, kMinSize / b->height });
        x = fixed.x + (left ? -b->width : b->width) * s;
        y = fixed.y + (top ? -b->height : b->height) * s;
    } else if (grid_ > 0) {
        if (fixed_ && degrees == 0) {
            // The corner is written where it is: on a grid point, the nearest one at least the
            // smallest size away from the fixed corner (which may itself be off the grid).
            x = left ? std::min(snap(x), std::floor((fixed.x - kMinSize) / grid_) * grid_)
                     : std::max(snap(x), std::ceil((fixed.x + kMinSize) / grid_) * grid_);
            y = top ? std::min(snap(y), std::floor((fixed.y - kMinSize) / grid_) * grid_)
                    : std::max(snap(y), std::ceil((fixed.y + kMinSize) / grid_) * grid_);
        } else {
            // Only the size is written (a layout places the node), or the corner is turned off the
            // grid's lines: the sides become whole grid steps, at least the smallest size.
            double least = std::ceil(kMinSize / grid_) * grid_;
            double w = std::max(least, snap(left ? fixed.x - x : x - fixed.x));
            double h = std::max(least, snap(top ? fixed.y - y : y - fixed.y));
            x = fixed.x + (left ? -w : w);
            y = fixed.y + (top ? -h : h);
        }
    } else {
        x = left ? std::min(x, fixed.x - kMinSize) : std::max(x, fixed.x + kMinSize);
        y = top ? std::min(y, fixed.y - kMinSize) : std::max(y, fixed.y + kMinSize);
    }
    Box out { std::min(x, fixed.x), std::min(y, fixed.y), std::abs(x - fixed.x),
        std::abs(y - fixed.y) };
    if (degrees != 0) {
        // Turned about its new centre, the box must keep the fixed corner where it is on screen.
        Point was = fixed.rotated(b->center(), degrees);
        Point now = fixed.rotated(out.center(), degrees);
        out.x += was.x - now.x;
        out.y += was.y - now.y;
    }
    return out;
}

std::optional<std::vector<Point>> Canvas::bent_route() const
{
    if (gesture_.kind != GestureKind::Bend || !gesture_.moved) {
        return std::nullopt;
    }
    const EdgeRoute* route = geometry_.edges.find(gesture_.id);
    if (!route) {
        return std::nullopt;
    }
    const std::span<const Point> part = bendable_part(*route);
    std::vector<Point> points(part.begin(), part.end());
    Point at { snap(gesture_.current.x), snap(gesture_.current.y) };
    std::size_t i = gesture_.insert ? gesture_.handle + 1 : gesture_.handle;
    if (gesture_.insert) {
        points.insert(points.begin() + static_cast<std::ptrdiff_t>(i), at);
    } else if (i > 0 && i + 1 < points.size()) {
        points[i] = at;
    } else {
        return std::nullopt;
    }
    // A bend dragged onto the straight line between its neighbours is not a bend any more.
    if (at.distance_to_segment(points[i - 1], points[i + 1]) <= kStraighten * units_per_pixel()) {
        points.erase(points.begin() + static_cast<std::ptrdiff_t>(i));
    }
    return points;
}

std::vector<Point> Canvas::resize_points() const
{
    std::vector<Point> out;
    if (auto id = resizable()) {
        const Box& b = *geometry_.nodes.find(*id);
        for (const auto& c : corners(b)) {
            Point q = c.rotated(b.center(), rotation_of(*id));
            out.push_back(to_view(q.x, q.y));
        }
    }
    return out;
}

std::optional<Point> Canvas::rotate_point() const
{
    auto h = rotate_handle();
    if (!h) {
        return std::nullopt;
    }
    return to_view(h->x, h->y);
}

std::vector<Point> Canvas::bend_points() const
{
    std::vector<Point> out;
    if (auto id = bendable()) {
        for (const auto& p : bend_handles(bendable_part(*geometry_.edges.find(*id)))) {
            out.push_back(to_view(p.x, p.y));
        }
    }
    return out;
}

std::vector<AccessibleItem> Canvas::accessible_items() const
{
    std::vector<AccessibleItem> out;
    if (!list_) {
        return out;
    }
    // A box in diagram units, in view coordinates (the root transform only scales and moves).
    auto in_view = [this](const Box& b) {
        const Point a = to_view(b.x, b.y), c = to_view(b.x + b.width, b.y + b.height);
        return Box { std::min(a.x, c.x), std::min(a.y, c.y), std::abs(c.x - a.x),
            std::abs(c.y - a.y) };
    };
    // A square of side `2 * r` view pixels around a point in view coordinates.
    auto square = [](Point c, double r) { return Box { c.x - r, c.y - r, 2 * r, 2 * r }; };
    // One look-up per item, not a scan of the selection: select-all makes both as long as the view.
    const std::unordered_set<std::string_view> chosen(
        selection_.elements.begin(), selection_.elements.end());
    const std::unordered_set<std::string_view> chosen_lines(
        selection_.relationships.begin(), selection_.relationships.end());
    const std::unordered_set<std::string_view> chosen_groups(
        selection_.groups.begin(), selection_.groups.end());
    const std::unordered_set<std::size_t> chosen_decorations(
        selection_.decorations.begin(), selection_.decorations.end());
    auto add = [&out](AccessibleItem::Kind kind, Box box) -> AccessibleItem& {
        AccessibleItem& item = out.emplace_back();
        item.kind = kind;
        item.bounds = box;
        return item;
    };
    out.reserve(elements_.size() + lines_.size() + groups_.size() + decorations_.size() + 8);
    for (const auto& id : elements_) {
        const Box* b = geometry_.nodes.find(id);
        if (!b) {
            continue;
        }
        AccessibleItem& item
            = add(AccessibleItem::Kind::Element, in_view(b->rotated(rotation_of(id))));
        item.id = id;
        item.name = callbacks.name_of ? callbacks.name_of(id) : std::string();
        if (item.name.empty()) {
            item.name = id;
        }
        item.selected = chosen.contains(id);
    }
    for (const auto& id : lines_) {
        auto at = label_point(id);
        if (!at) {
            continue;
        }
        // A small square on the press point, of the end handles' size at 100% (view pixels here).
        AccessibleItem& item = add(AccessibleItem::Kind::Line, square(*at, kEndRadius));
        item.id = id;
        item.name = callbacks.label_of ? callbacks.label_of(id) : std::string();
        if (item.name.empty()) {
            item.name = id;
        }
        item.selected = chosen_lines.contains(id);
    }
    for (std::size_t i = 0; i < groups_.size() && i < group_points_.size(); ++i) {
        const auto& g = groups_[i];
        if (!group_points_[i]) {
            continue;
        }
        const Point at = to_view(group_points_[i]->x, group_points_[i]->y);
        AccessibleItem& item = add(AccessibleItem::Kind::Group, square(at, kEndRadius));
        item.id = g.id;
        item.name = g.name.empty() ? g.id : g.name;
        item.selected = chosen_groups.contains(g.id);
    }
    for (std::size_t i = 0; i < decorations_.size() && i < decoration_points_.size(); ++i) {
        const auto& d = decorations_[i];
        // Pressed in its middle, its whole box; else (a box behind the nodes, a note under a
        // smaller one) a small square on where it is pressed.
        const Point& point = decoration_points_[i];
        const bool middle = point.x == d.box.center().x && point.y == d.box.center().y;
        const Point at = to_view(point.x, point.y);
        AccessibleItem& item = add(
            AccessibleItem::Kind::Decoration, middle ? in_view(d.box) : square(at, kEndRadius));
        item.id = std::to_string(d.index);
        item.name = d.name;
        item.selected = chosen_decorations.contains(d.index);
    }
    // The handles, as the overlay draws them.
    if (auto h = handle_box()) {
        add(AccessibleItem::Kind::ConnectHandle, in_view(*h));
    }
    const auto grips = resize_points();
    for (std::size_t i = 0; i < grips.size(); ++i) {
        add(AccessibleItem::Kind::Corner, square(grips[i], kGrip)).corner = i;
    }
    if (auto r = rotate_point()) {
        add(AccessibleItem::Kind::RotateHandle, square(*r, kGrip));
    }
    if (auto e = end_box(editor::End::Source)) {
        add(AccessibleItem::Kind::SourceEnd, in_view(*e));
    }
    if (auto e = end_box(editor::End::Target)) {
        add(AccessibleItem::Kind::TargetEnd, in_view(*e));
    }
    return out;
}

std::optional<Point> Canvas::center_of(const std::string& element) const
{
    const Box* b = geometry_.nodes.find(element);
    if (!b || !list_) {
        return std::nullopt;
    }
    const Point c = b->center();
    return to_view(c.x, c.y);
}

std::optional<Point> Canvas::handle_point() const
{
    auto h = handle_box();
    if (!h) {
        return std::nullopt;
    }
    const Point c = h->center();
    return to_view(c.x, c.y);
}

std::optional<Point> Canvas::end_point(editor::End end) const
{
    auto b = end_box(end);
    if (!b) {
        b = message_end_box(end);
    }
    if (!b) {
        return std::nullopt;
    }
    const Point c = b->center();
    return to_view(c.x, c.y);
}

const EdgeRoute* Canvas::route_of(const std::string& relationship) const
{
    if (const EdgeRoute* own = geometry_.edges.find(relationship)) {
        return own;
    }
    if (const EdgeRoute* out
        = geometry_.edges.find(connector_id(relationship, ConnectorEnd::Source))) {
        return out;
    }
    return geometry_.edges.find(connector_id(relationship, ConnectorEnd::Target));
}

std::optional<Point> Canvas::label_point(const std::string& relationship) const
{
    const EdgeRoute* route = route_of(relationship);
    if (!route || route->points.size() < 2 || !list_) {
        return std::nullopt;
    }
    std::size_t i = (route->points.size() - 1) / 2;
    const auto &a = route->points[i], &b = route->points[i + 1];
    return to_view((a.x + b.x) / 2, (a.y + b.y) / 2);
}

// ── Events ──

std::optional<Edit> Canvas::edit_at(Point p) const
{
    Edit edit;
    Box anchor;
    auto [node, e, group, decoration] = hit(p);
    if (node) {
        anchor = *geometry_.nodes.find(*node);
        edit.id = *node;
        edit.value = callbacks.name_of ? callbacks.name_of(*node) : "";
    } else if (e) {
        // A line drawn as connectors is edited at its source's part.
        const EdgeRoute* found = route_of(*e);
        if (!found) {
            return std::nullopt;
        }
        const auto& route = *found;
        if (route.label) {
            anchor = *route.label;
        } else if (route.points.size() >= 2) {
            std::size_t i = (route.points.size() - 1) / 2;
            const auto &a = route.points[i], &b = route.points[i + 1];
            anchor = { (a.x + b.x) / 2 - 40, (a.y + b.y) / 2 - 10, 80, 20 };
        } else {
            return std::nullopt;
        }
        edit.id = *e;
        edit.relationship = true;
        edit.value = callbacks.label_of ? callbacks.label_of(*e) : "";
    } else {
        return std::nullopt;
    }
    auto from = to_view(anchor.x, anchor.y);
    auto to = to_view(anchor.x + anchor.width, anchor.y + anchor.height);
    edit.x = from.x;
    edit.y = from.y;
    edit.width = to.x - from.x;
    edit.height = to.y - from.y;
    return edit;
}

bool Canvas::press(double x, double y, int clicks, Modifiers modifiers, std::optional<Edit>* edit)
{
    if (!list_) {
        return false;
    }
    Point p = to_user(x, y);
    double grip = (kGrip + 2) * std::max(1.0, units_per_pixel());
    auto near = [&](const Point& c) {
        return std::abs(p.x - c.x) <= grip && std::abs(p.y - c.y) <= grip;
    };
    // The resize handle under the press, if any.
    std::optional<std::size_t> corner;
    auto resizing = resizable();
    if (resizing) {
        const Box& b = *geometry_.nodes.find(*resizing);
        auto cs = corners(b);
        for (std::size_t i = 0; i < cs.size() && !corner; ++i) {
            if (near(cs[i].rotated(b.center(), rotation_of(*resizing)))) {
                corner = i;
            }
        }
    }
    if (clicks >= 2) {
        gesture_ = { };
        // A double-click on a resize handle sizes the node to fit its content. Only when its first
        // click took that handle: a double-click on an unselected node renames it, even near a
        // corner. The first click is the last single press, or the one before it when the shell
        // sends the second click as a single press too.
        const CornerPress first
            = std::move(double_click_repeats_press_ ? previous_corner_press_ : corner_press_);
        corner_press_.reset();
        previous_corner_press_.reset();
        if (corner && first && first->first == *resizing && first->second == *corner) {
            if (clicks == 2 && callbacks.fitted) {
                callbacks.fitted(*resizing);
            }
            return false;
        }
        // A third click on a handle it just fitted does nothing either.
        if (corner && clicks > 2) {
            return false;
        }
        if (edit) {
            *edit = edit_at(p);
        }
        return false;
    }
    previous_corner_press_ = std::exchange(corner_press_, std::nullopt);
    if (corner) {
        gesture_ = { GestureKind::Resize, *resizing, p, p, false, std::nullopt, *corner };
        corner_press_.emplace(*resizing, *corner);
        return true;
    }
    if (auto h = rotate_handle(); h && near(*h)) {
        gesture_ = { GestureKind::Rotate, selection_.elements[0], p, p, false, std::nullopt };
        return true;
    }
    if (auto id = bendable()) {
        const auto route = bendable_part(*geometry_.edges.find(*id));
        auto handles = bend_handles(route);
        std::size_t bends = route.size() - 2;
        // Bend points first: a short segment's middle can sit on one. An end of the line wins over
        // the handle that adds a bend, which sits on it on a short stub, as a line to a port
        // starts.
        auto on = [&](editor::End end) {
            auto b = end_box(end);
            return b && b->contains(p);
        };
        const bool on_end = on(editor::End::Source) || on(editor::End::Target);
        for (std::size_t i = 0; i < handles.size(); ++i) {
            if (near(handles[i])) {
                bool insert = i >= bends;
                if (insert && on_end) {
                    break;
                }
                gesture_ = { GestureKind::Bend, *id, p, p, false, std::nullopt,
                    insert ? i - bends : i + 1, insert };
                return true;
            }
        }
    }
    for (auto end : { editor::End::Target, editor::End::Source }) {
        if (auto b = end_box(end); b && b->contains(p)) {
            gesture_ = { GestureKind::Reconnect, selection_.relationships[0], p, p, false,
                std::nullopt };
            gesture_.end = end;
            return true;
        }
    }
    if (auto h = handle_box(); h && h->contains(p)) {
        gesture_ = { GestureKind::Connect, selection_.elements[0], p, p, false, std::nullopt };
        return true;
    }
    if (const SequenceGeometry* seq = sequence();
        seq && !node_at(p, false) && !decoration_at(p, true)) {
        // Past the heads (below): a selected message's ends, then the steps, then the lifelines.
        if (auto m = selected_message()) {
            for (auto end : { editor::End::Target, editor::End::Source }) {
                if (auto b = message_end_box(end); b && b->contains(p)) {
                    gesture_ = { GestureKind::StepEnd, "", p, p, false, std::nullopt };
                    gesture_.end = end;
                    gesture_.line = m->second;
                    return true;
                }
            }
        }
        auto unselect = [&] {
            if (selection_.empty()) {
                return;
            }
            selection_ = { };
            if (callbacks.selected) {
                callbacks.selected(selection_);
            }
        };
        if (auto line = step_at(p)) {
            unselect();
            pick_step(seq->lines[*line].row);
            gesture_ = { GestureKind::StepMove, "", p, p, false, std::nullopt };
            gesture_.line = *line;
            gesture_.movable = movable_step_gaps(seq->lines, *line);
            return true;
        }
        if (auto lifeline = lifeline_at(p)) {
            unselect();
            pick_step(std::nullopt);
            gesture_ = { GestureKind::StepAdd, *lifeline, p, p, false, std::nullopt };
            gesture_.gap = nearest_gap(p.y);
            return true;
        }
    }
    auto [node, edge, group, decoration] = hit(p);
    editor::Selection sel = selection_;
    if (decoration) {
        auto it = std::find(sel.decorations.begin(), sel.decorations.end(), *decoration);
        bool has = it != sel.decorations.end();
        std::optional<editor::Selection> before;
        if (modifiers.shift || modifiers.toggle) {
            before = selection_;
            if (has) {
                sel.decorations.erase(it);
            } else {
                sel.decorations.push_back(*decoration);
            }
            select(sel);
        } else if (!has) {
            select({ { }, { }, { }, { *decoration } });
        }
        bool several = sel.decorations.size() > 1 || !sel.elements.empty()
            || !sel.relationships.empty() || !sel.groups.empty();
        gesture_ = { GestureKind::Press, "", p, p, false, std::nullopt };
        gesture_.decoration = *decoration;
        gesture_.narrow = has && several && !modifiers.shift && !modifiers.toggle;
        // A box drawn around elements does not move: a drag from inside it draws a band instead.
        gesture_.extend = modifiers.shift || modifiers.toggle;
        gesture_.before = std::move(before);
    } else if (group) {
        auto it = std::find(sel.groups.begin(), sel.groups.end(), *group);
        bool has = it != sel.groups.end();
        if (modifiers.shift || modifiers.toggle) {
            if (has) {
                sel.groups.erase(it);
            } else {
                sel.groups.push_back(*group);
            }
            select(sel);
        } else if (!has) {
            select({ { }, { }, { *group } });
        }
        // Looked up after `select`, whose callback may have shown a new render.
        const editor::DrawnGroup* drawn = drawn_group(*group);
        if (!drawn) {
            return true;
        }
        bool several = sel.groups.size() > 1 || !sel.elements.empty() || !sel.relationships.empty()
            || !sel.decorations.empty();
        gesture_ = { GestureKind::Press, drawn->node, p, p, false, std::nullopt };
        gesture_.group = *group;
        gesture_.narrow = has && several && !modifiers.shift && !modifiers.toggle;
    } else if (node) {
        auto it = std::find(sel.elements.begin(), sel.elements.end(), *node);
        bool has = it != sel.elements.end();
        if (modifiers.shift || modifiers.toggle) {
            if (has) {
                sel.elements.erase(it);
            } else {
                sel.elements.push_back(*node);
            }
            select(sel);
        } else if (!has) {
            select({ { *node }, { } });
        }
        bool several = sel.elements.size() > 1 || !sel.relationships.empty() || !sel.groups.empty()
            || !sel.decorations.empty();
        gesture_ = { GestureKind::Press, *node, p, p, false, std::nullopt };
        gesture_.narrow = has && several && !modifiers.shift && !modifiers.toggle;
    } else if (edge) {
        if (modifiers.shift || modifiers.toggle) {
            auto it = std::find(sel.relationships.begin(), sel.relationships.end(), *edge);
            if (it != sel.relationships.end()) {
                sel.relationships.erase(it);
            } else {
                sel.relationships.push_back(*edge);
            }
        } else {
            sel = { { }, { *edge } };
        }
        select(sel);
    } else {
        // Empty canvas: a click clears the selection, a drag draws a band (with Shift or
        // Command/Ctrl, the band adds to what is selected).
        bool extend = modifiers.shift || modifiers.toggle;
        if (!extend) {
            select({ });
        }
        gesture_ = { GestureKind::Band, "", p, p, false, std::nullopt };
        gesture_.extend = extend;
    }
    return true;
}

bool Canvas::drag(double x, double y, Modifiers modifiers)
{
    Point p = to_user(x, y);
    if (gesture_.kind == GestureKind::Press || gesture_.kind == GestureKind::Move) {
        // A box drawn around elements goes with them: a drag from inside it draws a band, as on
        // empty canvas.
        if (gesture_.decoration) {
            const editor::DrawnDecoration* d = drawn_decoration(*gesture_.decoration);
            if (!d) {
                return false;
            }
            if (!d->movable) {
                if (std::hypot(p.x - gesture_.start.x, p.y - gesture_.start.y)
                    < kDragThreshold * units_per_pixel()) {
                    return false;
                }
                const bool extend = gesture_.extend;
                const Point start = gesture_.start;
                // The press toggled the box; a band adds only what it encloses, as from empty
                // canvas. (Selected before the band is set up, as a press does: the callback may
                // show a render.)
                if (gesture_.before) {
                    select(std::move(*gesture_.before));
                }
                gesture_ = { GestureKind::Band, "", start, p, false, std::nullopt };
                gesture_.moved = true;
                gesture_.extend = extend;
                return true;
            }
        }
        if (gesture_.kind == GestureKind::Press
            && std::hypot(p.x - gesture_.start.x, p.y - gesture_.start.y)
                < kDragThreshold * units_per_pixel()) {
            return false;
        }
        if (gesture_.kind == GestureKind::Press) {
            gesture_.kind = GestureKind::Move;
            // Worked out once as the drag starts, not at every repaint; a selection set during the
            // drag does not change what it carries.
            if (grouped()) {
                gesture_.carried = carried();
            }
        }
        gesture_.current = p;
        // A plain drop stays where it is let go; Option/Alt asks for a placement by the neighbours.
        // A group always lands where it is let go: its nodes keep their places relative to each
        // other.
        gesture_.freeform = !modifiers.snap || grouped();
        // A ball or a socket over another one joins it, rather than going into a container.
        gesture_.join = !grouped() && !gesture_.decoration && callbacks.joined
            && joinable_.contains(gesture_.id);
        if (gesture_.join) {
            gesture_.target = joinable_at(gesture_.id, p);
            gesture_.join = gesture_.target.has_value();
        }
        if (!gesture_.join) {
            gesture_.target = grouped() || gesture_.decoration || !callbacks.reparented
                ? std::nullopt
                : reparent_target(gesture_.id, p);
        }
        // A plain drop lines up with its neighbours, unless Command/Ctrl is held or it joins an
        // interface. A lifeline's head goes by its order, not by where it is let go.
        gesture_.aligned = { };
        gesture_.loose = modifiers.toggle;
        if (guides_ && !gesture_.join && gesture_.freeform && !sequence_ && !modifiers.toggle) {
            if (!gesture_.guide_index) {
                gesture_.guide_index = guide_index();
            }
            if (auto bounds = dragged_bounds()) {
                GuideSnap& aligned = gesture_.aligned;
                aligned = gesture_.guide_index->shift(*bounds, kGuideReach * units_per_pixel());
                const bool vertical = aligned.dx.has_value(), horizontal = aligned.dy.has_value();
                if (vertical || horizontal) {
                    Box landed { bounds->x + aligned.dx.value_or(0),
                        bounds->y + aligned.dy.value_or(0), bounds->width, bounds->height };
                    // On an axis with no guide the drop goes on the grid, which moves the guides of
                    // the other axis along it: they are drawn where the box lands.
                    if (vertical != horizontal && grid_ > 0) {
                        if (auto placed = moved_box(), raw = dragged_anchor(); placed && raw) {
                            landed = { bounds->x + placed->x - raw->x,
                                bounds->y + placed->y - raw->y, bounds->width, bounds->height };
                        }
                    }
                    aligned.guides = gesture_.guide_index->guides(landed, vertical, horizontal);
                }
            }
        }
        return true;
    }
    if (gesture_.kind == GestureKind::Band) {
        if (!gesture_.moved
            && std::hypot(p.x - gesture_.start.x, p.y - gesture_.start.y)
                < kDragThreshold * units_per_pixel()) {
            return false;
        }
        gesture_.moved = true;
        gesture_.current = p;
        return true;
    }
    if (gesture_.kind == GestureKind::Resize || gesture_.kind == GestureKind::Bend
        || gesture_.kind == GestureKind::Rotate) {
        if (!gesture_.moved
            && std::hypot(p.x - gesture_.start.x, p.y - gesture_.start.y)
                < kDragThreshold * units_per_pixel()) {
            return false;
        }
        gesture_.moved = true;
        gesture_.current = p;
        if (gesture_.kind == GestureKind::Resize) {
            gesture_.keep_aspect = modifiers.shift;
        }
        return true;
    }
    if (gesture_.kind == GestureKind::Connect) {
        gesture_.current = p;
        auto target = node_at(p, true);
        gesture_.target = target && *target != gesture_.id ? target : std::nullopt;
        return true;
    }
    if (gesture_.kind == GestureKind::StepMove || gesture_.kind == GestureKind::StepAdd
        || gesture_.kind == GestureKind::StepEnd) {
        if (!gesture_.moved
            && std::hypot(p.x - gesture_.start.x, p.y - gesture_.start.y)
                < kDragThreshold * units_per_pixel()) {
            return false;
        }
        gesture_.moved = true;
        gesture_.current = p;
        if (gesture_.kind == GestureKind::StepMove) {
            gesture_.gap = move_gap(p.y);
        } else {
            auto target = lifeline_at(p);
            gesture_.target = gesture_.kind == GestureKind::StepAdd && target == gesture_.id
                ? std::nullopt
                : target;
        }
        return true;
    }
    if (gesture_.kind == GestureKind::Reconnect) {
        // As for a bend: a click on an end handle is no drop on what lies under it (a port beside
        // it).
        if (!gesture_.moved
            && std::hypot(p.x - gesture_.start.x, p.y - gesture_.start.y)
                < kDragThreshold * units_per_pixel()) {
            return false;
        }
        gesture_.moved = true;
        gesture_.current = p;
        gesture_.target = reconnect_target(p);
        return true;
    }
    return false;
}

bool Canvas::release(double x, double y, Modifiers modifiers)
{
    if (gesture_.kind == GestureKind::Idle) {
        return false;
    }
    // A move drops as its preview last showed it: Option/Alt let go a moment before the button
    // does not change what is written.
    Modifiers at_release = modifiers;
    if (gesture_.kind == GestureKind::Move) {
        at_release.snap = !gesture_.freeform;
        at_release.toggle = gesture_.loose;
    }
    // Likewise a resize writes the proportions its preview last showed, Shift or not at the end.
    if (gesture_.kind == GestureKind::Resize && gesture_.moved) {
        at_release.shift = gesture_.keep_aspect;
    }
    drag(x, y, at_release);
    std::vector<std::string> members = std::move(gesture_.carried);
    gesture_.guide_index.reset(); // not copied: nothing after the drop needs it
    Gesture g = gesture_;
    auto moved = moved_box();
    auto resized = resized_box();
    auto bent = bent_route();
    auto turn = turned();
    bool group = grouped();
    gesture_ = { };
    if (g.kind == GestureKind::Move && moved && g.decoration) {
        const editor::DrawnDecoration* d = drawn_decoration(*g.decoration);
        if (d && (moved->x != d->box.x || moved->y != d->box.y) && callbacks.decoration_moved) {
            callbacks.decoration_moved(*g.decoration, { moved->x, moved->y });
        }
    } else if (g.kind == GestureKind::Move && moved && group) {
        const Box* from = geometry_.nodes.find(g.id);
        Point offset { moved->x - from->x, moved->y - from->y };
        // Worked out before the gesture ends; a copy, as applying the move renders the view again,
        // which can change the selection.
        if ((offset.x != 0 || offset.y != 0) && callbacks.moved && !members.empty()) {
            callbacks.moved(members, offset);
        }
    } else if (g.kind == GestureKind::Move && moved && g.join && g.target) {
        callbacks.joined(g.id, *g.target);
    } else if (g.kind == GestureKind::Move && moved && g.target) {
        if (callbacks.reparented) {
            callbacks.reparented(g.id, *g.target, *moved, g.freeform);
        }
    } else if (g.kind == GestureKind::Move && moved) {
        if (callbacks.dropped) {
            callbacks.dropped(g.id, *moved, g.freeform);
        }
    } else if (g.kind == GestureKind::Press && g.narrow) {
        if (g.decoration) {
            select({ { }, { }, { }, { *g.decoration } });
        } else if (g.group) {
            select({ { }, { }, { *g.group } });
        } else {
            select({ { g.id }, { } });
        }
    } else if (g.kind == GestureKind::Band) {
        if (!g.moved) {
            return true;
        }
        editor::Selection add = enclosed(g.start, g.current);
        select(g.extend ? merged(selection_, std::move(add)) : std::move(add));
    } else if (resized) {
        // A click straight after a resize is not the start of a double-click that would undo it.
        corner_press_.reset();
        previous_corner_press_.reset();
        if (callbacks.resized) {
            callbacks.resized(g.id, *resized);
        }
    } else if (turn) {
        if (callbacks.rotated && *turn != rotation_of(g.id)) {
            callbacks.rotated(g.id, *turn);
        }
    } else if (bent) {
        if (callbacks.rerouted) {
            callbacks.rerouted(g.id, std::vector<Point>(bent->begin() + 1, bent->end() - 1));
        }
    } else if (g.kind == GestureKind::Connect && g.target) {
        if (callbacks.connected) {
            callbacks.connected(g.id, *g.target);
        }
    } else if (g.kind == GestureKind::Reconnect && g.moved && g.target) {
        if (callbacks.reconnected) {
            callbacks.reconnected(g.id, g.end, *g.target);
        }
    } else if (g.kind == GestureKind::StepMove && g.moved && g.gap) {
        if (callbacks.stepped) {
            callbacks.stepped({ editor::StepGesture::Kind::Move, g.line, *g.gap });
        }
    } else if (g.kind == GestureKind::StepAdd && g.moved && g.target && g.gap) {
        editor::StepGesture add { editor::StepGesture::Kind::Add };
        add.gap = *g.gap;
        add.from = g.id;
        add.to = *g.target;
        if (callbacks.stepped) {
            callbacks.stepped(add);
        }
    } else if (g.kind == GestureKind::StepEnd && g.moved && g.target) {
        const SequenceGeometry* seq = sequence();
        if (seq && g.line < seq->lines.size() && callbacks.stepped) {
            editor::StepGesture end { editor::StepGesture::Kind::Reconnect };
            end.row = seq->lines[g.line].row;
            end.source_end = g.end == editor::End::Source;
            end.to = *g.target;
            callbacks.stepped(end);
        }
    }
    return true;
}

bool Canvas::escape()
{
    gesture_ = { };
    select({ }); // clears the step too
    return true;
}

bool Canvas::select_all()
{
    if (!list_) {
        return false;
    }
    editor::Selection all;
    for (const auto& id : elements_) {
        if (geometry_.nodes.contains(id)) {
            all.elements.push_back(id);
        }
    }
    for (const auto& entry : ends_) {
        if (route_of(entry.first)) {
            all.relationships.push_back(entry.first);
        }
    }
    for (const auto& g : groups_) {
        all.groups.push_back(g.id);
    }
    for (const auto& d : decorations_) {
        all.decorations.push_back(d.index);
    }
    gesture_ = { };
    select(std::move(all));
    return true;
}

bool Canvas::delete_selection()
{
    if (step_ && sequence()) {
        const std::size_t row = *step_;
        pick_step(std::nullopt);
        if (callbacks.stepped) {
            callbacks.stepped({ editor::StepGesture::Kind::Remove, 0, 0, row });
        }
        return true;
    }
    if (selection_.empty()) {
        return false;
    }
    editor::Selection sel = selection_;
    select({ });
    if (callbacks.deleted) {
        callbacks.deleted(sel);
    }
    return true;
}

void Canvas::commit_edit(const Edit& edit, const std::string& text)
{
    std::string t = trim_ascii_space(normalize_line_breaks(text));
    if (t == edit.value) {
        return;
    }
    if (!edit.relationship) {
        if (!t.empty() && callbacks.renamed) {
            callbacks.renamed(edit.id, t);
        }
    } else if (callbacks.relabelled) {
        callbacks.relabelled(edit.id, t.empty() ? std::nullopt : std::optional(t));
    }
}

// ── Backdrop ──

draw::DisplayList Canvas::backdrop(double width, double height) const
{
    draw::DisplayList out;
    if (!list_ || grid_ <= 0) {
        return out;
    }
    out.width = list_->width;
    out.height = list_->height;
    out.root = list_->root;
    Point from = to_user(0, 0), to = to_user(width, height);
    if (background_) {
        // The drawing's background spreads over the whole area, so the grid looks the same past the
        // drawing's edges as on it.
        draw::Item page = *background_;
        double x0 = from.x, y0 = from.y, x1 = to.x, y1 = to.y;
        for (const auto& seg : page.path) {
            int points = seg.op == draw::Segment::Close ? 0
                : seg.op == draw::Segment::Cubic        ? 3
                                                        : 1;
            for (int i = 0; i < points; ++i) {
                x0 = std::min(x0, seg.p[i].x), y0 = std::min(y0, seg.p[i].y);
                x1 = std::max(x1, seg.p[i].x), y1 = std::max(y1, seg.p[i].y);
            }
        }
        using S = draw::Segment;
        page.path = { S { S::Move, { { x0, y0 } } }, S { S::Line, { { x1, y0 } } },
            S { S::Line, { { x1, y1 } } }, S { S::Line, { { x0, y1 } } }, S { S::Close, { } } };
        out.items.push_back(std::move(page));
    }
    // Lines a pixel wide, every step where they are at least 8 pixels apart, darker every fifth
    // step; zoomed far out only the darker ones stay, or none.
    constexpr int kMajor = 5;
    constexpr double kMinGap = 8;
    constexpr double kMaxLines = 100000; ///< more than any screen holds at kMinGap pixels apart
    double px = units_per_pixel();
    double step = grid_ / px >= kMinGap  ? grid_
        : grid_ * kMajor / px >= kMinGap ? grid_ * kMajor
                                         : 0;
    if (step == 0) {
        return out;
    }
    // On a dark background the lines are light. A translucent background is seen over the shells'
    // canvas, which is near white (#f8fafc in all three).
    bool dark = false;
    if (background_) {
        const auto& c = *background_->paint.fill;
        double alpha = std::clamp(background_->paint.fill_alpha, 0.0, 1.0);
        dark = (0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b) * alpha + (1 - alpha) < 0.5;
    }
    draw::Rgb ink = dark ? draw::Rgb { 1, 1, 1 } : draw::Rgb { 0.392, 0.455, 0.545 }; // #64748b
    std::vector<draw::Segment> minor, major;
    auto line = [&](double v, bool vertical) {
        bool strong = std::fmod(std::abs(js_round(v / grid_)), kMajor) == 0;
        auto& path = strong ? major : minor;
        if (vertical) {
            path.push_back({ draw::Segment::Move, { { v, from.y } } });
            path.push_back({ draw::Segment::Line, { { v, to.y } } });
        } else {
            path.push_back({ draw::Segment::Move, { { from.x, v } } });
            path.push_back({ draw::Segment::Line, { { to.x, v } } });
        }
    };
    // Lines are counted by an integer index, not by adding `step`: far from the origin `x += step`
    // can leave `x` unchanged (its ulp is larger than the step) and never end, and it drifts on
    // fractional steps. Past 2^53 steps from the origin consecutive indices are no longer distinct
    // doubles, so lines would repeat: nothing is drawn there. At least kMinGap pixels apart, the
    // area holds far fewer than kMaxLines.
    auto lines = [&](double lo, double hi, bool vertical) {
        constexpr double kExact = 0x1p53;
        double first = std::ceil(lo / step), last = std::floor(hi / step);
        if (!std::isfinite(first) || !std::isfinite(last) || last < first
            || last - first > kMaxLines || std::max(std::abs(first), std::abs(last)) > kExact) {
            return;
        }
        auto count = static_cast<std::int64_t>(last - first);
        for (std::int64_t i = 0; i <= count; ++i) {
            line((first + static_cast<double>(i)) * step, vertical);
        }
    };
    lines(from.x, to.x, true);
    lines(from.y, to.y, false);
    for (auto* path : { &minor, &major }) {
        if (path->empty()) {
            continue;
        }
        draw::Item item;
        item.kind = draw::Item::Path;
        item.path = std::move(*path);
        item.paint.stroke = ink;
        item.paint.stroke_width = px;
        item.paint.stroke_alpha = (path == &major ? 0.28 : 0.14) * (dark ? 0.6 : 1);
        out.items.push_back(std::move(item));
    }
    return out;
}

// ── Overlay ──

draw::DisplayList Canvas::overlay() const
{
    draw::DisplayList out;
    if (!list_) {
        return out;
    }
    out.width = list_->width;
    out.height = list_->height;
    out.root = list_->root;
    // What is selected, and what a band being dragged would select.
    auto area = band();
    std::optional<editor::Selection> banded;
    if (area) {
        editor::Selection add = enclosed(gesture_.start, gesture_.current);
        banded = gesture_.extend ? merged(selection_, std::move(add)) : std::move(add);
    }
    const editor::Selection& shown = banded ? *banded : selection_;
    // Each line's highlight follows the line as drawn, a curve included, not just its bends.
    const auto lines = drawn_lines(*list_, shown.relationships);
    for (const auto& id : shown.relationships) {
        if (const EdgeRoute* route = geometry_.edges.find(id)) {
            auto drawn = lines.find(id);
            if (drawn != lines.end() && drawn->second && *drawn->second
                && runs_along(**drawn->second, route->points)) {
                out.items.push_back(stroke(**drawn->second, 4, 0.45));
            } else if (!route->points.empty()) {
                out.items.push_back(stroke(polyline(route->points), 4, 0.45));
            }
            continue; // drawn whole, so it has no connectors
        }
        // A line drawn as connectors: the short lines and the connectors.
        for (ConnectorEnd end : { ConnectorEnd::Source, ConnectorEnd::Target }) {
            const std::string part = connector_id(id, end);
            if (const EdgeRoute* route = geometry_.edges.find(part);
                route && !route->points.empty()) {
                out.items.push_back(stroke(polyline(route->points), 4, 0.45));
            }
            if (const Box* b = geometry_.nodes.find(part)) {
                out.items.push_back(
                    stroke(rounded_rect(b->x - 3, b->y - 3, b->width + 6, b->height + 6,
                               std::min(b->width, b->height) / 2 + 3),
                        2, 0.45));
            }
        }
    }
    for (const auto& id : shown.groups) {
        if (const Box* b = group_box(id)) {
            out.items.push_back(stroke(
                rounded_rect(b->x - 4, b->y - 4, b->width + 8, b->height + 8, 8), 2, 1, { 5, 3 }));
        }
    }
    for (std::size_t index : shown.decorations) {
        if (const Box* b = decoration_box(index)) {
            out.items.push_back(stroke(
                rounded_rect(b->x - 4, b->y - 4, b->width + 8, b->height + 8, 8), 2, 1, { 5, 3 }));
        }
    }
    for (const auto& id : shown.elements) {
        if (const Box* b = geometry_.nodes.find(id)) {
            // While it turns, the outline turns with the pointer.
            double degrees = gesture_.kind == GestureKind::Rotate && gesture_.id == id && turned()
                ? *turned()
                : rotation_of(id);
            out.items.push_back(
                stroke(turn_path(rounded_rect(b->x - 4, b->y - 4, b->width + 8, b->height + 8, 8),
                           b->center(), degrees),
                    2, 1, { 5, 3 }));
        }
    }
    auto ghost = [&](const Box& b, double degrees = 0) {
        out.items.push_back(
            stroke(turn_path(rounded_rect(b.x, b.y, b.width, b.height, 6), b.center(), degrees),
                1.5, 1, { 4, 3 }, kAccent, 0.12));
    };
    if (area) {
        out.items.push_back(stroke(rounded_rect(area->x, area->y, area->width, area->height, 0), 1,
            0.8, { }, kAccent, 0.08));
    }
    if (auto box = moved_box(); box && gesture_.decoration) {
        ghost(*box);
    } else if (box && grouped()) {
        // The whole group, each node offset as the grabbed one is.
        const Box& from = *geometry_.nodes.find(gesture_.id);
        double dx = box->x - from.x, dy = box->y - from.y;
        std::size_t drawn = 0;
        for (const auto& id : gesture_.carried) {
            if (const Box* b = geometry_.nodes.find(id)) {
                ghost({ b->x + dx, b->y + dy, b->width, b->height }, rotation_of(id));
                ++drawn;
            }
        }
        if (gesture_.group) {
            ghost(*box);
        }
        draw::Item label;
        label.kind = draw::Item::Label;
        label.text = { std::to_string(drawn) + " elements", box->x, box->y - 10, "start", "",
            "system-ui", 12, true, { 0.114, 0.306, 0.847 }, 1 };
        out.items.push_back(std::move(label));
    } else if (box && gesture_.target) {
        // Into a container, outlined; or out of the one it is in.
        ghost(*box, rotation_of(gesture_.id));
        auto name
            = [&](const std::string& id) { return callbacks.name_of ? callbacks.name_of(id) : id; };
        std::string text;
        if (const Box* into
            = gesture_.target->empty() ? nullptr : geometry_.nodes.find(*gesture_.target)) {
            out.items.push_back(
                stroke(rounded_rect(into->x - 3, into->y - 3, into->width + 6, into->height + 6, 8),
                    2.5, 1, { }, kAccent, 0.06));
            text = (gesture_.join ? "join " : "into ") + name(*gesture_.target);
        } else if (auto from = parent_.find(gesture_.id); from != parent_.end() && from->second) {
            text = "out of " + name(*from->second);
        }
        draw::Item label;
        label.kind = draw::Item::Label;
        label.text = { std::move(text), box->x, box->y - 10, "start", "", "system-ui", 12, true,
            { 0.114, 0.306, 0.847 }, 1 };
        out.items.push_back(std::move(label));
    } else if (box) {
        ghost(*box, rotation_of(gesture_.id));
        if (callbacks.preview_drop) {
            if (auto hint = callbacks.preview_drop(gesture_.id, *box, gesture_.freeform)) {
                auto name = [&](const std::string& id) {
                    return callbacks.name_of ? callbacks.name_of(id) : id;
                };
                draw::Item label;
                label.kind = draw::Item::Label;
                label.text = { describe_hint(*hint, name), box->x, box->y - 10, "start", "",
                    "system-ui", 12, true, { 0.114, 0.306, 0.847 }, 1 };
                out.items.push_back(std::move(label));
            }
        }
    } else if (gesture_.kind == GestureKind::Connect) {
        if (const Box* from = geometry_.nodes.find(gesture_.id)) {
            out.items.push_back(stroke(
                polyline({ Point { from->x + from->width, from->y + from->height / 2 }.rotated(
                               from->center(), rotation_of(gesture_.id)),
                    { gesture_.current.x, gesture_.current.y } }),
                1.5, 1, { 4, 3 }));
        }
        if (gesture_.target) {
            if (const Box* target = geometry_.nodes.find(*gesture_.target)) {
                ghost(*target);
            }
        }
    } else if (gesture_.kind == GestureKind::Reconnect) {
        // The line as it would be: from the end that stays to the pointer.
        if (const EdgeRoute* route = reconnectable()) {
            const Point& fixed = gesture_.end == editor::End::Source ? route->points.back()
                                                                     : route->points.front();
            out.items.push_back(stroke(
                polyline({ fixed, { gesture_.current.x, gesture_.current.y } }), 1.5, 1, { 4, 3 }));
        }
        if (gesture_.target) {
            if (const Box* target = geometry_.nodes.find(*gesture_.target)) {
                ghost(*target);
            }
        }
    }
    // The lines the dragged box shares with others, a hairline past each end, with a cross where
    // each box meets it.
    if (gesture_.kind == GestureKind::Move && !gesture_.aligned.guides.empty()) {
        const double px = units_per_pixel();
        const double r = kGuideMark * px;
        for (const Guide& g : gesture_.aligned.guides) {
            // The line and its crosses, as one path.
            const double from = g.from - kGuideOverhang * px, to = g.to + kGuideOverhang * px;
            std::vector<draw::Segment> path;
            path.reserve(2 + g.marks.size() * 4);
            path.push_back({ draw::Segment::Move,
                { g.vertical ? Point { g.at, from } : Point { from, g.at } } });
            path.push_back(
                { draw::Segment::Line, { g.vertical ? Point { g.at, to } : Point { to, g.at } } });
            for (const Point& m : g.marks) {
                path.push_back({ draw::Segment::Move, { { m.x - r, m.y - r } } });
                path.push_back({ draw::Segment::Line, { { m.x + r, m.y + r } } });
                path.push_back({ draw::Segment::Move, { { m.x - r, m.y + r } } });
                path.push_back({ draw::Segment::Line, { { m.x + r, m.y - r } } });
            }
            draw::Item item = stroke(std::move(path), px, 1);
            item.paint.stroke = kGuide;
            item.paint.cap = draw::LineCap::Butt;
            out.items.push_back(std::move(item));
        }
    }
    if (const SequenceGeometry* seq = sequence()) {
        // The selected step's parts, outlined.
        if (step_) {
            for (const auto& h : seq->hits) {
                if (h.line < seq->lines.size() && seq->lines[h.line].row == *step_) {
                    out.items.push_back(stroke(rounded_rect(h.box.x - 3, h.box.y - 3,
                                                   h.box.width + 6, h.box.height + 6, 4),
                        2, 1, { 5, 3 }));
                }
            }
        }
        auto lifeline_mark = [&](const std::string& id) {
            if (const Lifeline* l = seq->lifelines.find(id)) {
                out.items.push_back(
                    stroke(rounded_rect(l->x - 5, l->top, 10, l->bottom - l->top, 5), 1.5, 1, { },
                        kAccent, 0.12));
            }
        };
        auto across = [&](double y) {
            out.items.push_back(stroke(polyline({ { seq->left, y }, { seq->right, y } }), 2.5, 1));
        };
        if (gesture_.kind == GestureKind::StepMove && gesture_.moved) {
            // The step follows the pointer up or down; the line marks where it would go.
            const double dy = gesture_.current.y - gesture_.start.y;
            for (const auto& h : seq->hits) {
                if (h.line == gesture_.line) {
                    ghost({ h.box.x, h.box.y + dy, h.box.width, h.box.height });
                }
            }
            if (gesture_.gap && *gesture_.gap < seq->gaps.size()) {
                across(seq->gaps[*gesture_.gap]);
            }
        } else if (gesture_.kind == GestureKind::StepAdd && gesture_.moved && gesture_.gap) {
            const Lifeline* from = seq->lifelines.find(gesture_.id);
            const double y = seq->gaps[*gesture_.gap];
            if (from) {
                out.items.push_back(stroke(
                    polyline({ { from->x, y }, { gesture_.current.x, y } }), 1.5, 1, { 4, 3 }));
            }
            if (gesture_.target) {
                lifeline_mark(*gesture_.target);
            }
        } else if (gesture_.kind == GestureKind::StepEnd && gesture_.moved) {
            if (auto m = selected_message()) {
                const auto& pts = seq->messages[m->first].points;
                const Point& fixed = gesture_.end == editor::End::Source ? pts.back() : pts.front();
                out.items.push_back(
                    stroke(polyline({ fixed, { gesture_.current.x, fixed.y } }), 1.5, 1, { 4, 3 }));
            }
            if (gesture_.target) {
                lifeline_mark(*gesture_.target);
            }
        } else {
            for (auto end : { editor::End::Source, editor::End::Target }) {
                if (auto b = message_end_box(end)) {
                    out.items.push_back(stroke(ellipse(*b), 2, 1, { }, draw::Rgb { 1, 1, 1 }, 1));
                }
            }
        }
    }
    if (auto box = resized_box()) {
        ghost(*box, rotation_of(gesture_.id));
        draw::Item label;
        label.kind = draw::Item::Label;
        std::string size = js_number_string(js_round(box->width)) + " \u00d7 "
            + js_number_string(js_round(box->height));
        label.text = { "size " + size, box->x, box->y - 10, "start", "", "system-ui", 12, true,
            { 0.114, 0.306, 0.847 }, 1 };
        out.items.push_back(std::move(label));
    }
    if (auto degrees = turned()) {
        if (const Box* b = geometry_.nodes.find(gesture_.id)) {
            ghost(*b, *degrees);
            draw::Item label;
            label.kind = draw::Item::Label;
            Box bounds = b->rotated(*degrees);
            label.text = { js_number_string(*degrees) + "\u00b0", bounds.x, bounds.y - 10, "start",
                "", "system-ui", 12, true, { 0.114, 0.306, 0.847 }, 1 };
            out.items.push_back(std::move(label));
        }
    }
    if (auto route = bent_route()) {
        // A `perpendicular` line's stubs are drawn with it, as the layout will add them again.
        if (const EdgeRoute* was = geometry_.edges.find(gesture_.id);
            was && was->stubs && was->points.size() >= 4) {
            const auto& ends = was->routed.empty() ? was->points : was->routed; // as bendable_part
            route->insert(route->begin(), ends.front());
            route->push_back(ends.back());
        }
        out.items.push_back(stroke(polyline(*route), 1.5, 1, { 4, 3 }));
    }
    bool busy = gesture_.kind == GestureKind::Move || gesture_.kind == GestureKind::Resize
        || gesture_.kind == GestureKind::Bend || gesture_.kind == GestureKind::Rotate || area;
    if (auto h = handle_box(); h && !busy) {
        out.items.push_back(stroke(ellipse(*h), 2, 1, { }, draw::Rgb { 1, 1, 1 }, 1));
    }
    if (auto id = resizable(); id && !busy) {
        const Box& b = *geometry_.nodes.find(*id);
        double degrees = rotation_of(*id);
        for (const auto& c : corners(b)) {
            Point q = c.rotated(b.center(), degrees);
            out.items.push_back(
                stroke(turn_path(rounded_rect(q.x - kGrip, q.y - kGrip, 2 * kGrip, 2 * kGrip, 1), q,
                           degrees),
                    1.5, 1, { }, draw::Rgb { 1, 1, 1 }, 1));
        }
    }
    if (auto h = rotate_handle(); h && !busy) {
        // A stalk from the top-right corner to a round handle.
        const Box& b = *geometry_.nodes.find(selection_.elements[0]);
        Point top
            = Point { b.x + b.width, b.y }.rotated(b.center(), rotation_of(selection_.elements[0]));
        out.items.push_back(stroke(polyline({ top, *h }), 1.5, 1));
        out.items.push_back(stroke(ellipse({ h->x - kGrip, h->y - kGrip, 2 * kGrip, 2 * kGrip }),
            1.5, 1, { }, draw::Rgb { 1, 1, 1 }, 1));
    }
    if (auto id = bendable(); id && !busy) {
        const auto route = bendable_part(*geometry_.edges.find(*id));
        auto handles = bend_handles(route);
        for (std::size_t i = 0; i < handles.size(); ++i) {
            bool middle = i >= route.size() - 2; // past the bend points: a segment's middle
            double r = middle ? kGrip * 0.7 : kGrip;
            out.items.push_back(
                stroke(ellipse({ handles[i].x - r, handles[i].y - r, 2 * r, 2 * r }), 1.5,
                    middle ? 0.6 : 1, { }, draw::Rgb { 1, 1, 1 }, middle ? 0.6 : 1));
        }
    }
    for (auto end : { editor::End::Source, editor::End::Target }) {
        if (busy || (gesture_.kind == GestureKind::Reconnect && gesture_.end == end)) {
            continue;
        }
        if (auto b = end_box(end)) {
            out.items.push_back(stroke(ellipse(*b), 2, 1, { }, draw::Rgb { 1, 1, 1 }, 1));
        }
    }
    return out;
}

} // namespace dd::canvas
