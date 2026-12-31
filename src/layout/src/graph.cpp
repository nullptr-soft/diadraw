// Port of packages/layout/src/graph.ts: the layout graph a view lays out as, anchors, connectors
// and the boxes of containers and groups. Arithmetic follows the TypeScript expression by
// expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/render/svg.hpp"

#include "constants.hpp"
#include "layout_steps.hpp"

namespace dd {

Measure default_measure()
{
    Measure m;
    m.node = [](const Element&) { return kDefaultNodeSize; };
    m.edge_label
        = [](const Relationship& r, const std::optional<std::string>&) -> std::optional<Size> {
        if (!r.label) {
            return std::nullopt;
        }
        // Each line of a label written over several is measured alone, in the default theme's small
        // type as create_measure measures it; the box holds them all.
        static const double size = default_theme().small_font_size;
        const TextLines label = text_lines(*r.label, Face::Inter);
        return Size { std::max(20.0, std::ceil(label.widest_ems * size + 8)),
            16.0 * static_cast<double>(label.count) };
    };
    return m;
}

std::string group_node_id(std::string_view group_id) { return "group:" + std::string(group_id); }

namespace {
    constexpr std::string_view kConnectorSource = "connector:source:";
    constexpr std::string_view kConnectorTarget = "connector:target:";
    /// The smallest connector: a circle this wide, or an off-page pentagon this wide and tall.
    constexpr double kConnectorMin = 32;
} // namespace

std::string connector_id(std::string_view relationship, ConnectorEnd end)
{
    std::string id(end == ConnectorEnd::Source ? kConnectorSource : kConnectorTarget);
    id += relationship;
    return id;
}

std::optional<std::pair<std::string_view, ConnectorEnd>> connector_of(std::string_view layout_id)
{
    if (layout_id.starts_with(kConnectorSource)) {
        return std::pair { layout_id.substr(kConnectorSource.size()), ConnectorEnd::Source };
    }
    if (layout_id.starts_with(kConnectorTarget)) {
        return std::pair { layout_id.substr(kConnectorTarget.size()), ConnectorEnd::Target };
    }
    return std::nullopt;
}

namespace {

    /// The size of a connector labelled `label`: a circle, or the taller off-page pentagon.
    Size connector_size(const std::string& label, bool off_page, const Measure& measure)
    {
        // The label is measured as a line's label is, at the theme's small size; the renderer draws
        // a larger `fontSize` only as large as fits the shape.
        Relationship text;
        text.label = label;
        const Size inner = measure.edge_label
            ? measure.edge_label(text, std::nullopt).value_or(Size { })
            : Size { };
        if (off_page) {
            return { std::max(kConnectorMin, inner.width + 16),
                std::max(kConnectorMin + 8, inner.height + 28) };
        }
        const double d = std::max({ kConnectorMin, inner.width + 12, inner.height + 12 });
        return { d, d };
    }

    /// "X,Y" as two numbers no larger than `limit`, both given.
    std::optional<Point> number_pair(const std::string* text, double limit)
    {
        if (!text) {
            return std::nullopt;
        }
        auto comma = text->find(',');
        if (comma == std::string::npos || text->find(',', comma + 1) != std::string::npos) {
            return std::nullopt;
        }
        std::string_view xs = js_trim(std::string_view(*text).substr(0, comma));
        std::string_view ys = js_trim(std::string_view(*text).substr(comma + 1));
        if (xs.empty() || ys.empty()) {
            return std::nullopt;
        }
        double x = js_to_number(xs), y = js_to_number(ys);
        if (!std::isfinite(x) || !std::isfinite(y) || std::fabs(x) > limit
            || std::fabs(y) > limit) {
            return std::nullopt;
        }
        return Point { x, y };
    }

} // namespace

PortSide nearest_side(const Box& b, Point p)
{
    const double north = std::fabs(p.y - b.y), south = std::fabs(b.y + b.height - p.y);
    const double west = std::fabs(p.x - b.x), east = std::fabs(b.x + b.width - p.x);
    const double least = std::min({ north, south, west, east });
    return least == west ? PortSide::West
        : least == east  ? PortSide::East
        : least == north ? PortSide::North
                         : PortSide::South;
}

std::optional<PortSide> port_side_of(std::string_view side)
{
    if (side == "north") {
        return PortSide::North;
    }
    if (side == "south") {
        return PortSide::South;
    }
    if (side == "east") {
        return PortSide::East;
    }
    if (side == "west") {
        return PortSide::West;
    }
    return std::nullopt;
}

std::optional<Anchor> anchor_of(const Element& element, const NamedLooks& looks)
{
    // In a group, an element is laid out with the group's other members.
    if (!element.parent || element.group) {
        return std::nullopt;
    }
    // Fractions of the parent's box and pixels, within bounds that keep every box finite.
    auto at = number_pair(looks.find(element, "anchor"), kMaxAnchor);
    if (!at) {
        return std::nullopt;
    }
    return Anchor {
        *at,
        number_pair(looks.find(element, "anchorOffset"), kMaxPlaceOffset).value_or(Point { 0, 0 })
    };
}

std::optional<LabelAnchor> label_anchor_of(
    const Relationship& line, const NamedLooks& looks, const Style* ruled)
{
    if (line.style) {
        // A line's own style: its draw.io look, which holds what its tags' and its own blocks say
        // already, or a model's made without a text. The wider blocks (`style relationship { align
        // right }`) say the side where it does not, and without a spot the line's middle is it.
        std::optional<Style> look = line.style;
        for (const std::string_view key : { "align", "verticalAlign" }) {
            const std::string* wider = ruled ? ruled->find(key) : nullptr;
            if (wider && !look->find(key)) {
                look->set(std::string(key), *wider);
            }
        }
        return label_anchor_of(look);
    }
    std::optional<Style> said;
    const auto put = [&said](std::string_view key, const std::string* value) {
        if (value) {
            if (!said) {
                said.emplace();
            }
            said->set(std::string(key), *value);
        }
    };
    put("labelAt", looks.find(line, "labelAt"));
    put("labelOffset", looks.find(line, "labelOffset"));
    // Which side of its spot the label is on: any block may say it, but it gives no spot,
    // so a line without one (these numbers, or a block's word) has nothing to be beside.
    const std::string* word = ruled ? ruled->find("labelAt") : nullptr;
    const auto spot = word ? label_spot_of(*word) : std::nullopt;
    if (ruled && (said || (spot && is_line_spot(*spot)))) {
        put("align", ruled->find("align"));
        put("verticalAlign", ruled->find("verticalAlign"));
    }
    return label_anchor_of(said);
}

std::optional<LabelAnchor> label_anchor_of(const std::optional<Style>& style)
{
    if (!style) {
        return std::nullopt;
    }
    const std::string* at = style->find("labelAt");
    const std::string* offset = style->find("labelOffset");
    const std::string* align = style->find("align");
    const std::string* vertical = style->find("verticalAlign");
    if (at && is_label_spot(*at)) {
        at = nullptr; // a word: LayoutEdge::label_spot places it; the rest moves it
    }
    if (!at && !offset && !align && !vertical) {
        return std::nullopt;
    }
    LabelAnchor a;
    if (at) {
        // ALONG or ALONG,AWAY; along is clamped to the route, away kept within bounds that stay
        // finite.
        const auto pair = number_pair(at, kMaxPlaceOffset);
        const double along = pair ? pair->x : js_to_number(js_trim(*at));
        if (std::isfinite(along)) {
            a.along = std::clamp(along, -1.0, 1.0);
        }
        if (pair) {
            a.away = pair->y;
        }
    }
    a.offset = number_pair(offset, kMaxPlaceOffset).value_or(Point { 0, 0 });
    if (align) {
        a.side.x = *align == "left" ? 0 : *align == "right" ? 1 : 0.5;
    }
    if (vertical) {
        a.side.y = *vertical == "top" ? 0 : *vertical == "bottom" ? 1 : 0.5;
    }
    return a;
}

Box label_at(const std::vector<Point>& points, Size size, const LabelAnchor& anchor)
{
    Point p = points.empty() ? Point { 0, 0 } : points.front();
    double total = 0;
    for (std::size_t i = 1; i < points.size(); ++i) {
        total += std::hypot(points[i].x - points[i - 1].x, points[i].y - points[i - 1].y);
    }
    // The point `along` the route by length, then `away` along the left-hand normal of its segment
    // (draw.io's mxGraphView.getPoint).
    double distance = (std::clamp(anchor.along, -1.0, 1.0) / 2 + 0.5) * total;
    for (std::size_t i = 1; i < points.size(); ++i) {
        const Point& a = points[i - 1];
        const Point& b = points[i];
        const double length = std::hypot(b.x - a.x, b.y - a.y);
        if (distance > length && i + 1 < points.size()) {
            distance -= length;
            continue;
        }
        const double f = length == 0 ? 0 : std::min(1.0, distance / length);
        const double nx = length == 0 ? 0 : (b.y - a.y) / length;
        const double ny = length == 0 ? 0 : (b.x - a.x) / length;
        p = { a.x + (b.x - a.x) * f + nx * anchor.away, a.y + (b.y - a.y) * f - ny * anchor.away };
        break;
    }
    // A label beside the point (not centred on it) keeps draw.io's 2 px spacing from it.
    constexpr double kSpacing = 2;
    const double gap_x = (1 - 2 * anchor.side.x) * kSpacing;
    const double gap_y = (1 - 2 * anchor.side.y) * kSpacing;
    return { p.x + anchor.offset.x + gap_x - anchor.side.x * size.width,
        p.y + anchor.offset.y + gap_y - anchor.side.y * size.height, size.width, size.height };
}

Box label_at_spot(const std::vector<Point>& points, Size size, LabelSpot spot, LabelAnchor from)
{
    from.along = 0;
    from.away = 0;
    if (spot == LabelSpot::Middle || points.size() < 2) {
        return label_at(points, size, from);
    }
    double total = 0;
    for (std::size_t i = 1; i < points.size(); ++i) {
        total += std::hypot(points[i].x - points[i - 1].x, points[i].y - points[i - 1].y);
    }
    // The end's own segment says how far the label reaches along the line from its middle.
    const bool start = spot == LabelSpot::Start;
    const Point& a = start ? points[0] : points[points.size() - 1];
    const Point& b = start ? points[1] : points[points.size() - 2];
    const double length = std::hypot(b.x - a.x, b.y - a.y);
    const double ux = length > 0 ? std::fabs(b.x - a.x) / length : 1;
    const double uy = length > 0 ? std::fabs(b.y - a.y) / length : 0;
    // An end's multiplicity and role sit 14 px along it (render's end texts), an arrowhead about
    // as far: the label starts past them.
    constexpr double kClear = 24;
    const double distance = kClear + (ux * size.width + uy * size.height) / 2;
    if (!(total > 0) || distance >= total / 2) {
        return label_at(points, size, from);
    }
    // label_at measures `along` from -1 (the first point) to 1 (the last), centred on the point.
    from.along = (2 * distance / total - 1) * (start ? 1 : -1);
    return label_at(points, size, from);
}

Box anchored_box(const Anchor& anchor, const Box& parent, Size size)
{
    return { parent.x + anchor.at.x * parent.width + anchor.offset.x,
        parent.y + anchor.at.y * parent.height + anchor.offset.y, size.width, size.height };
}

namespace {

    /// How a line's `edgeStyle` routes it: `none` straight, `perpendicular` with square stubs, and
    /// the right-angled styles (right_angled_edge_style) at right angles; any other value, or none,
    /// as the engine routes it. `edge_style` is the value, if the line has one.
    EdgeRouting routing_of(const std::string* edge_style)
    {
        if (!edge_style) {
            return EdgeRouting::Default;
        }
        if (*edge_style == "none") {
            return EdgeRouting::Straight;
        }
        if (*edge_style == "perpendicular") {
            return EdgeRouting::Perpendicular;
        }
        return right_angled_edge_style(*edge_style) ? EdgeRouting::Orthogonal
                                                    : EdgeRouting::Default;
    }

} // namespace

std::map<std::string, TableRow, std::less<>> table_rows(const SharedItems<Element>& elements,
    const std::vector<KindDef>& kinds, const Measure& measure, const NameSet& ports)
{
    std::map<std::string, TableRow, std::less<>> out;
    std::map<std::string_view, const Element*, std::less<>> by_id;
    for (const auto& element : elements) {
        by_id.emplace(element.id, &element);
    }
    std::map<std::string_view, std::string, std::less<>>
        container_shape; // each parent's, worked out once
    auto shape_of = [&](const Element& parent) -> const std::string& {
        auto found = container_shape.find(parent.id);
        if (found == container_shape.end()) {
            found = container_shape
                        .emplace(parent.id,
                            measure.container ? measure.container(parent, kinds).shape
                                              : base_shape(parent.shape, parent.kind))
                        .first;
        }
        return found->second;
    };
    // Rows only sit in a table: without one among the parents (most views), no outline is needed.
    const bool any_table = std::any_of(elements.begin(), elements.end(), [&](const Element& e) {
        if (!e.parent) {
            return false;
        }
        auto up = by_id.find(*e.parent);
        return up != by_id.end() && shape_of(*up->second) == "table";
    });
    if (!any_table) {
        return out;
    }
    // An outline depends only on the element's shape and kind: one library lookup for each pair.
    using OutlineKey = std::pair<std::optional<std::string_view>, std::string_view>;
    std::map<OutlineKey, std::string, std::less<>> outlines;
    auto drawn_as = [&](const Element& e) -> const std::string& {
        const OutlineKey key { e.shape ? std::optional<std::string_view>(*e.shape) : std::nullopt,
            e.kind };
        auto found = outlines.find(key);
        if (found == outlines.end()) {
            found = outlines
                        .emplace(
                            key, measure.outline ? measure.outline(e) : base_shape(e.shape, e.kind))
                        .first;
        }
        return found->second;
    };
    std::set<std::string_view, std::less<>> rows; // drawn as a row
    for (const auto& element : elements) {
        if (!ports.contains(element.id) && drawn_as(element) == "row") {
            rows.insert(element.id);
        }
    }
    if (rows.empty()) {
        return out;
    }
    // A container with a child that is no row holds rows only no longer, nor do the rows and the
    // table above it: the composite is then drawn as boxes, not some rows in a table and some out.
    std::set<std::string_view, std::less<>> holds_other;
    for (const auto& element : elements) {
        if (!element.parent || rows.count(element.id)) {
            continue;
        }
        // A port sits on its owner's edge: a table has one, but a row (one line of the table) has
        // none, so a port on a row is another child and makes the composite boxes.
        if (ports.contains(element.id) && !rows.count(*element.parent)) {
            continue;
        }
        for (auto up = by_id.find(*element.parent);
            up != by_id.end() && holds_other.insert(up->first).second;) {
            const Element& parent = *up->second;
            if (!rows.count(parent.id) || !parent.parent) {
                break;
            }
            up = by_id.find(*parent.parent);
        }
    }
    for (const auto& element : elements) {
        if (!rows.count(element.id)) {
            continue;
        }
        // A model read from JSON may have parents in a cycle: no walk up takes more steps than
        // there are elements.
        int depth = 0;
        for (const Element* at = &element;
            at->parent && static_cast<std::size_t>(depth) <= elements.size(); ++depth) {
            auto up = by_id.find(*at->parent);
            if (up == by_id.end() || holds_other.count(*at->parent)) {
                break;
            }
            const Element& parent = *up->second;
            const std::string& shape = shape_of(parent);
            if (shape == "table") {
                out.emplace(element.id, TableRow { parent.id, depth });
                break;
            }
            if (shape != "row") {
                break;
            }
            at = &parent;
        }
    }
    return out;
}

namespace {
    /// A port's size: as its kind draws it, whatever shape the document gives it (a block's
    /// `shape`, or a declared kind's), so that a shape changes how a port looks and not how large
    /// it is. Its kind is `port` or a library kind built on it (a UML pin), which keeps the size
    /// the library gives it, or without one is as large as its name (resolve_view's
    /// apply_declared_kind writes a declared kind's base).
    Size port_size(const Element& port, const Measure& measure)
    {
        if (!port.shape) {
            return measure.node(port);
        }
        Element bare = port;
        bare.shape.reset();
        return measure.node(bare);
    }
} // namespace

PinFrames pin_frames_of(const ResolvedView& view)
{
    Measure unmeasured = default_measure();
    unmeasured.edge_label = [](const Relationship&, const std::optional<std::string>&) {
        return std::optional<Size> { };
    };
    LayoutGraph graph = to_layout_graph(view, unmeasured);
    return std::move(graph.pin_frames);
}

LayoutGraph to_layout_graph(const ResolvedView& view, const Measure& measure)
{
    std::set<std::string, std::less<>> visible;
    for (const auto& e : view.elements) {
        visible.insert(e.id);
    }
    std::set<std::string, std::less<>> group_ids;
    for (const auto& g : view.groups) {
        group_ids.insert(g.id);
    }
    std::map<std::string, std::string, std::less<>> group_parent;

    // `size a W, H`: the last one for an element wins.
    std::map<std::string, Size, std::less<>> sized;
    for (const auto& h : view.view.hints) {
        if (const auto* size = std::get_if<SizeHint>(&h)) {
            sized[size->element] = { size->width, size->height };
        }
    }

    // A container drawn as a swimlane with horizontal 0 (a BPMN pool or lane, by its kind's
    // default) has its name down its left side, as the renderer draws it (styled_container); one
    // drawn as a loop limit (a flowchart loop) has its limits above and below its children.
    std::set<std::string_view, std::less<>> parents;
    for (const auto& element : view.elements) {
        if (element.parent && !view.is_port(element.id)) {
            parents.insert(*element.parent);
        }
    }
    // The groups each element is `in` that the view draws, and how each group lays out its
    // members: an element with children of its own stays a container, a swimlane lays them out as
    // lanes, anything else draws a box around them.
    std::map<std::string, Grouping, std::less<>> groupings;
    for (const auto& element : view.elements) {
        if (view.is_port(element.id)) {
            continue; // a port is no node: its `in` makes no group
        }
        for (const auto& g : element.member_of) {
            if (visible.count(g) && !parents.count(g) && !view.is_port(g)) {
                groupings.emplace(g, Grouping::Around);
            }
        }
    }
    for (const auto& element : view.elements) {
        auto it = groupings.find(element.id);
        if (it == groupings.end()) {
            continue;
        }
        const std::string shape = measure.container ? measure.container(element, view.kinds).shape
                                                    : base_shape(element.shape, element.kind);
        if (shape == "swimlane") {
            it->second = Grouping::Lane;
        }
    }

    std::optional<RuleIndex> rules;
    const NamedLooks named_looks(view.styles); // where a block puts one item's label or box
    // Where a container's name goes, the depth of the header it is drawn in at its top (a UML
    // element's, LayoutNode::tab), the room its outline's depth takes, and the least width that
    // holds its header.
    struct Header {
        ContainerHeader at = ContainerHeader::Top;
        double tab = 0;
        ContainerPadding depth = { };
        double least_width = 0;
    };
    auto header = [&](const Element& e) -> Header {
        if (!parents.count(e.id) && !groupings.count(e.id)) {
            return { };
        }
        const ContainerLook drawn = measure.container
            ? measure.container(e, view.kinds)
            : ContainerLook { base_shape(e.shape, e.kind), kind_style(view.kinds, e) };
        if (drawn.shape == "looplimit") {
            return { ContainerHeader::Limits };
        }
        // The kinds' look under the style blocks.
        auto resolved = [&] {
            if (!rules) {
                rules.emplace(view.styles, view.kinds, measure.kind_bases);
            }
            return rule_style(*rules, e, drawn.look);
        };
        if (drawn.tab > 0) {
            // The name's line in the tab, in the font size its kind or style blocks give it.
            double size = drawn.tab_name_size;
            const Style look = resolved();
            if (const std::string* fs = size > 0 ? look.find("fontSize") : nullptr) {
                if (const double n = js_to_number(*fs); std::isfinite(n) && n > 0) {
                    size = n;
                }
            }
            // Without its kind's stereotype when its blocks turn the kind's text off.
            const std::string* kind_text = look.find("kindText");
            const double tab
                = kind_text && *kind_text == "0" ? drawn.tab - drawn.tab_kind_text : drawn.tab;
            Header out { ContainerHeader::Top,
                std::max(drawn.tab_least, tab + kLineHeight * (size - drawn.tab_name_size))
                    + drawn.sections_height };
            if (drawn.shape == "cube") {
                out.depth = cube_face_inset(look);
            }
            // Wide enough for the name in that size, its keyword line unless the kind's text is
            // off, and the room beside them.
            const double name = drawn.tab_name_size > 0
                ? drawn.head_name * size / drawn.tab_name_size
                : drawn.head_name;
            const double keyword
                = kind_text && *kind_text == "0" ? drawn.head_keyword_plain : drawn.head_keyword;
            out.least_width = std::ceil(
                std::max(std::max(name, keyword) + drawn.head_room, drawn.sections_width)
                + out.depth.left + out.depth.right);
            return out;
        }
        if (drawn.head_room > 0) {
            // A boundary's title on one line, with its miniature beside it when it shows one
            // (ContainerLook::head_name): without the kind's text when its blocks turn it off.
            const Style look = resolved();
            const std::string* kind_text = look.find("kindText");
            const double title
                = kind_text && *kind_text == "0" ? drawn.head_keyword_plain : drawn.head_name;
            return { ContainerHeader::Top, 0, { }, std::ceil(title + drawn.head_room) };
        }
        if (drawn.shape != "swimlane") {
            return { };
        }
        auto side = [](const std::string* h) {
            return Header { h && *h == "0" ? ContainerHeader::Side : ContainerHeader::Top };
        };
        if (const std::string* own = e.style ? e.style->find("horizontal") : nullptr) {
            return side(own);
        }
        const Style look = resolved();
        return side(look.find("horizontal"));
    };

    // A port is no node of its own: it sits on its owner's edge, and an edge to it ends at the
    // owner, on the port's side when its style names one (`side north`).
    std::map<std::string, std::string, std::less<>> port_owner;
    std::map<std::string, std::vector<Port>, std::less<>> owner_ports;
    // The room the names of an owner's ports take inside it (`labelAt inside`): a line of text
    // above and below, and the widest name beside.
    struct InsideNames {
        double top = 0, bottom = 0, beside = 0;
        double across = 0; // the widest name under or over a port, centred on it
    };
    std::map<std::string, InsideNames, std::less<>> inside_names;
    for (const auto& element : view.elements) {
        if (!element.parent || !view.is_port(element.id)) {
            continue;
        }
        if (!rules) {
            rules.emplace(view.styles, view.kinds, measure.kind_bases);
        }
        const Style look = rule_style(*rules, element, kind_style(view.kinds, element));
        const std::string* side = element.style ? element.style->find("side") : nullptr;
        if (!side) {
            side = look.find("side");
        }
        auto given = sized.find(element.id);
        const Size size = given != sized.end() ? given->second : port_size(element, measure);
        const std::optional<PortSide> on = side ? port_side_of(*side) : std::nullopt;
        owner_ports[*element.parent].push_back({ element.id, on, size.width, size.height });
        port_owner.emplace(element.id, *element.parent);
        // A name drawn inside the owner (`labelAt inside`) takes room in it, as the renderer
        // draws it: below a north port, above a south one, beside a west or east one (the side
        // its first line gives it is not known yet, so a port without a `side` counts as beside).
        const std::string* label_at = element.style ? element.style->find("labelAt") : nullptr;
        if (!label_at) {
            label_at = look.find("labelAt");
        }
        if (label_at && *label_at == "inside") {
            if (!element.name.empty()) {
                InsideNames& room = inside_names[*element.parent];
                // As the renderer draws a port's name (name_lines): in the theme's type,
                // semibold, wrapped at 200 px, with the text block's 4 px insets. A port's own
                // fontSize is not read here.
                static const double font = default_theme().font_size;
                const auto lines = wrap_text(element.name, 200, font, Face::InterSemiBold);
                double widest = 0;
                for (const auto& line : lines) {
                    widest = std::max(widest, text_lines(line, Face::InterSemiBold).widest_ems);
                }
                const double width = std::min(200.0, std::ceil(widest * font) + 8);
                const double height = font * 1.25 * static_cast<double>(lines.size()) + 8;
                if (on == PortSide::North) {
                    room.top = std::max(room.top, height);
                    room.across = std::max(room.across, width);
                } else if (on == PortSide::South) {
                    room.bottom = std::max(room.bottom, height);
                    room.across = std::max(room.across, width);
                } else {
                    room.beside = std::max(room.beside, width);
                }
            }
        }
    }

    // Category sets and exclusive arcs are drawn from the lines `in` them. A category set is a
    // node between its supertype and its subtypes; an arc is drawn across its lines after layout,
    // so it takes no room of its own unless something else needs its box (it has children, or a
    // line ends on it).
    auto drawn_as = [&](const Element& e) {
        return measure.outline ? measure.outline(e) : base_shape(e.shape, e.kind);
    };
    // Only an element something is `in` can be one: the outlines of those alone are looked up, so
    // a view with no `in` looks up no library kind here.
    std::set<std::string, std::less<>> categories, arcs;
    {
        // Views into `groupings`' keys, some erased below: used in this block only.
        std::set<std::string_view, std::less<>> held;
        for (const auto& r : view.relationships) {
            for (const auto& g : r.member_of) {
                held.insert(g);
            }
        }
        for (const auto& [g, _] : groupings) {
            held.insert(g);
        }
        for (const auto& element : view.elements) {
            // One with children is a container of them (library::LibraryCheck::unknown_references
            // warns).
            if (!held.count(element.id) || parents.count(element.id)) {
                continue;
            }
            const std::string shape = drawn_as(element);
            if (shape == "category") {
                categories.insert(element.id);
            } else if (shape == "arc") {
                arcs.insert(element.id);
            }
        }
    }
    // A line that ends on an arc (library::LibraryCheck::unknown_references warns) needs its node:
    // that arc is laid out as a node of its own, of no size (create_measure), and not drawn across
    // lines.
    if (!arcs.empty()) {
        for (const auto& r : view.relationships) {
            arcs.erase(r.source.element);
            arcs.erase(r.target.element);
        }
    }
    // They hold lines: an element `in` one is laid out as if it were not
    // (library::LibraryCheck::unknown_references warns).
    for (const auto& id : categories) {
        groupings.erase(id);
    }
    for (const auto& id : arcs) {
        groupings.erase(id);
    }
    // The element each category set's lines share (shared_end): their target for a
    // specialization's supertype, their source for a union's subtype.
    auto category_of = [&](const Relationship& r) -> const std::string* {
        for (const auto& g : r.member_of) {
            if (categories.count(g) && r.line_in(g)) {
                return &g;
            }
        }
        return nullptr;
    };
    // Over the model's lines, so a view that shows some of them draws the set as the others do.
    std::map<std::string, SharedEnd, std::less<>> shared;
    for (const auto& c : categories) {
        if (auto it = view.shared_ends.find(c); it != view.shared_ends.end()) {
            shared.emplace(c, it->second);
        }
    }
    // A set whose shared element this view does not show draws no stem; its lines run as written.
    std::erase_if(shared, [&](const auto& entry) { return !visible.count(entry.second.element); });

    const bool fixed = view.view.layout.algorithm == "fixed";
    LayoutGraph graph;
    // Tables: a container drawn as a `table` (an ER entity) holds its children as rows, and a row's
    // own children (a composite attribute's parts) are rows of the same table, set in further.
    const auto table_of = table_rows(view.elements, view.kinds, measure, view.ports);
    // Each table's rows, in the view's order, under its header.
    std::map<std::string_view, Size, std::less<>> rows_size; // a table → the rows' width and height
    for (const auto& element : view.elements) {
        auto table = table_of.find(element.id);
        if (table == table_of.end()) {
            continue;
        }
        const double indent = kRowIndent * table->second.depth;
        const Size row = measure.node(element);
        Size& sum = rows_size[table->second.table];
        graph.rows.push_back({ element.id, table->second.table, kTableHeader + sum.height, indent,
            kRowHeight, indent + row.width });
        sum.width = std::max(sum.width, indent + row.width);
        sum.height += kRowHeight;
    }
    auto lift = [&](const std::string& id) -> std::pair<std::string, std::optional<std::string>> {
        auto table = table_of.find(id);
        if (table == table_of.end()) {
            return { id, std::nullopt };
        }
        return { table->second.table, id };
    };

    graph.pin_frames.reserve(view.elements.size());
    auto no_node = [&](const std::string& id) {
        return table_of.count(id) || port_owner.count(id) || arcs.count(id);
    };
    for (const auto& element : view.elements) {
        std::optional<std::string> element_parent;
        if (element.parent && visible.count(*element.parent)) {
            element_parent = element.parent;
            if (!no_node(*element.parent)) {
                graph.pin_frames.emplace(element.id, *element.parent); // a port too
            }
        }
        if (no_node(element.id)) {
            continue;
        }
        auto given = sized.find(element.id);
        Size size = given != sized.end() ? given->second : measure.node(element);
        // A table is at least as large as its rows and the room under the last one; a `size` can
        // make it larger, not smaller.
        if (auto rows = rows_size.find(element.id); rows != rows_size.end()) {
            const double height = kTableHeader + rows->second.height + kTableFooter;
            size = { std::max(size.width, std::ceil(rows->second.width)),
                given != sized.end() ? std::max(size.height, height) : height };
        }
        std::optional<std::string> parent = element_parent;
        if (element.group && group_ids.count(*element.group)) {
            parent = group_node_id(*element.group);
            if (element_parent && !group_parent.count(*element.group)) {
                group_parent.emplace(*element.group, *element_parent);
            }
        }
        // An adornment hangs on its own parent; in a group, it is laid out as any other node.
        std::optional<Anchor> anchor
            = element_parent ? anchor_of(element, named_looks) : std::nullopt;
        // Room for its ports' names inside it, unless its size is written. Its own name stays in
        // the middle, so a name beside a port takes room on both sides.
        if (auto room = inside_names.find(element.id);
            room != inside_names.end() && given == sized.end()) {
            size.width = std::max(size.width + 2 * room->second.beside, room->second.across + 16);
            size.height += room->second.top + room->second.bottom;
        }
        auto ports = owner_ports.find(element.id);
        const Header head = header(element);
        graph.nodes.push_back({ element.id, size.width, size.height, parent,
            ports != owner_ports.end() ? std::move(ports->second) : std::vector<Port> { }, anchor,
            head.at, head.tab, head.depth, head.least_width });
        graph.nodes.back().sized = given != sized.end();
        for (const auto& g : element.member_of) {
            if (groupings.count(g)) {
                graph.nodes.back().in.push_back(g);
            }
        }
        if (auto it = groupings.find(element.id); it != groupings.end()) {
            graph.nodes.back().grouping = it->second;
        }
    }
    // Groups go in front, each one unshifted, so they end up in reverse order.
    std::vector<LayoutNode> groups;
    for (const auto& group : view.groups) {
        std::optional<std::string> parent;
        if (group.parent && group_ids.count(*group.parent)) {
            parent = group_node_id(*group.parent);
        } else if (auto it = group_parent.find(group.id); it != group_parent.end()) {
            parent = it->second;
        }
        groups.push_back({ .id = group_node_id(group.id), .parent = parent, .block = true });
    }
    std::reverse(groups.begin(), groups.end());
    graph.nodes.insert(graph.nodes.begin(), groups.begin(), groups.end());
    // A loop's lines go into its begin limit, on its top, and out of its end limit, on its bottom,
    // whichever side the flow reaches it from: its box is not painted, only its limits are. They
    // are ports, so every engine routes the lines to them round the other shapes.
    std::unordered_set<std::string_view> loops;
    for (auto& n : graph.nodes) {
        if (n.header == ContainerHeader::Limits) {
            n.ports.push_back({ std::string(kLoopBeginPort), loop_port_side(kLoopBeginPort) });
            n.ports.push_back({ std::string(kLoopEndPort), loop_port_side(kLoopEndPort) });
        }
    }
    for (const auto& n : graph.nodes) {
        if (n.header == ContainerHeader::Limits) {
            loops.insert(n.id);
        }
    }
    // Of the nodes so far; those of the connectors are added at the end, as it holds on to these.
    std::optional<NodeIndex> index;
    if (!loops.empty() || !view.connectors.empty()) {
        index.emplace(graph.nodes);
    }
    std::unordered_map<std::string_view, const RouteHint*> routes;
    if (!loops.empty()) {
        for (const auto& h : view.view.hints) {
            if (const auto* r = std::get_if<RouteHint>(&h)) {
                routes.insert_or_assign(r->relationship, r); // the last one, as drawn
            }
        }
    }
    // Whether `inner` is inside `outer`, as a child or a member `in` it.
    auto inside = [&](std::string_view inner, std::string_view outer) {
        for (int v = index->find(inner); v >= 0; v = index->parent(v)) {
            const LayoutNode& n = graph.nodes[v];
            if ((n.parent && *n.parent == outer) || std::ranges::find(n.in, outer) != n.in.end()) {
                return true;
            }
        }
        return false;
    };
    // A line between a loop and a step inside it, or with bend points of its own, keeps its ends.
    // Its ends are the nodes it is drawn between: a port's owner, not the port, which is no node.
    auto keeps_loop_ends
        = [&](const RouteHint* route, const std::string& source, const std::string& target) {
              return (route && !route->points.empty()) || source == target || inside(source, target)
                  || inside(target, source);
          };
    // How a line's end at the element `id` is laid out, the same for a line, a connector's short
    // line and a category set's stem: a row at its table, from the row's side (place_rows); a port
    // at its owner, on the port's side; and a loop at its end limit for the line's `source` end and
    // its begin limit for its target end, unless `keep_loop_ends`.
    struct LaidEnd {
        std::string node;
        std::optional<std::string> row;
        std::optional<std::string> port;
    };
    auto end_of = [&](const std::string& id, bool source, bool keep_loop_ends) {
        LaidEnd out;
        std::tie(out.node, out.row) = lift(id);
        if (auto owner = port_owner.find(out.node); owner != port_owner.end()) {
            out.port = std::move(out.node);
            out.node = owner->second;
        } else if (!keep_loop_ends && loops.contains(out.node)) {
            out.port = std::string(source ? kLoopEndPort : kLoopBeginPort);
        }
        return out;
    };
    // Both ends of a line from `source` to `target`, `id` naming it for its route.
    auto ends_of = [&](std::string_view id, const std::string& source, const std::string& target) {
        std::pair<LaidEnd, LaidEnd> out { end_of(source, true, true), end_of(target, false, true) };
        if (loops.empty() || !(loops.contains(out.first.node) || loops.contains(out.second.node))) {
            return out;
        }
        const auto found = routes.find(id);
        const RouteHint* route = found == routes.end() ? nullptr : found->second;
        if (!keeps_loop_ends(route, out.first.node, out.second.node)) {
            // An end the route fixes on the loop's box is there, not on a limit.
            out = { end_of(source, true, route && route->exit),
                end_of(target, false, route && route->entry) };
        }
        return out;
    };

    // The blocks that set edgeStyle or labelAt, in order: usually none, so most lines look at none.
    std::vector<StyleRule> routing;
    bool any_aligns = false; // whether one of them says the side of a label
    for (const auto& s : view.styles) {
        // A labelAt for a line: a port's inside or outside never moves one, and draw.io's
        // numbers count only in a fixed view, where a later one goes over a word.
        const std::string* at = s.style.find("labelAt");
        const auto spot = at ? label_spot_of(*at) : std::nullopt;
        // Which side of its spot a line's label is on, in the view that places labels so.
        const bool aligns = fixed && (s.target == StyleTarget::Relationships || s.kind)
            && (s.style.find("align") || s.style.find("verticalAlign"));
        if (s.style.find("edgeStyle") || (at && (spot ? is_line_spot(*spot) : fixed)) || aligns) {
            any_aligns = any_aligns || aligns;
            routing.push_back(s);
        }
    }
    // A kind's block routes the kinds built on it too; the index works each lineage out once.
    std::optional<RuleIndex> routing_index;
    if (!routing.empty()) {
        routing_index.emplace(routing, view.kinds);
    }
    // Whether the element `id` is drawn as a UML interface's ball or socket: its outline is the
    // interface's and it has no members to draw as a box (as render_scene draws it). Looked up
    // only for the lines that require one, once for each element.
    std::unordered_map<std::string_view, const Element*> element_of;
    std::unordered_map<std::string_view, bool> ball_of;
    auto drawn_as_interface = [&](std::string_view id) {
        if (const auto known = ball_of.find(id); known != ball_of.end()) {
            return known->second;
        }
        if (element_of.empty()) {
            element_of.reserve(view.elements.size());
            for (const auto& element : view.elements) {
                element_of.emplace(element.id, &element);
            }
        }
        const auto found = element_of.find(id);
        const bool ball = found != element_of.end() && found->second->compartments.empty()
            && drawn_as(*found->second) == "interface";
        return ball_of.emplace(id, ball).first->second;
    };
    // The notation each relationship kind comes down to, worked out once per kind: it says which
    // keyword the label carries (an import's «import»).
    std::map<std::string, std::string, std::less<>> notations;
    for (const auto& r : view.relationships) {
        // A line on a line is drawn once the line it ends on has its route (route_lines_on_lines).
        if (r.source.relationship || r.target.relationship) {
            continue;
        }
        LayoutEdge e;
        e.id = r.id;
        // A line to a row ends at the row's table, beside the row; to a port at its owner.
        auto [from, to] = ends_of(r.id, r.source.element, r.target.element);
        e.source = std::move(from.node);
        e.source_row = std::move(from.row);
        e.source_port = std::move(from.port);
        e.target = std::move(to.node);
        e.target_row = std::move(to.row);
        e.target_port = std::move(to.port);
        std::string_view notation;
        if (r.kind) {
            auto it = notations.find(*r.kind);
            if (it == notations.end()) {
                it = notations
                         .emplace(*r.kind, relationship_notation(r, view.kinds, view.libraries))
                         .first;
            }
            notation = it->second;
        }
        e.label = measure.edge_label(r, relationship_classifier_line(r, notation));
        // The line's own style wins; without an edgeStyle there, the style blocks that apply to it
        // (`style calls { edgeStyle orthogonalEdgeStyle }`) say how it is routed.
        const std::string* own_edge_style = r.style ? r.style->find("edgeStyle") : nullptr;
        const std::string* own_label_at = r.style ? r.style->find("labelAt") : nullptr;
        // An imported line's own draw.io numbers place its label only in a fixed view; elsewhere,
        // and for a word, a block's word may.
        const bool own_places = own_label_at && (fixed || is_label_spot(*own_label_at));
        std::optional<Style> ruled;
        if (!routing.empty() && (!own_edge_style || !own_places || any_aligns)) {
            ruled = rule_style(*routing_index, r, Style { });
        }
        if (own_edge_style) {
            e.routing = routing_of(own_edge_style);
        } else if (ruled) {
            e.routing = routing_of(ruled->find("edgeStyle"));
        }
        // `labelAt start` from the line's own style or, without one there, from its blocks.
        const std::string* label_at_word = own_places ? own_label_at
            : ruled                                   ? ruled->find("labelAt")
                                                      : nullptr;
        if (const auto spot = label_at_word ? label_spot_of(*label_at_word) : std::nullopt;
            spot && is_line_spot(*spot)) {
            e.label_spot = spot;
        }
        e.drawio_bends = own_edge_style != nullptr; // draw.io's own right angles, not a block's
        // Only the fixed engine places labels where the style says.
        if (fixed) {
            e.label_anchor = label_anchor_of(r, named_looks, ruled ? &*ruled : nullptr);
        }
        // A line in a category set runs between the set's circle and its other end, and the stem
        // joins the circle to the end the lines share. A line that does not end on it keeps its own
        // route (library::LibraryCheck::unknown_references warns). A layered view ranks the
        // supertypes above the set and the set above the subtypes, as ER and EER draw them, so
        // these lines are laid out from their target.
        const std::string* c = category_of(r);
        if (const auto found = c ? shared.find(*c) : shared.end(); found != shared.end()) {
            const SharedEnd& end = found->second;
            const bool to_shared
                = end.target ? r.target.element == end.element : r.source.element == end.element;
            if (to_shared) {
                if (end.target) {
                    e.target = *c;
                    e.target_port.reset();
                    e.target_row.reset();
                } else {
                    e.source = *c;
                    e.source_port.reset();
                    e.source_row.reset();
                }
                e.reversed = !fixed;
            }
        }
        // A line that requires an interface drawn as a ball or a socket is laid out from the
        // interface, so that it comes between the element that provides it and the one that
        // requires it, where the ball sits in the socket.
        if (!fixed && notation == "uml:requires" && !e.reversed && e.target == r.target.element
            && drawn_as_interface(r.target.element)) {
            e.reversed = true;
        }
        graph.edges.push_back(std::move(e));
    }
    // A line drawn as connectors: a node for each, in its end's container, and a short line between
    // the end and its connector, which carries the line's label at the source.
    std::vector<LayoutNode> added;
    if (!view.connectors.empty()) {
        for (const auto& c : view.connectors) {
            const Relationship& r = c.relationship;
            const Size size = connector_size(c.label, c.off_page(), measure);
            for (ConnectorEnd end : { ConnectorEnd::Source, ConnectorEnd::Target }) {
                const bool source = end == ConnectorEnd::Source;
                if (!(source ? c.source : c.target)) {
                    continue;
                }
                const Endpoint& at = source ? r.source : r.target;
                if (at.relationship) {
                    continue; // a line on a line is drawn by route_lines_on_lines
                }
                // As any line's end (end_of). A loop's line leaves from its end limit and goes in
                // at its begin limit; its connector is outside the loop, even for a line to a step
                // inside it, so always.
                auto [element, row, port] = end_of(at.element, source, false);
                // A line in a category set reaches the set's circle at the end the set's lines
                // share, as it does when drawn whole: the stem goes on from there.
                const std::string* in_set = category_of(r);
                const auto set_end = in_set ? shared.find(*in_set) : shared.end();
                if (set_end != shared.end() && set_end->second.target != source
                    && at.element == set_end->second.element) {
                    element = *in_set;
                    row.reset();
                    port.reset();
                }
                const int owner = index->find(element);
                if (owner < 0) {
                    continue;
                }
                std::string id = connector_id(r.id, end);
                LayoutNode& node = added.emplace_back();
                node.id = id;
                node.width = size.width;
                node.height = size.height;
                // In its end's container, and in the groups (lanes) its end is in.
                node.parent = graph.nodes[owner].parent;
                node.in = graph.nodes[owner].in;
                LayoutEdge e;
                e.id = id;
                e.source = source ? element : id;
                e.target = source ? id : element;
                (source ? e.source_port : e.target_port) = std::move(port);
                (source ? e.source_row : e.target_row) = std::move(row);
                if ((source || c.off_page()) && measure.edge_label) {
                    e.label = measure.edge_label(
                        r, relationship_classifier_line(r, view.kinds, view.libraries));
                }
                graph.edges.push_back(std::move(e));
            }
        }
    }
    for (const auto& [category, end] : shared) {
        LayoutEdge stem;
        stem.id = std::string(kStemPrefix) + category;
        // The shared end is laid out as any line's end (ends_of): a row's, a port's or a loop's.
        if (end.target) {
            auto [from, to] = ends_of(stem.id, category, end.element);
            stem.source = std::move(from.node);
            stem.target = std::move(to.node);
            stem.target_row = std::move(to.row);
            stem.target_port = std::move(to.port);
        } else {
            auto [from, to] = ends_of(stem.id, end.element, category);
            stem.source = std::move(from.node);
            stem.source_row = std::move(from.row);
            stem.source_port = std::move(from.port);
            stem.target = std::move(to.node);
        }
        stem.stem = true;
        stem.reversed = !fixed;
        graph.edges.push_back(std::move(stem));
    }
    // Only now: `loops` and `index` hold on to the nodes until every line has its ends.
    index.reset();
    loops.clear();
    graph.nodes.insert(graph.nodes.end(), std::make_move_iterator(added.begin()),
        std::make_move_iterator(added.end()));
    // The engines see a reversed line the other way round.
    for (auto& e : graph.edges) {
        if (e.reversed) {
            std::swap(e.source, e.target);
            std::swap(e.source_port, e.target_port);
            std::swap(e.source_row, e.target_row);
        }
    }
    graph.arcs.assign(arcs.begin(), arcs.end());
    graph.options = view.view.layout;
    return graph;
}

Box around_members(const std::vector<Box>& members, ContainerHeader header, double tab)
{
    constexpr double kPad = kContainerPadding, kHead = 18;
    double x0 = kInf, y0 = kInf, x1 = -kInf, y1 = -kInf;
    for (const auto& b : members) {
        x0 = std::min(x0, b.x);
        y0 = std::min(y0, b.y);
        x1 = std::max(x1, b.x + b.width);
        y1 = std::max(y1, b.y + b.height);
    }
    // A swimlane with its name down its side has room for it there, not above; a loop has its
    // limits above and below.
    if (header == ContainerHeader::Limits) {
        // As a loop round its children leaves room for its limits.
        constexpr ContainerPadding pad = container_padding(ContainerHeader::Limits);
        return { x0 - pad.left, y0 - pad.top, x1 - x0 + pad.left + pad.right,
            y1 - y0 + pad.top + pad.bottom };
    }
    if (header == ContainerHeader::Side) {
        return { x0 - kPad - kHead, y0 - kPad, x1 - x0 + 2 * kPad + kHead, y1 - y0 + 2 * kPad };
    }
    const double top = std::max(kPad + kHead, tab > 0 ? tab + kPad : 0.0);
    return { x0 - kPad, y0 - top, x1 - x0 + 2 * kPad, y1 - y0 + kPad + top };
}

Box around_members(const std::vector<Box>& members, const LayoutNode& node)
{
    Box b = around_members(members, node.header, node.tab);
    if (node.header != ContainerHeader::Top) {
        return b;
    }
    b.x -= node.depth.left;
    b.y -= node.depth.top;
    b.width = std::max(b.width + node.depth.left + node.depth.right, node.least_width);
    b.height += node.depth.top + node.depth.bottom;
    return b;
}

void place_groups(Geometry& geometry, const LayoutGraph& graph,
    const std::vector<bool>* boxed_lanes, const std::unordered_set<std::string_view>* keep,
    const std::unordered_set<std::string_view>* only, bool corners)
{
    // Most views have no `in`.
    if (std::none_of(graph.nodes.begin(), graph.nodes.end(),
            [](const LayoutNode& v) { return !v.in.empty(); })) {
        return;
    }
    const std::size_t n = graph.nodes.size();
    const NodeIndex index(graph.nodes);
    auto boxed = [&](std::size_t i) {
        if (only && !only->contains(graph.nodes[i].id)) {
            return false;
        }
        const Grouping g = graph.nodes[i].grouping;
        return g == Grouping::Around
            || (g == Grouping::Lane && (!boxed_lanes || (*boxed_lanes)[i]));
    };
    std::vector<std::vector<std::size_t>> members(n); // group → its members, in one pass
    for (std::size_t m = 0; m < n; ++m) {
        for (const auto& group : graph.nodes[m].in) {
            if (const int g = index.find(group); g >= 0 && boxed(g)) {
                members[g].push_back(m);
            }
        }
    }
    // A group in a group is placed first, so the outer one goes round its box; whatever the order
    // they are declared in. A loop of groups in each other stops where it closes.
    std::vector<char> state(n, 0); // 0 to do, 1 being placed, 2 placed
    auto place = [&](auto& self, std::size_t g) -> void {
        state[g] = 1;
        std::vector<Box> boxes;
        for (std::size_t m : members[g]) {
            if (!members[m].empty() && state[m] == 0) {
                self(self, m);
            }
            if (const Box* b = geometry.nodes.find(graph.nodes[m].id)) {
                boxes.push_back(*b);
            }
        }
        if (!boxes.empty()) {
            geometry.nodes.set(graph.nodes[g].id, around_members(boxes, graph.nodes[g]));
        }
        state[g] = 2;
    };
    for (std::size_t g = 0; g < n; ++g) {
        if (!members[g].empty() && state[g] == 0) {
            place(place, g);
        }
    }
    // A group declared in a container stays inside it: the container grows round it, with its own
    // padding (room for its name), and so does each container round that one. One with `corners`
    // grows to the right and down, since what is in it is placed from its corner.
    for (std::size_t g = 0; g < n; ++g) {
        if (members[g].empty()) {
            continue;
        }
        const Box* placed = geometry.nodes.find(graph.nodes[g].id);
        if (!placed) {
            continue;
        }
        Box inner = *placed;
        for (int up = index.parent(static_cast<int>(g)); up >= 0; up = index.parent(up)) {
            const LayoutNode& container = graph.nodes[up];
            if (keep && keep->contains(container.id)) {
                break;
            }
            const Box* outer = geometry.nodes.find(container.id);
            if (!outer) {
                break;
            }
            const ContainerPadding pad = container_padding(container);
            const double x0 = corners ? outer->x : std::min(outer->x, inner.x - pad.left),
                         y0 = corners ? outer->y : std::min(outer->y, inner.y - pad.top);
            const double x1 = std::max(outer->x + outer->width, inner.x + inner.width + pad.right);
            const double y1
                = std::max(outer->y + outer->height, inner.y + inner.height + pad.bottom);
            inner = Box { x0, y0, x1 - x0, y1 - y0 };
            geometry.nodes.set(container.id, inner);
        }
    }
}

namespace {

    /// Sets the `room` of the nodes of `rest` for those of `groups`, nodes of `graph`, they are in.
    void make_room_for_groups(LayoutGraph& rest, const LayoutGraph& graph,
        const std::unordered_set<std::string_view>& groups)
    {
        std::unordered_map<std::string_view, const LayoutNode*> by_id;
        for (const auto& v : graph.nodes) {
            if (groups.contains(v.id)) {
                by_id.emplace(v.id, &v);
            }
        }
        std::unordered_map<std::string_view, Point> rooms;
        auto around = [&](const LayoutNode& node) {
            Point out;
            for (const auto& id : node.in) {
                if (const auto room = rooms.find(id); room != rooms.end()) {
                    out = { std::max(out.x, room->second.x), std::max(out.y, room->second.y) };
                }
            }
            return out;
        };
        // Each group once, after those it is in, which are round it. A loop of groups in each other
        // stops where it closes. On a stack of its own: a chain is as long as the text makes it.
        struct Step {
            const LayoutNode* group;
            std::size_t next; ///< the entry of its `in` to look at
        };
        std::vector<Step> path;
        for (const auto& v : graph.nodes) {
            if (!by_id.contains(v.id) || !rooms.try_emplace(v.id).second) {
                continue;
            }
            path.push_back({ &v, 0 });
            while (!path.empty()) {
                const LayoutNode& group = *path.back().group;
                if (path.back().next < group.in.size()) {
                    const auto outer = by_id.find(group.in[path.back().next++]);
                    if (outer != by_id.end() && rooms.try_emplace(outer->first).second) {
                        path.push_back({ outer->second, 0 });
                    }
                    continue;
                }
                const Box round = around_members({ Box { } }, group);
                const Point outer = around(group);
                rooms[group.id] = { outer.x - round.x, outer.y - round.y };
                path.pop_back();
            }
        }
        for (auto& v : rest.nodes) {
            v.room = around(v);
        }
    }

} // namespace

Geometry layout_around_groups(const LayoutGraph& graph,
    const std::function<Geometry(const LayoutGraph&)>& engine, const GroupOptions& options)
{
    const auto* keep = options.keep;
    // Most views have no `in`. A group with no member in the view keeps its slot, so it is drawn.
    std::unordered_set<std::string_view> named;
    for (const auto& v : graph.nodes) {
        named.insert(v.in.begin(), v.in.end());
    }
    if (named.empty()) {
        return engine(graph);
    }
    std::unordered_set<std::string_view> groups;
    for (const auto& v : graph.nodes) {
        if (v.grouping != Grouping::None && named.contains(v.id)
            && !(keep && keep->contains(v.id))) {
            groups.insert(v.id);
        }
    }
    if (groups.empty()) {
        return engine(graph);
    }
    LayoutGraph rest;
    rest.options = graph.options;
    rest.pin_frames = graph.pin_frames;
    rest.nodes.reserve(graph.nodes.size() - groups.size());
    for (const auto& v : graph.nodes) {
        if (!groups.contains(v.id)) {
            rest.nodes.push_back(v);
        }
    }
    if (options.corners) {
        make_room_for_groups(rest, graph, groups);
    }
    std::vector<const LayoutEdge*> to_groups;
    for (const auto& e : graph.edges) {
        if (groups.contains(e.source) || groups.contains(e.target)) {
            to_groups.push_back(&e);
        } else {
            rest.edges.push_back(e);
        }
    }
    Geometry g = engine(rest);
    // Only the groups left out are placed: a group the engine placed (`keep`) stays where it is.
    place_groups(g, graph, nullptr, keep, &groups, options.corners);
    if (to_groups.empty()) {
        return g;
    }
    // Lines to a group are drawn once the group is round its members: by the engine itself when it
    // can take every box as given (fixed), so they keep their `route`, or else as it draws lines.
    if (options.reroute) {
        // Only the lines to groups: the others are routed already, and each edge is routed on its
        // own.
        LayoutGraph lines;
        lines.options = graph.options;
        lines.nodes = graph.nodes;
        lines.edges.reserve(to_groups.size());
        for (const LayoutEdge* e : to_groups) {
            lines.edges.push_back(*e);
        }
        Geometry again = options.reroute(lines, g);
        for (const LayoutEdge* e : to_groups) {
            if (const EdgeRoute* r = again.edges.find(e->id)) {
                g.edges.set(e->id, *r);
            }
        }
    } else {
        const NodeIndex index(graph.nodes);
        std::vector<std::pair<int, const Box*>> leaves;
        for (int v = 0; v < index.size(); ++v) {
            if (index.is_leaf(v) && !groups.contains(graph.nodes[v].id)) {
                if (const Box* b = g.nodes.find(graph.nodes[v].id)) {
                    leaves.emplace_back(v, b);
                }
            }
        }
        for (const LayoutEdge* e : to_groups) {
            const auto [source, target] = index.ends(*e);
            const Box* s = g.nodes.find(e->source);
            const Box* t = g.nodes.find(e->target);
            if (source < 0 || target < 0 || !s || !t) {
                continue;
            }
            EdgeRoute r;
            std::vector<Box> obstacles;
            if (options.straight && e->routing != EdgeRouting::Orthogonal && !e->source_port
                && !e->target_port) {
                // As radial and force draw every other line: O(1), and the same look.
                const Point from = s->boundary_point(t->center()),
                            to = t->boundary_point(s->center());
                r.points = { { round2(from.x), round2(from.y) }, { round2(to.x), round2(to.y) } };
            } else {
                // As tree and grid route every other line, round the leaves.
                for (const auto& [v, b] : leaves) {
                    if (v != source && v != target && !b->within(*s) && !b->within(*t)) {
                        obstacles.push_back(*b);
                    }
                }
                r.points = route_edge(*s, *t, obstacles,
                    side_of_port(graph.nodes[source], e->source_port),
                    side_of_port(graph.nodes[target], e->target_port));
            }
            if (e->label) {
                r.label = label_on_route(r.points, *e->label, obstacles);
            }
            g.edges.set(e->id, std::move(r));
        }
    }
    for (const LayoutEdge* e : to_groups) {
        if (const EdgeRoute* r = g.edges.find(e->id)) {
            for (const auto& p : r->points) {
                g.width = std::max(g.width, p.x);
                g.height = std::max(g.height, p.y);
            }
        }
    }
    return g;
}

} // namespace dd
