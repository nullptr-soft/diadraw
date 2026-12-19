// Ports of packages/layout/src/graph.ts, hints.ts, route.ts, fixed.ts and the `layout` entry point.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <numbers>
#include <set>
#include <span>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <variant>

#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/render/svg.hpp"

#include "constants.hpp"

namespace dd {

namespace {

/// Math.max(...values) / Math.min(...values) over a possibly empty list.
template <class It, class F>
double max_of(It first, It last, F f, double start = -kInf) {
  double m = start;
  for (; first != last; ++first) m = std::max(m, f(*first));
  return m;
}
template <class It, class F>
double min_of(It first, It last, F f, double start = kInf) {
  double m = start;
  for (; first != last; ++first) m = std::min(m, f(*first));
  return m;
}

}  // namespace

// ── graph.ts ──────────────────────────────────────────────────────────────────────────────────

Measure default_measure() {
  Measure m;
  m.node = [](const Element&) { return kDefaultNodeSize; };
  m.edge_label = [](const Relationship& r, const std::optional<std::string>&) -> std::optional<Size> {
    if (!r.label) return std::nullopt;
    // Each line of a label written over several is measured alone, in the default theme's small
    // type as create_measure measures it; the box holds them all.
    static const double size = default_theme().small_font_size;
    const TextLines label = text_lines(*r.label, Face::Inter);
    return Size{std::max(20.0, std::ceil(label.widest_ems * size + 8)), 16.0 * static_cast<double>(label.count)};
  };
  return m;
}

std::string group_node_id(std::string_view group_id) { return "group:" + std::string(group_id); }

namespace {
constexpr std::string_view kConnectorSource = "connector:source:";
constexpr std::string_view kConnectorTarget = "connector:target:";
/// The smallest connector: a circle this wide, or an off-page pentagon this wide and tall.
constexpr double kConnectorMin = 32;
}  // namespace

std::string connector_id(std::string_view relationship, ConnectorEnd end) {
  std::string id(end == ConnectorEnd::Source ? kConnectorSource : kConnectorTarget);
  id += relationship;
  return id;
}

std::optional<std::pair<std::string_view, ConnectorEnd>> connector_of(std::string_view layout_id) {
  if (layout_id.starts_with(kConnectorSource))
    return std::pair{layout_id.substr(kConnectorSource.size()), ConnectorEnd::Source};
  if (layout_id.starts_with(kConnectorTarget))
    return std::pair{layout_id.substr(kConnectorTarget.size()), ConnectorEnd::Target};
  return std::nullopt;
}

namespace {

/// The size of a connector labelled `label`: a circle, or the taller off-page pentagon.
Size connector_size(const std::string& label, bool off_page, const Measure& measure) {
  // The label is measured as a line's label is, at the theme's small size; the renderer draws a
  // larger `fontSize` only as large as fits the shape.
  Relationship text;
  text.label = label;
  const Size inner = measure.edge_label ? measure.edge_label(text, std::nullopt).value_or(Size{}) : Size{};
  if (off_page) return {std::max(kConnectorMin, inner.width + 16), std::max(kConnectorMin + 8, inner.height + 28)};
  const double d = std::max({kConnectorMin, inner.width + 12, inner.height + 12});
  return {d, d};
}

/// The id of a category set's stem in the layout graph, never a relationship's: theirs are
/// names or have an arrow (`a->b`).
constexpr std::string_view kStemPrefix = "stem:";

/// "X,Y" as two numbers no larger than `limit`, both given.
std::optional<Point2> number_pair(const std::string* text, double limit) {
  if (!text) return std::nullopt;
  auto comma = text->find(',');
  if (comma == std::string::npos || text->find(',', comma + 1) != std::string::npos) return std::nullopt;
  std::string_view xs = js_trim(std::string_view(*text).substr(0, comma));
  std::string_view ys = js_trim(std::string_view(*text).substr(comma + 1));
  if (xs.empty() || ys.empty()) return std::nullopt;
  double x = js_to_number(xs), y = js_to_number(ys);
  if (!std::isfinite(x) || !std::isfinite(y) || std::fabs(x) > limit || std::fabs(y) > limit) return std::nullopt;
  return Point2{x, y};
}

}  // namespace

PortSide nearest_side(const Box& b, Point p) {
  const double north = std::fabs(p.y - b.y), south = std::fabs(b.y + b.height - p.y);
  const double west = std::fabs(p.x - b.x), east = std::fabs(b.x + b.width - p.x);
  const double least = std::min({north, south, west, east});
  return least == west ? PortSide::West : least == east ? PortSide::East : least == north ? PortSide::North : PortSide::South;
}

std::optional<PortSide> port_side_of(std::string_view side) {
  if (side == "north") return PortSide::North;
  if (side == "south") return PortSide::South;
  if (side == "east") return PortSide::East;
  if (side == "west") return PortSide::West;
  return std::nullopt;
}

std::optional<Anchor> anchor_of(const Element& element) {
  // In a group, an element is laid out with the group's other members.
  if (!element.parent || element.group || !element.style) return std::nullopt;
  // Fractions of the parent's box and pixels, within bounds that keep every box finite.
  auto at = number_pair(element.style->find("anchor"), 1e3);
  if (!at) return std::nullopt;
  return Anchor{*at, number_pair(element.style->find("anchorOffset"), 1e7).value_or(Point2{0, 0})};
}

std::optional<LabelAnchor> label_anchor_of(const std::optional<Style>& style) {
  if (!style) return std::nullopt;
  const std::string* at = style->find("labelAt");
  const std::string* offset = style->find("labelOffset");
  const std::string* align = style->find("align");
  const std::string* vertical = style->find("verticalAlign");
  if (!at && !offset && !align && !vertical) return std::nullopt;
  LabelAnchor a;
  if (at) {
    // ALONG or ALONG,AWAY; along is clamped to the route, away kept within bounds that stay finite.
    const auto pair = number_pair(at, 1e7);
    const double along = pair ? pair->x : js_to_number(js_trim(*at));
    if (std::isfinite(along)) a.along = std::clamp(along, -1.0, 1.0);
    if (pair) a.away = pair->y;
  }
  a.offset = number_pair(offset, 1e7).value_or(Point2{0, 0});
  if (align) a.side.x = *align == "left" ? 0 : *align == "right" ? 1 : 0.5;
  if (vertical) a.side.y = *vertical == "top" ? 0 : *vertical == "bottom" ? 1 : 0.5;
  return a;
}

Box label_at(const std::vector<Point>& points, Size size, const LabelAnchor& anchor) {
  Point p = points.empty() ? Point{0, 0} : points.front();
  double total = 0;
  for (std::size_t i = 1; i < points.size(); ++i)
    total += std::hypot(points[i].x - points[i - 1].x, points[i].y - points[i - 1].y);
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
    p = {a.x + (b.x - a.x) * f + nx * anchor.away, a.y + (b.y - a.y) * f - ny * anchor.away};
    break;
  }
  // A label beside the point (not centred on it) keeps draw.io's 2 px spacing from it.
  constexpr double kSpacing = 2;
  const double gap_x = (1 - 2 * anchor.side.x) * kSpacing;
  const double gap_y = (1 - 2 * anchor.side.y) * kSpacing;
  return {p.x + anchor.offset.x + gap_x - anchor.side.x * size.width,
          p.y + anchor.offset.y + gap_y - anchor.side.y * size.height, size.width, size.height};
}

Box anchored_box(const Anchor& anchor, const Box& parent, Size size) {
  return {parent.x + anchor.at.x * parent.width + anchor.offset.x,
          parent.y + anchor.at.y * parent.height + anchor.offset.y, size.width, size.height};
}

namespace {

/// draw.io-style edge styles that draw right angles.
bool is_orthogonal(const std::optional<Style>& style) {
  if (!style) return false;
  const std::string* edge_style = style->find("edgeStyle");
  if (!edge_style) return false;
  // /orthogonal|elbow|entityRelation|segment|isometric/i
  std::string lower;
  for (char c : *edge_style) lower.push_back(c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c);
  for (std::string_view word : {"orthogonal", "elbow", "entityrelation", "segment", "isometric"})
    if (lower.find(word) != std::string::npos) return true;
  return false;
}

}  // namespace

std::map<std::string, TableRow, std::less<>> table_rows(const std::vector<Element>& elements,
                                                        const std::vector<KindDef>& kinds, const Measure& measure,
                                                        const NameSet& ports) {
  std::map<std::string, TableRow, std::less<>> out;
  std::map<std::string_view, const Element*, std::less<>> by_id;
  for (const auto& element : elements) by_id.emplace(element.id, &element);
  std::map<std::string_view, std::string, std::less<>> container_shape;  // each parent's, worked out once
  auto shape_of = [&](const Element& parent) -> const std::string& {
    auto found = container_shape.find(parent.id);
    if (found == container_shape.end())
      found = container_shape
                  .emplace(parent.id, measure.container ? measure.container(parent, kinds).shape
                                                        : base_shape(parent.shape, parent.kind))
                  .first;
    return found->second;
  };
  // Rows only sit in a table: without one among the parents (most views), no outline is needed.
  const bool any_table = std::any_of(elements.begin(), elements.end(), [&](const Element& e) {
    if (!e.parent) return false;
    auto up = by_id.find(*e.parent);
    return up != by_id.end() && shape_of(*up->second) == "table";
  });
  if (!any_table) return out;
  // An outline depends only on the element's shape and kind: one library lookup for each pair.
  using OutlineKey = std::pair<std::optional<std::string_view>, std::string_view>;
  std::map<OutlineKey, std::string, std::less<>> outlines;
  auto drawn_as = [&](const Element& e) -> const std::string& {
    const OutlineKey key{e.shape ? std::optional<std::string_view>(*e.shape) : std::nullopt, e.kind};
    auto found = outlines.find(key);
    if (found == outlines.end())
      found = outlines.emplace(key, measure.outline ? measure.outline(e) : base_shape(e.shape, e.kind)).first;
    return found->second;
  };
  std::set<std::string_view, std::less<>> rows;  // drawn as a row
  for (const auto& element : elements)
    if (!ports.contains(element.id) && drawn_as(element) == "row") rows.insert(element.id);
  if (rows.empty()) return out;
  // A container with a child that is no row holds rows only no longer, nor do the rows and the
  // table above it: the composite is then drawn as boxes, not some rows in a table and some out.
  std::set<std::string_view, std::less<>> holds_other;
  for (const auto& element : elements) {
    if (!element.parent || rows.count(element.id)) continue;
    // A port sits on its owner's edge: a table has one, but a row (one line of the table) has
    // none, so a port on a row is another child and makes the composite boxes.
    if (ports.contains(element.id) && !rows.count(*element.parent)) continue;
    for (auto up = by_id.find(*element.parent); up != by_id.end() && holds_other.insert(up->first).second;) {
      const Element& parent = *up->second;
      if (!rows.count(parent.id) || !parent.parent) break;
      up = by_id.find(*parent.parent);
    }
  }
  for (const auto& element : elements) {
    if (!rows.count(element.id)) continue;
    // A model read from JSON may have parents in a cycle: no walk up takes more steps than there
    // are elements.
    int depth = 0;
    for (const Element* at = &element; at->parent && static_cast<std::size_t>(depth) <= elements.size(); ++depth) {
      auto up = by_id.find(*at->parent);
      if (up == by_id.end() || holds_other.count(*at->parent)) break;
      const Element& parent = *up->second;
      const std::string& shape = shape_of(parent);
      if (shape == "table") {
        out.emplace(element.id, TableRow{parent.id, depth});
        break;
      }
      if (shape != "row") break;
      at = &parent;
    }
  }
  return out;
}

LayoutGraph to_layout_graph(const ResolvedView& view, const Measure& measure) {
  std::set<std::string, std::less<>> visible;
  for (const auto& e : view.elements) visible.insert(e.id);
  std::set<std::string, std::less<>> group_ids;
  for (const auto& g : view.groups) group_ids.insert(g.id);
  std::map<std::string, std::string, std::less<>> group_parent;

  // `size a W, H`: the last one for an element wins.
  std::map<std::string, Size, std::less<>> sized;
  for (const auto& h : view.view.hints)
    if (const auto* size = std::get_if<SizeHint>(&h)) sized[size->element] = {size->width, size->height};

  // A container drawn as a swimlane with horizontal 0 (a BPMN pool or lane, by its kind's
  // default) has its name down its left side, as the renderer draws it (styled_container); one
  // drawn as a loop limit (a flowchart loop) has its limits above and below its children.
  std::set<std::string_view, std::less<>> parents;
  for (const auto& element : view.elements)
    if (element.parent && !view.is_port(element.id)) parents.insert(*element.parent);
  // The groups each element is `in` that the view draws, and how each group lays out its
  // members: an element with children of its own stays a container, a swimlane lays them out as
  // lanes, anything else draws a box around them.
  std::map<std::string, Grouping, std::less<>> groupings;
  for (const auto& element : view.elements) {
    if (view.is_port(element.id)) continue;  // a port is no node: its `in` makes no group
    for (const auto& g : element.member_of)
      if (visible.count(g) && !parents.count(g) && !view.is_port(g)) groupings.emplace(g, Grouping::Around);
  }
  for (const auto& element : view.elements) {
    auto it = groupings.find(element.id);
    if (it == groupings.end()) continue;
    const std::string shape = measure.container ? measure.container(element, view.kinds).shape
                                                : base_shape(element.shape, element.kind);
    if (shape == "swimlane") it->second = Grouping::Lane;
  }

  std::optional<RuleIndex> rules;
  auto header = [&](const Element& e) {
    if (!parents.count(e.id) && !groupings.count(e.id)) return ContainerHeader::Top;
    const ContainerLook drawn = measure.container ? measure.container(e, view.kinds)
                                            : ContainerLook{base_shape(e.shape, e.kind), kind_style(view.kinds, e)};
    if (drawn.shape == "looplimit") return ContainerHeader::Limits;
    if (drawn.shape != "swimlane") return ContainerHeader::Top;
    auto side = [](const std::string* h) { return h && *h == "0" ? ContainerHeader::Side : ContainerHeader::Top; };
    if (const std::string* own = e.style ? e.style->find("horizontal") : nullptr) return side(own);
    // The kinds' look under the style blocks.
    if (!rules) rules.emplace(view.styles, view.kinds, measure.kind_bases);
    const Style look = rule_style(*rules, e, drawn.look);
    return side(look.find("horizontal"));
  };

  // A port is no node of its own: it sits on its owner's edge, and an edge to it ends at the
  // owner, on the port's side when its style names one (`side north`).
  std::map<std::string, std::string, std::less<>> port_owner;
  std::map<std::string, std::vector<Port>, std::less<>> owner_ports;
  for (const auto& element : view.elements) {
    if (!element.parent || !view.is_port(element.id)) continue;
    if (!rules) rules.emplace(view.styles, view.kinds, measure.kind_bases);
    const Style look = rule_style(*rules, element, kind_style(view.kinds, element));
    const std::string* side = element.style ? element.style->find("side") : nullptr;
    if (!side) side = look.find("side");
    auto given = sized.find(element.id);
    const Size size = given != sized.end() ? given->second : measure.node(element);
    owner_ports[*element.parent].push_back({element.id, side ? port_side_of(*side) : std::nullopt, size.width, size.height});
    port_owner.emplace(element.id, *element.parent);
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
    for (const auto& r : view.relationships)
      for (const auto& g : r.member_of) held.insert(g);
    for (const auto& [g, _] : groupings) held.insert(g);
    for (const auto& element : view.elements) {
      // One with children is a container of them (library::unknown_references warns).
      if (!held.count(element.id) || parents.count(element.id)) continue;
      const std::string shape = drawn_as(element);
      if (shape == "category") categories.insert(element.id);
      else if (shape == "arc") arcs.insert(element.id);
    }
  }
  // A line that ends on an arc (library::unknown_references warns) needs its node: that arc is
  // laid out as a node of its own, of no size (create_measure), and not drawn across lines.
  if (!arcs.empty())
    for (const auto& r : view.relationships) {
      arcs.erase(r.source.element);
      arcs.erase(r.target.element);
    }
  // They hold lines: an element `in` one is laid out as if it were not
  // (library::unknown_references warns).
  for (const auto& id : categories) groupings.erase(id);
  for (const auto& id : arcs) groupings.erase(id);
  // The element each category set's lines share (shared_end): their target for a
  // specialization's supertype, their source for a union's subtype.
  auto category_of = [&](const Relationship& r) -> const std::string* {
    for (const auto& g : r.member_of)
      if (categories.count(g) && line_in(r, g)) return &g;
    return nullptr;
  };
  // Over the model's lines, so a view that shows some of them draws the set as the others do.
  std::map<std::string, SharedEnd, std::less<>> shared;
  for (const auto& c : categories)
    if (auto it = view.shared_ends.find(c); it != view.shared_ends.end()) shared.emplace(c, it->second);
  // A set whose shared element this view does not show draws no stem; its lines run as written.
  std::erase_if(shared, [&](const auto& entry) { return !visible.count(entry.second.element); });

  const bool fixed = view.view.layout.algorithm == "fixed";
  LayoutGraph graph;
  // Tables: a container drawn as a `table` (an ER entity) holds its children as rows, and a row's
  // own children (a composite attribute's parts) are rows of the same table, set in further.
  const auto table_of = table_rows(view.elements, view.kinds, measure, view.ports);
  // Each table's rows, in the view's order, under its header.
  std::map<std::string_view, Size, std::less<>> rows_size;  // a table → the rows' width and height
  for (const auto& element : view.elements) {
    auto table = table_of.find(element.id);
    if (table == table_of.end()) continue;
    const double indent = kRowIndent * table->second.depth;
    const Size row = measure.node(element);
    Size& sum = rows_size[table->second.table];
    graph.rows.push_back(
        {element.id, table->second.table, kTableHeader + sum.height, indent, kRowHeight, indent + row.width});
    sum.width = std::max(sum.width, indent + row.width);
    sum.height += kRowHeight;
  }
  auto lift = [&](const std::string& id) -> std::pair<std::string, std::optional<std::string>> {
    auto table = table_of.find(id);
    if (table == table_of.end()) return {id, std::nullopt};
    return {table->second.table, id};
  };

  for (const auto& element : view.elements) {
    if (table_of.count(element.id) || port_owner.count(element.id) || arcs.count(element.id)) continue;
    auto given = sized.find(element.id);
    Size size = given != sized.end() ? given->second : measure.node(element);
    // A table is at least as large as its rows and the room under the last one; a `size` can make
    // it larger, not smaller.
    if (auto rows = rows_size.find(element.id); rows != rows_size.end()) {
      const double height = kTableHeader + rows->second.height + kTableFooter;
      size = {std::max(size.width, std::ceil(rows->second.width)),
              given != sized.end() ? std::max(size.height, height) : height};
    }
    std::optional<std::string> element_parent;
    if (element.parent && visible.count(*element.parent)) element_parent = element.parent;
    std::optional<std::string> parent = element_parent;
    if (element.group && group_ids.count(*element.group)) {
      parent = group_node_id(*element.group);
      if (element_parent && !group_parent.count(*element.group))
        group_parent.emplace(*element.group, *element_parent);
    }
    // An adornment hangs on its own parent; in a group, it is laid out as any other node.
    std::optional<Anchor> anchor = element_parent ? anchor_of(element) : std::nullopt;
    auto ports = owner_ports.find(element.id);
    graph.nodes.push_back({element.id, size.width, size.height, parent,
                           ports != owner_ports.end() ? std::move(ports->second) : std::vector<Port>{}, anchor,
                           header(element)});
    for (const auto& g : element.member_of)
      if (groupings.count(g)) graph.nodes.back().in.push_back(g);
    if (auto it = groupings.find(element.id); it != groupings.end()) graph.nodes.back().grouping = it->second;
  }
  // Groups go in front, each one unshifted, so they end up in reverse order.
  std::vector<LayoutNode> groups;
  for (const auto& group : view.groups) {
    std::optional<std::string> parent;
    if (group.parent && group_ids.count(*group.parent))
      parent = group_node_id(*group.parent);
    else if (auto it = group_parent.find(group.id); it != group_parent.end())
      parent = it->second;
    groups.push_back({.id = group_node_id(group.id), .parent = parent});
  }
  std::reverse(groups.begin(), groups.end());
  graph.nodes.insert(graph.nodes.begin(), groups.begin(), groups.end());
  // A loop's lines go into its begin limit, on its top, and out of its end limit, on its bottom,
  // whichever side the flow reaches it from: its box is not painted, only its limits are. They
  // are ports, so every engine routes the lines to them round the other shapes.
  std::unordered_set<std::string_view> loops;
  std::unordered_map<std::string_view, const LayoutNode*> by_id;
  for (auto& n : graph.nodes)
    if (n.header == ContainerHeader::Limits) {
      n.ports.push_back({std::string(kLoopBeginPort), loop_port_side(kLoopBeginPort)});
      n.ports.push_back({std::string(kLoopEndPort), loop_port_side(kLoopEndPort)});
    }
  for (const auto& n : graph.nodes)
    if (n.header == ContainerHeader::Limits) loops.insert(n.id);
  if (!loops.empty()) {
    by_id.reserve(graph.nodes.size());
    for (const auto& n : graph.nodes) by_id.emplace(n.id, &n);
  }
  std::unordered_set<std::string_view> routed;
  if (!loops.empty())
    for (const auto& h : view.view.hints)
      if (const auto* r = std::get_if<RouteHint>(&h)) routed.insert(r->relationship);
  // Whether `inner` is inside `outer`, as a child or a member `in` it; bounded, as parents read
  // from JSON may form a cycle.
  auto inside = [&](std::string_view inner, std::string_view outer) {
    auto it = by_id.find(inner);
    for (std::size_t step = 0; it != by_id.end() && step <= by_id.size(); ++step) {
      const LayoutNode& n = *it->second;
      if (std::find(n.in.begin(), n.in.end(), outer) != n.in.end()) return true;
      if (!n.parent) break;
      if (*n.parent == outer) return true;
      it = by_id.find(*n.parent);
    }
    return false;
  };
  // A line between a loop and a step inside it, or with a route of its own, keeps its ends. Its
  // ends are the nodes it is drawn between: a port's owner, not the port, which is no node.
  auto keeps_loop_ends = [&](std::string_view id, const std::string& source, const std::string& target) {
    return routed.contains(id) || source == target || inside(source, target) || inside(target, source);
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
    std::pair<LaidEnd, LaidEnd> out{end_of(source, true, true), end_of(target, false, true)};
    if (!loops.empty() && (loops.contains(out.first.node) || loops.contains(out.second.node)) &&
        !keeps_loop_ends(id, out.first.node, out.second.node))
      out = {end_of(source, true, false), end_of(target, false, false)};
    return out;
  };

  // The blocks that set edgeStyle, in order: usually none, so most lines look at none.
  std::vector<StyleRule> routing;
  for (const auto& s : view.styles)
    if (s.style.find("edgeStyle")) routing.push_back(s);
  // A kind's block routes the kinds built on it too; the index works each lineage out once.
  std::optional<RuleIndex> routing_index;
  if (!routing.empty()) routing_index.emplace(routing, view.kinds);
  // The notation each relationship kind comes down to, worked out once per kind: it says which
  // keyword the label carries (an import's «import»).
  std::map<std::string, std::string, std::less<>> notations;
  for (const auto& r : view.relationships) {
    // A line on a line is drawn once the line it ends on has its route (route_lines_on_lines).
    if (r.source.relationship || r.target.relationship) continue;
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
      if (it == notations.end())
        it = notations.emplace(*r.kind, relationship_notation(r, view.kinds, view.libraries)).first;
      notation = it->second;
    }
    e.label = measure.edge_label(r, relationship_classifier_line(r, notation));
    // The line's own style wins; without an edgeStyle there, the style blocks that apply to it
    // (`style calls { edgeStyle orthogonalEdgeStyle }`) say how it is routed.
    bool orthogonal = r.style && r.style->find("edgeStyle") ? is_orthogonal(r.style)
                      : routing.empty()                     ? false
                                                            : is_orthogonal(rule_style(*routing_index, r, Style{}));
    if (orthogonal) e.routing = EdgeRouting::Orthogonal;
    e.drawio_bends = r.style && r.style->find("edgeStyle");  // draw.io's own right angles, not a block's
    // Only the fixed engine places labels where the style says.
    if (fixed) e.label_anchor = label_anchor_of(r.style);
    // A line in a category set runs between the set's circle and its other end, and the stem
    // joins the circle to the end the lines share. A line that does not end on it keeps its own
    // route (library::unknown_references warns). A layered view ranks the supertypes above the
    // set and the set above the subtypes, as ER and EER draw them, so these lines are laid out
    // from their target.
    const std::string* c = category_of(r);
    if (const auto found = c ? shared.find(*c) : shared.end(); found != shared.end()) {
      const SharedEnd& end = found->second;
      const bool to_shared = end.target ? r.target.element == end.element : r.source.element == end.element;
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
    graph.edges.push_back(std::move(e));
  }
  // A line drawn as connectors: a node for each, in its end's container, and a short line between
  // the end and its connector, which carries the line's label at the source.
  if (!view.connectors.empty()) {
    // Read from the nodes so far, which the connectors' are added after.
    // A connector is in its end's container, and in the groups (lanes) its end is in.
    std::unordered_map<std::string_view, const LayoutNode*> node_of;
    for (const auto& n : graph.nodes) node_of.emplace(n.id, &n);
    std::vector<LayoutNode> added;
    for (const auto& c : view.connectors) {
      const Relationship& r = c.relationship;
      const Size size = connector_size(c.label, c.off_page(), measure);
      for (ConnectorEnd end : {ConnectorEnd::Source, ConnectorEnd::Target}) {
        const bool source = end == ConnectorEnd::Source;
        if (!(source ? c.source : c.target)) continue;
        const Endpoint& at = source ? r.source : r.target;
        if (at.relationship) continue;  // a line on a line is drawn by route_lines_on_lines
        // As any line's end (end_of). A loop's line leaves from its end limit and goes in at its
        // begin limit; its connector is outside the loop, even for a line to a step inside it,
        // so always.
        auto [element, row, port] = end_of(at.element, source, false);
        // A line in a category set reaches the set's circle at the end the set's lines share, as
        // it does when drawn whole: the stem goes on from there.
        const std::string* in_set = category_of(r);
        const auto set_end = in_set ? shared.find(*in_set) : shared.end();
        if (set_end != shared.end() && set_end->second.target != source &&
            at.element == set_end->second.element) {
          element = *in_set;
          row.reset();
          port.reset();
        }
        auto owner = node_of.find(element);
        if (owner == node_of.end()) continue;
        std::string id = connector_id(r.id, end);
        LayoutNode& node = added.emplace_back();
        node.id = id;
        node.width = size.width;
        node.height = size.height;
        node.parent = owner->second->parent;
        node.in = owner->second->in;
        LayoutEdge e;
        e.id = id;
        e.source = source ? element : id;
        e.target = source ? id : element;
        (source ? e.source_port : e.target_port) = std::move(port);
        (source ? e.source_row : e.target_row) = std::move(row);
        if ((source || c.off_page()) && measure.edge_label)
          e.label = measure.edge_label(r, relationship_classifier_line(r, view.kinds, view.libraries));
        graph.edges.push_back(std::move(e));
      }
    }
    graph.nodes.insert(graph.nodes.end(), std::make_move_iterator(added.begin()), std::make_move_iterator(added.end()));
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
  // The engines see a reversed line the other way round.
  for (auto& e : graph.edges)
    if (e.reversed) {
      std::swap(e.source, e.target);
      std::swap(e.source_port, e.target_port);
      std::swap(e.source_row, e.target_row);
    }
  graph.arcs.assign(arcs.begin(), arcs.end());
  graph.options = view.view.layout;
  return graph;
}

Box around_members(const std::vector<Box>& members, ContainerHeader header) {
  constexpr double kPad = 12, kHead = 18;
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
    return {x0 - pad.left, y0 - pad.top, x1 - x0 + pad.left + pad.right, y1 - y0 + pad.top + pad.bottom};
  }
  if (header == ContainerHeader::Side) return {x0 - kPad - kHead, y0 - kPad, x1 - x0 + 2 * kPad + kHead, y1 - y0 + 2 * kPad};
  return {x0 - kPad, y0 - kPad - kHead, x1 - x0 + 2 * kPad, y1 - y0 + 2 * kPad + kHead};
}

void place_groups(Geometry& geometry, const LayoutGraph& graph, const std::vector<bool>* boxed_lanes,
                  const std::unordered_set<std::string_view>* keep, const std::unordered_set<std::string_view>* only) {
  // Most views have no `in`.
  if (std::none_of(graph.nodes.begin(), graph.nodes.end(), [](const LayoutNode& v) { return !v.in.empty(); })) return;
  const std::size_t n = graph.nodes.size();
  std::unordered_map<std::string_view, std::size_t> index;
  index.reserve(n);
  for (std::size_t i = 0; i < n; ++i) index.emplace(graph.nodes[i].id, i);
  auto boxed = [&](std::size_t i) {
    if (only && !only->contains(graph.nodes[i].id)) return false;
    const Grouping g = graph.nodes[i].grouping;
    return g == Grouping::Around || (g == Grouping::Lane && (!boxed_lanes || (*boxed_lanes)[i]));
  };
  std::vector<std::vector<std::size_t>> members(n);  // group → its members, in one pass
  for (std::size_t m = 0; m < n; ++m)
    for (const auto& group : graph.nodes[m].in)
      if (auto it = index.find(group); it != index.end() && boxed(it->second)) members[it->second].push_back(m);
  // A group in a group is placed first, so the outer one goes round its box; whatever the order
  // they are declared in. A loop of groups in each other stops where it closes.
  std::vector<char> state(n, 0);  // 0 to do, 1 being placed, 2 placed
  auto place = [&](auto& self, std::size_t g) -> void {
    state[g] = 1;
    std::vector<Box> boxes;
    for (std::size_t m : members[g]) {
      if (!members[m].empty() && state[m] == 0) self(self, m);
      if (const Box* b = geometry.nodes.find(graph.nodes[m].id)) boxes.push_back(*b);
    }
    if (!boxes.empty()) geometry.nodes.set(graph.nodes[g].id, around_members(boxes, graph.nodes[g].header));
    state[g] = 2;
  };
  for (std::size_t g = 0; g < n; ++g)
    if (!members[g].empty() && state[g] == 0) place(place, g);
  // A group declared in a container stays inside it: the container grows round it, with its own
  // padding (room for its name), and so does each container round that one.
  for (std::size_t g = 0; g < n; ++g) {
    if (members[g].empty()) continue;
    const Box* placed = geometry.nodes.find(graph.nodes[g].id);
    if (!placed) continue;
    Box inner = *placed;
    for (std::optional<std::string> up = graph.nodes[g].parent; up;) {
      auto it = index.find(*up);
      if (it == index.end() || (keep && keep->contains(*up))) break;
      const Box* outer = geometry.nodes.find(*up);
      if (!outer) break;
      const ContainerPadding pad = container_padding(graph.nodes[it->second].header);
      const double x0 = std::min(outer->x, inner.x - pad.left), y0 = std::min(outer->y, inner.y - pad.top);
      const double x1 = std::max(outer->x + outer->width, inner.x + inner.width + pad.right);
      const double y1 = std::max(outer->y + outer->height, inner.y + inner.height + pad.bottom);
      inner = Box{x0, y0, x1 - x0, y1 - y0};
      geometry.nodes.set(*up, inner);
      up = graph.nodes[it->second].parent;
    }
  }
}

Geometry layout_around_groups(const LayoutGraph& graph, const std::function<Geometry(const LayoutGraph&)>& engine,
                              const GroupOptions& options) {
  const auto* keep = options.keep;
  // Most views have no `in`. A group with no member in the view keeps its slot, so it is drawn.
  std::unordered_set<std::string_view> named;
  for (const auto& v : graph.nodes) named.insert(v.in.begin(), v.in.end());
  if (named.empty()) return engine(graph);
  std::unordered_set<std::string_view> groups;
  for (const auto& v : graph.nodes)
    if (v.grouping != Grouping::None && named.contains(v.id) && !(keep && keep->contains(v.id))) groups.insert(v.id);
  if (groups.empty()) return engine(graph);
  LayoutGraph rest;
  rest.options = graph.options;
  rest.nodes.reserve(graph.nodes.size() - groups.size());
  for (const auto& v : graph.nodes)
    if (!groups.contains(v.id)) rest.nodes.push_back(v);
  std::vector<const LayoutEdge*> to_groups;
  for (const auto& e : graph.edges)
    if (groups.contains(e.source) || groups.contains(e.target)) to_groups.push_back(&e);
    else rest.edges.push_back(e);
  Geometry g = engine(rest);
  // Only the groups left out are placed: a group the engine placed (`keep`) stays where it is.
  place_groups(g, graph, nullptr, keep, &groups);
  if (to_groups.empty()) return g;
  // Lines to a group are drawn once the group is round its members: by the engine itself when it
  // can take every box as given (fixed), so they keep their `route`, or else as it draws lines.
  if (options.reroute) {
    // Only the lines to groups: the others are routed already, and each edge is routed on its own.
    LayoutGraph lines;
    lines.options = graph.options;
    lines.nodes = graph.nodes;
    lines.edges.reserve(to_groups.size());
    for (const LayoutEdge* e : to_groups) lines.edges.push_back(*e);
    Geometry again = options.reroute(lines, g);
    for (const LayoutEdge* e : to_groups)
      if (const EdgeRoute* r = again.edges.find(e->id)) g.edges.set(e->id, *r);
  } else {
    std::unordered_set<std::string_view> parents;
    for (const auto& v : graph.nodes)
      if (v.parent) parents.insert(*v.parent);
    std::vector<std::pair<std::string_view, const Box*>> leaves;
    for (const auto& v : graph.nodes)
      if (!parents.contains(v.id) && !groups.contains(v.id))
        if (const Box* b = g.nodes.find(v.id)) leaves.emplace_back(v.id, b);
    std::unordered_map<std::string_view, const LayoutNode*> by_id;
    for (const auto& v : graph.nodes) by_id.emplace(v.id, &v);
    auto side = [&](std::string_view node, const std::optional<std::string>& port) -> std::optional<PortSide> {
      if (!port) return std::nullopt;
      if (auto it = by_id.find(node); it != by_id.end())
        for (const auto& p : it->second->ports)
          if (p.id == *port) return p.side;
      return std::nullopt;
    };
    for (const LayoutEdge* e : to_groups) {
      const Box* s = g.nodes.find(e->source);
      const Box* t = g.nodes.find(e->target);
      if (!s || !t) continue;
      EdgeRoute r;
      std::vector<Box> obstacles;
      if (options.straight && e->routing != EdgeRouting::Orthogonal && !e->source_port && !e->target_port) {
        // As radial and force draw every other line: O(1), and the same look.
        const Point from = boundary_point(*s, center(*t)), to = boundary_point(*t, center(*s));
        r.points = {{round2(from.x), round2(from.y)}, {round2(to.x), round2(to.y)}};
      } else {
        // As tree and grid route every other line, round the leaves.
        for (const auto& [id, b] : leaves)
          if (id != e->source && id != e->target && !within(*b, *s) && !within(*b, *t)) obstacles.push_back(*b);
        r.points = route_edge(*s, *t, obstacles, side(e->source, e->source_port), side(e->target, e->target_port));
      }
      if (e->label) r.label = label_on_route(r.points, *e->label, obstacles);
      g.edges.set(e->id, std::move(r));
    }
  }
  for (const LayoutEdge* e : to_groups)
    if (const EdgeRoute* r = g.edges.find(e->id))
      for (const auto& p : r->points) {
        g.width = std::max(g.width, p.x);
        g.height = std::max(g.height, p.y);
      }
  return g;
}

namespace {

constexpr double kArcGap = 16;  ///< how far past its shared element's box an arc crosses its lines

/// Where a route first gets `radius` away from `centre`, walking it from its front; nothing when
/// it never does (a line too short to reach the arc).
std::optional<Point> crossing(const std::vector<Point>& route, Point centre, double radius) {
  auto away = [&](Point p) { return std::hypot(p.x - centre.x, p.y - centre.y); };
  for (std::size_t i = 1; i < route.size(); ++i) {
    const Point a = route[i - 1], b = route[i];
    if (away(b) < radius) continue;
    double lo = 0, hi = 1;
    for (int k = 0; k < 40; ++k) {
      const double mid = (lo + hi) / 2;
      (away({a.x + (b.x - a.x) * mid, a.y + (b.y - a.y) * mid}) < radius ? lo : hi) = mid;
    }
    return Point{a.x + (b.x - a.x) * hi, a.y + (b.y - a.y) * hi};
  }
  return std::nullopt;
}

/// The arc across `lines` near the element they all have at one end, or nothing when they have
/// none in common or fewer than two of them are drawn.
/// It is drawn `kArcGap` beyond the farthest of their ends at that element, so a line too short
/// to reach that far is not crossed; an arc that crosses fewer than two is left out.
std::optional<ArcGeometry> arc_across(const std::vector<const Relationship*>& lines, const Geometry& g) {
  std::vector<std::pair<const Relationship*, const EdgeRoute*>> routes;
  for (const Relationship* r : lines)
    if (const EdgeRoute* route = g.edges.find(r->id); route && route->points.size() >= 2) routes.emplace_back(r, route);
  if (routes.size() < 2) return std::nullopt;
  std::vector<const Relationship*> drawn;
  drawn.reserve(routes.size());
  for (const auto& [r, _] : routes) drawn.push_back(r);
  const ElementId* shared = common_end(drawn);
  if (!shared) return std::nullopt;
  const Box* box = g.nodes.find(*shared);
  if (!box) return std::nullopt;
  const Point centre = center(*box);
  // Each route, walked from its end at the shared element.
  std::vector<std::vector<Point>> walks;
  double radius = 0;
  for (const auto& [r, route] : routes) {
    std::vector<Point> walk = route->points;
    if (r->source.element != *shared) std::reverse(walk.begin(), walk.end());
    radius = std::max(radius, std::hypot(walk.front().x - centre.x, walk.front().y - centre.y));
    walks.push_back(std::move(walk));
  }
  radius += kArcGap;
  std::vector<std::pair<double, Point>> at;  // angle, crossing
  for (const auto& walk : walks)
    if (const auto p = crossing(walk, centre, radius)) at.emplace_back(std::atan2(p->y - centre.y, p->x - centre.x), *p);
  if (at.size() < 2) return std::nullopt;
  std::ranges::sort(at, {}, &std::pair<double, Point>::first);
  // The arc runs the short way round: it leaves out the widest gap between two crossings.
  constexpr double kTau = 2 * std::numbers::pi;
  std::size_t after_gap = 0;
  double widest = -1;
  for (std::size_t i = 0; i < at.size(); ++i) {
    const double next = i + 1 < at.size() ? at[i + 1].first : at.front().first + kTau;
    if (next - at[i].first > widest) {
      widest = next - at[i].first;
      after_gap = (i + 1) % at.size();
    }
  }
  std::rotate(at.begin(), at.begin() + static_cast<std::ptrdiff_t>(after_gap), at.end());
  const double margin = 8 / radius;  // the arc reaches a little past its outer lines
  const double from = at.front().first - margin;
  const double span = kTau - widest + 2 * margin;
  ArcGeometry arc;
  const int steps = std::max(8, static_cast<int>(std::ceil(span / 0.07)));
  for (int i = 0; i <= steps; ++i) {
    const double a = from + span * i / steps;
    arc.points.push_back({centre.x + radius * std::cos(a), centre.y + radius * std::sin(a)});
  }
  for (const auto& [angle, p] : at) arc.crossings.push_back(p);
  return arc;
}

/// Moves the stems of category sets out of the edges of `geometry` into its stems, carries the
/// sets' lines on to their circles, and places the exclusive arcs across their lines.
void place_sets(Geometry& geometry, const LayoutGraph& graph, const ResolvedView& view) {
  // A category set's lines are carried on to its circle, each from its neighbouring point; its
  // stem is kept apart from the lines, running from the circle. Only these lines are reversed.
  std::set<std::string_view, std::less<>> categories;
  for (const auto& e : graph.edges)
    if (e.stem) categories.insert(std::string_view(e.id).substr(kStemPrefix.size()));
  auto onto_circle = [&](std::string_view id, Point& end, Point toward) {
    const Box* b = geometry.nodes.find(id);
    if (!b) return;
    const Point c = center(*b);
    const double r = std::min(b->width, b->height) / 2;
    const double dx = toward.x - c.x, dy = toward.y - c.y, len = std::hypot(dx, dy);
    if (len <= r) return;
    end = {c.x + dx / len * r, c.y + dy / len * r};
  };
  if (!categories.empty()) {
    for (const auto& e : graph.edges) {
      // As written: source to target.
      const std::string& source = e.reversed ? e.target : e.source;
      const std::string& target = e.reversed ? e.source : e.target;
      const bool at_start = categories.count(source) > 0, at_end = categories.count(target) > 0;
      if (!at_start && !at_end) continue;
      const EdgeRoute* found = geometry.edges.find(e.id);
      if (!found || found->points.size() < 2) continue;
      EdgeRoute route = *found;
      auto& pts = route.points;
      if (e.reversed) std::reverse(pts.begin(), pts.end());  // as written again
      if (at_start) onto_circle(source, pts.front(), pts[1]);
      if (at_end) onto_circle(target, pts.back(), pts[pts.size() - 2]);
      if (!e.stem) {
        geometry.edges.set(e.id, std::move(route));
        continue;
      }
      // A union's stem is laid out from its subtype; it is drawn from the circle.
      const std::string_view set_id = std::string_view(e.id).substr(kStemPrefix.size());
      if (source != set_id) std::reverse(pts.begin(), pts.end());
      geometry.stems.set(std::string(set_id), std::move(route));
    }
    // The stems are no lines of the model: out of the edges in one pass (erase moves the rest).
    // Only the graph's stems: a relationship of the model may have an id that starts the same.
    geometry.edges.erase_if([&](const std::string& id, const EdgeRoute&) {
      return id.starts_with(kStemPrefix) && categories.contains(std::string_view(id).substr(kStemPrefix.size()));
    });
  }
  if (graph.arcs.empty()) return;
  std::map<std::string_view, std::vector<const Relationship*>, std::less<>> lines;
  for (const auto& id : graph.arcs) lines[id];
  for (const auto& r : view.relationships)
    for (const auto& g : r.member_of)
      if (auto it = lines.find(g); it != lines.end() && line_in(r, g)) it->second.push_back(&r);
  for (const auto& [id, members] : lines) {
    auto arc = arc_across(members, geometry);
    if (!arc) continue;
    constexpr double kDot = 5;  // room for the dots on it
    double x0 = kInf, y0 = kInf, x1 = -kInf, y1 = -kInf;
    for (const auto& p : arc->points) {
      x0 = std::min(x0, p.x);
      y0 = std::min(y0, p.y);
      x1 = std::max(x1, p.x);
      y1 = std::max(y1, p.y);
    }
    geometry.nodes.set(std::string(id), Box{x0 - kDot, y0 - kDot, x1 - x0 + 2 * kDot, y1 - y0 + 2 * kDot});
    geometry.arcs.set(std::string(id), std::move(*arc));
  }
}

}  // namespace

// ── hints.ts ──────────────────────────────────────────────────────────────────────────────────

namespace {

constexpr double kEps = 1;

bool placed(const Box& el, const Box& ref, Placement placement) {
  switch (placement) {
    case Placement::Below: return el.y >= ref.y + ref.height - kEps;
    case Placement::Above: return el.y + el.height <= ref.y + kEps;
    case Placement::RightOf: return el.x >= ref.x + ref.width - kEps;
    default: return el.x + el.width <= ref.x + kEps;
  }
}

}  // namespace

FlowDirections::FlowDirections(const LayoutGraph& graph, const std::vector<LayoutHint>& hints)
    : view_(graph.options.direction) {
  // Only the layered engine flows a container its own way (graph_layout's other engines).
  const std::string& algorithm = graph.options.algorithm;
  if (is_layout_algorithm(algorithm) && algorithm != "layered") return;
  for (const auto& h : hints)
    if (const auto* d = std::get_if<DirectionHint>(&h)) own_[d->element] = d->direction;  // the last one wins
  if (own_.empty()) return;  // most views: every level flows the view's way
  parent_.reserve(graph.nodes.size());
  for (const auto& v : graph.nodes)
    if (v.parent) parent_.emplace(v.id, *v.parent);
}

const std::string_view* FlowDirections::parent_of(std::string_view id) const {
  auto it = parent_.find(id);
  return it == parent_.end() ? nullptr : &it->second;
}

Direction FlowDirections::inside(std::string_view container) const {
  if (own_.empty()) return view_;
  // A loop of parents cannot happen: the graph's containers are the model's tree. The bound is
  // there all the same, so a malformed graph cannot hang the walk.
  std::size_t steps = parent_.size() + 1;
  for (const std::string_view* at = &container; at && steps-- > 0; at = parent_of(*at))
    if (auto own = own_.find(*at); own != own_.end()) return own->second;
  return view_;
}

Direction FlowDirections::around(std::string_view element) const {
  if (own_.empty()) return view_;
  const std::string_view* parent = parent_of(element);
  return parent ? inside(*parent) : view_;
}

Direction FlowDirections::between(std::string_view a, std::string_view b) const {
  if (own_.empty()) return view_;
  std::unordered_set<std::string_view> above_a;
  std::size_t steps = parent_.size() + 1;
  for (const std::string_view* at = parent_of(a); at && steps-- > 0; at = parent_of(*at)) above_a.insert(*at);
  steps = parent_.size() + 1;
  for (const std::string_view* at = parent_of(b); at && steps-- > 0; at = parent_of(*at))
    if (above_a.contains(*at)) return inside(*at);
  return view_;
}

namespace {

/// Whether the elements' centres go strictly forward across a flow that goes `direction`.
bool in_order(const Box& before, const Box& after, Direction direction) {
  const bool across_x = direction == Direction::Down || direction == Direction::Up;
  return across_x ? center(after).x > center(before).x : center(after).y > center(before).y;
}

}  // namespace

bool hint_satisfied(const LayoutHint& hint, const OrderedMap<Box>& nodes, const FlowDirections& flow) {
  const auto* order = std::get_if<OrderHint>(&hint);
  if (!order) return hint_satisfied(hint, nodes, flow.view());
  for (std::size_t i = 1; i < order->elements.size(); ++i) {
    const Box* a = nodes.find(order->elements[i - 1]);
    const Box* b = nodes.find(order->elements[i]);
    if (!a || !b || !in_order(*a, *b, flow.between(order->elements[i - 1], order->elements[i]))) return false;
  }
  return order->elements.empty() || nodes.find(order->elements.front()) != nullptr;
}

bool hint_satisfied(const LayoutHint& hint, const OrderedMap<Box>& nodes, Direction direction) {
  // Routes, sizes, turns, connectors and directions are applied as they are written, never weighed
  // against the layout.
  if (std::holds_alternative<RouteHint>(hint) || std::holds_alternative<SizeHint>(hint) ||
      std::holds_alternative<RotateHint>(hint) || std::holds_alternative<ConnectorHint>(hint) ||
      std::holds_alternative<DirectionHint>(hint))
    return true;
  if (const auto* h = std::get_if<PinHint>(&hint)) {
    const Box* el = nodes.find(h->element);
    const Box* ref = nodes.find(h->reference);
    return el && ref && placed(*el, *ref, h->placement);
  }
  if (const auto* h = std::get_if<PinAtHint>(&hint)) {
    const Box* el = nodes.find(h->element);
    return el && std::fabs(el->x - h->x) <= kEps && std::fabs(el->y - h->y) <= kEps;
  }
  const std::vector<ElementId>& ids =
      std::holds_alternative<AlignHint>(hint) ? std::get<AlignHint>(hint).elements : std::get<OrderHint>(hint).elements;
  std::vector<const Box*> boxes;
  for (const auto& id : ids) {
    const Box* b = nodes.find(id);
    if (!b) return false;
    boxes.push_back(b);
  }
  if (const auto* h = std::get_if<AlignHint>(&hint)) {
    std::vector<double> values;
    for (const Box* b : boxes) values.push_back(h->axis == Axis::Horizontal ? center(*b).y : center(*b).x);
    double hi = max_of(values.begin(), values.end(), [](double v) { return v; });
    double lo = min_of(values.begin(), values.end(), [](double v) { return v; });
    return hi - lo <= kEps;
  }
  bool across_x = direction == Direction::Down || direction == Direction::Up;
  for (std::size_t i = 1; i < boxes.size(); ++i) {
    double prev = across_x ? center(*boxes[i - 1]).x : center(*boxes[i - 1]).y;
    double cur = across_x ? center(*boxes[i]).x : center(*boxes[i]).y;
    if (!(cur > prev)) return false;
  }
  return true;
}

// ── route.ts ──────────────────────────────────────────────────────────────────────────────────

namespace {

constexpr double kRouteMargin = 12;
constexpr double kBendCost = 40;

enum class Side { North, South, East, West };

Point port_of(const Box& b, Side side) {
  switch (side) {
    case Side::North: return {b.x + b.width / 2, b.y};
    case Side::South: return {b.x + b.width / 2, b.y + b.height};
    case Side::East: return {b.x + b.width, b.y + b.height / 2};
    default: return {b.x, b.y + b.height / 2};
  }
}

Point stub(Point p, Side side, double d = kRouteMargin) {
  switch (side) {
    case Side::North: return {p.x, p.y - d};
    case Side::South: return {p.x, p.y + d};
    case Side::East: return {p.x + d, p.y};
    default: return {p.x - d, p.y};
  }
}

Box inflate(const Box& b, double m) { return {b.x - m, b.y - m, b.width + 2 * m, b.height + 2 * m}; }

inline bool crosses_box(Point a, Point b, const Box& box) {
  double x0 = std::min(a.x, b.x), x1 = std::max(a.x, b.x);
  double y0 = std::min(a.y, b.y), y1 = std::max(a.y, b.y);
  return x1 > box.x + 0.5 && x0 < box.x + box.width - 0.5 && y1 > box.y + 0.5 &&
         y0 < box.y + box.height - 0.5;
}

/// The binary heap of route.ts, reproduced exactly: ties pop in the same order as in TypeScript.
template <class T>
class MinHeap {
 public:
  [[nodiscard]] std::size_t size() const { return items_.size(); }
  void push(double key, T value) {
    items_.push_back({key, value});
    for (std::size_t i = items_.size() - 1; i > 0;) {
      std::size_t parent = (i - 1) >> 1;
      if (items_[parent].key <= items_[i].key) break;
      std::swap(items_[parent], items_[i]);
      i = parent;
    }
  }
  T pop() {
    T top = items_.front().value;
    Item last = items_.back();
    items_.pop_back();
    if (!items_.empty()) {
      items_[0] = last;
      for (std::size_t i = 0;;) {
        std::size_t l = 2 * i + 1, r = l + 1, m = i;
        if (l < items_.size() && items_[l].key < items_[m].key) m = l;
        if (r < items_.size() && items_[r].key < items_[m].key) m = r;
        if (m == i) break;
        std::swap(items_[m], items_[i]);
        i = m;
      }
    }
    return top;
  }

 private:
  struct Item {
    double key;
    T value;
  };
  std::vector<Item> items_;
};

/// The fewest bends a line between the ports `a` and `b` makes: simplify can fold a stub that
/// turns back, so the sides force nothing, and only ports that share neither x nor y need one.
int min_bends(Point a, Point b) { return std::fabs(a.x - b.x) < 0.01 || std::fabs(a.y - b.y) < 0.01 ? 0 : 1; }

/// Sides of `a` that face `b`, best first.
std::vector<Side> facing(const Box& a, const Box& b) {
  double dx = b.x + b.width / 2 - (a.x + a.width / 2);
  double dy = b.y + b.height / 2 - (a.y + a.height / 2);
  Side horizontal = dx >= 0 ? Side::East : Side::West;
  Side vertical = dy >= 0 ? Side::South : Side::North;
  std::vector<Side> out = std::fabs(dx) >= std::fabs(dy) ? std::vector<Side>{horizontal, vertical}
                                                         : std::vector<Side>{vertical, horizontal};
  for (Side s : {Side::North, Side::South, Side::East, Side::West})
    if (std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
  return out;
}

double path_cost(const std::vector<Point>& p) {
  double sum = 0;
  for (std::size_t i = 1; i < p.size(); ++i) sum += std::fabs(p[i].x - p[i - 1].x) + std::fabs(p[i].y - p[i - 1].y);
  return sum + kBendCost * std::max(0.0, static_cast<double>(p.size()) - 2);
}

}  // namespace

std::vector<Point> simplify(const std::vector<Point>& points) {
  std::vector<Point> out;
  for (const Point& p : points) {
    const Point* a = out.size() >= 2 ? &out[out.size() - 2] : nullptr;
    const Point* b = out.empty() ? nullptr : &out.back();
    if (b && std::fabs(b->x - p.x) < 0.01 && std::fabs(b->y - p.y) < 0.01) continue;
    if (a && b &&
        ((std::fabs(a->x - b->x) < 0.01 && std::fabs(b->x - p.x) < 0.01) ||
         (std::fabs(a->y - b->y) < 0.01 && std::fabs(b->y - p.y) < 0.01))) {
      out.back() = p;
    } else {
      out.push_back(p);
    }
  }
  return out;
}

namespace {

/// Whether `p` lies strictly inside `b`, off its outline.
bool strictly_inside(const Box& b, Point p) {
  return p.x > b.x && p.x < b.x + b.width && p.y > b.y && p.y < b.y + b.height;
}

/// A box the search keeps `clearance` clear of, in place of the common margin.
struct EndBlock {
  Box box;
  double clearance;
};

/// The block a search may not cross to keep `clearance` from `b`: one pixel short of the grid line
/// it runs on, and the bare box for no clearance (crosses_box allows running along its outline).
Box block_of(const Box& b, double clearance) { return clearance >= 1 ? inflate(b, clearance - 1) : b; }

/// shortest_orthogonal, keeping `margin` clear of the obstacles and each of `ends` its own
/// clearance.
std::optional<std::vector<Point>> shortest_orthogonal_by(Point from, Point to, const std::vector<Box>& obstacles,
                                                         double margin, std::span<const EndBlock> ends = {}) {
  std::vector<Box> blocks;
  blocks.reserve(obstacles.size() + ends.size());
  for (const auto& o : obstacles) blocks.push_back(inflate(o, margin - 1));
  for (const auto& e : ends) blocks.push_back(block_of(e.box, e.clearance));
  // A goal inside an obstacle cannot be reached (the last step into it would cross it); without
  // this the search walks the whole grid before it gives up. From the goal itself it is found at
  // once, so that is kept.
  auto holds_goal = [&](const Box& o) {
    return to.x > o.x + 0.5 && to.x < o.x + o.width - 0.5 && to.y > o.y + 0.5 && to.y < o.y + o.height - 0.5;
  };
  if ((from.x != to.x || from.y != to.y) && std::any_of(blocks.begin(), blocks.end(), holds_goal)) return std::nullopt;
  std::set<double> xs{from.x, to.x};
  std::set<double> ys{from.y, to.y};
  for (const auto& o : obstacles) {
    Box b = inflate(o, margin);
    xs.insert(b.x);
    xs.insert(b.x + b.width);
    ys.insert(b.y);
    ys.insert(b.y + b.height);
  }
  for (const auto& e : ends) {
    Box b = inflate(e.box, e.clearance);
    xs.insert(b.x);
    xs.insert(b.x + b.width);
    ys.insert(b.y);
    ys.insert(b.y + b.height);
  }
  std::vector<double> X(xs.begin(), xs.end());
  std::vector<double> Y(ys.begin(), ys.end());
  auto index_of = [](const std::vector<double>& v, double value) {
    return static_cast<long>(std::lower_bound(v.begin(), v.end(), value) - v.begin());
  };
  auto is_free = [&](Point a, Point b) {
    return std::none_of(blocks.begin(), blocks.end(), [&](const Box& o) { return crosses_box(a, b, o); });
  };

  // State: grid cell plus the direction we arrived in (0 = none, 1 = horizontal, 2 = vertical).
  const long ny = static_cast<long>(Y.size());
  auto key = [&](long i, long j, long d) { return (i * ny + j) * 3 + d; };
  long start = key(index_of(X, from.x), index_of(Y, from.y), 0);
  long goal_i = index_of(X, to.x), goal_j = index_of(Y, to.y);
  std::unordered_map<long, double> dist{{start, 0}};
  std::unordered_map<long, long> prev;
  MinHeap<long> heap;
  auto h = [&](long i, long j) { return std::fabs(X[i] - to.x) + std::fabs(Y[j] - to.y); };
  heap.push(h(goal_i, goal_j), start);

  static constexpr long kMoves[4][3] = {{1, 0, 1}, {-1, 0, 1}, {0, 1, 2}, {0, -1, 2}};
  while (heap.size() > 0) {
    long s = heap.pop();
    long d = s % 3;
    long cell = (s - d) / 3;
    long j = cell % ny;
    long i = (cell - j) / ny;
    double cost = dist.at(s);
    if (i == goal_i && j == goal_j) {
      std::vector<Point> path;
      for (long cur = s;;) {
        long c = (cur - cur % 3) / 3;
        long cj = c % ny;
        path.push_back({X[(c - cj) / ny], Y[cj]});
        auto it = prev.find(cur);
        if (it == prev.end()) break;
        cur = it->second;
      }
      std::reverse(path.begin(), path.end());
      return simplify(path);
    }
    Point here{X[i], Y[j]};
    for (const auto& move : kMoves) {
      long ni = i + move[0], nj = j + move[1], dir = move[2];
      if (ni < 0 || nj < 0 || ni >= static_cast<long>(X.size()) || nj >= ny) continue;
      Point there{X[ni], Y[nj]};
      if (!is_free(here, there)) continue;
      double step = std::fabs(there.x - here.x) + std::fabs(there.y - here.y) +
                    (d != 0 && d != dir ? kBendCost : 0);
      long next = key(ni, nj, dir);
      double nc = cost + step;
      auto known = dist.find(next);
      if (nc < (known == dist.end() ? kInf : known->second)) {
        dist[next] = nc;
        prev[next] = s;
        heap.push(nc + h(ni, nj), next);
      }
    }
  }
  return std::nullopt;
}

}  // namespace

std::optional<std::vector<Point>> shortest_orthogonal(Point from, Point to, const std::vector<Box>& obstacles) {
  return shortest_orthogonal_by(from, to, obstacles, kRouteMargin);
}

std::vector<Point> route_edge(const Box& source, const Box& target, const std::vector<Box>& obstacles) {
  return route_edge(source, target, obstacles, std::nullopt, std::nullopt);
}

namespace {

/// route_edge; `keep_ends` false routes as if the line's own boxes were not in its way (a caller
/// that has put them among the obstacles already).
std::vector<Point> route_between(const Box& source, const Box& target, const std::vector<Box>& obstacles,
                                 std::optional<PortSide> source_side, std::optional<PortSide> target_side,
                                 bool keep_ends) {
  auto to_side = [](PortSide p) {
    return p == PortSide::North ? Side::North : p == PortSide::South ? Side::South : p == PortSide::East ? Side::East : Side::West;
  };
  std::optional<std::vector<Point>> best;
  auto fs = facing(source, target);
  auto ft = facing(target, source);
  std::vector<Side> ss = source_side ? std::vector<Side>{to_side(*source_side)} : std::vector<Side>{fs[0], fs[1]};
  std::vector<Side> ts = target_side ? std::vector<Side>{to_side(*target_side)} : std::vector<Side>{ft[0], ft[1]};
  // A line held to a side (a port's) where shapes stand closer than the margin, so that a stub of
  // its falls in another shape's margin, also tries narrower ones, each at a bend's cost, rather
  // than going a long way round or straight through them. Any other line keeps the full margin.
  const Box source_margin = inflate(source, kRouteMargin - 1), target_margin = inflate(target, kRouteMargin - 1);
  auto boxed_in = [&] {
    for (Side s : ss)
      for (Side t : ts)
        for (Point p : {stub(port_of(source, s), s), stub(port_of(target, t), t)}) {
          // The other end boxes a stub in as much as any shape does, when the line keeps clear of
          // it (at the cost of searching the narrower margins too).
          if (keep_ends && (strictly_inside(source_margin, p) || strictly_inside(target_margin, p)))
            return true;
          for (const auto& o : obstacles)
            if (strictly_inside(inflate(o, kRouteMargin - 1), p)) return true;
        }
    return false;
  };
  const bool narrower = (source_side || target_side) && boxed_in();
  double best_cost = kInf;
  // The line's own ends are in its way too: without them it could run through the target to a
  // port on its far side, or out of the source's back. Each end keeps the widest clearance up to
  // the margin that leaves the other end's stub outside it; an end that holds the stub (the boxes
  // overlap, or one holds the other) is no obstacle. Only a line with no way round its ends at
  // all, through every pair of sides, is routed as if they were not there.
  auto search = [&](bool keep_ends_clear, bool last_resort) {
    double penalty = 0;
    for (double margin : {kRouteMargin, kRouteMargin / 2, kRouteMargin / 4}) {
      for (Side s : ss) {
        for (Side t : ts) {
          Point a = port_of(source, s);
          Point b = port_of(target, t);
          // No path beats its length and the bends its sides force; one that cannot beat the best
          // is not searched.
          if (std::fabs(a.x - b.x) + std::fabs(a.y - b.y) + kBendCost * min_bends(a, b) + penalty >= best_cost)
            continue;
          const Point from = stub(a, s, margin), to = stub(b, t, margin);
          std::array<EndBlock, 2> ends{};
          std::size_t n = 0;
          auto keep_clear = [&](const Box& end, Point other_stub) {
            for (double c : {margin, margin / 2, margin / 4, 0.0})
              if (!strictly_inside(block_of(end, c), other_stub)) {
                ends[n++] = {end, c};
                return;
              }
          };
          if (keep_ends_clear) {
            keep_clear(source, to);
            keep_clear(target, from);
            // A pair whose stub lies in the other end can only cross it: it is left to the search
            // without the ends, so that it does not beat a pair that keeps both clear.
            if (n < 2) continue;
          }
          auto middle = shortest_orthogonal_by(from, to, obstacles, margin, std::span(ends.data(), n));
          if (!middle) continue;
          std::vector<Point> joined{a};
          joined.insert(joined.end(), middle->begin(), middle->end());
          joined.push_back(b);
          auto path = simplify(joined);
          const double cost = path_cost(path) + penalty;
          if (cost < best_cost) {
            best_cost = cost;
            best = std::move(path);
          }
        }
      }
      // The search through the ends is a last resort: the full margin only.
      if (!narrower || last_resort) break;
      penalty += kBendCost;
    }
  };
  search(keep_ends, false);
  if (!best && keep_ends) search(false, true);
  if (best) return *best;
  Point a = port_of(source, ss.front());
  Point b = port_of(target, ts.front());
  return simplify({a, {a.x, b.y}, b});
}

}  // namespace

std::vector<Point> route_edge(const Box& source, const Box& target, const std::vector<Box>& obstacles,
                              std::optional<PortSide> source_side, std::optional<PortSide> target_side) {
  return route_between(source, target, obstacles, source_side, target_side, true);
}

std::vector<Point> route_line(const LayoutEdge& e, const Box& source, const Box& target,
                              const std::vector<Box>& obstacles, std::optional<PortSide> source_side,
                              std::optional<PortSide> target_side) {
  const bool source_limit = is_loop_port(e.source_port), target_limit = is_loop_port(e.target_port);
  if (!source_limit && !target_limit) return route_edge(source, target, obstacles, source_side, target_side);
  if (source_limit) source_side = loop_port_side(*e.source_port);
  if (target_limit) target_side = loop_port_side(*e.target_port);
  std::vector<Box> around = obstacles;
  around.push_back(source);
  around.push_back(target);
  return route_between(source, target, around, source_side, target_side, false);
}

Box label_on_route(const std::vector<Point>& points, Size size, const std::vector<Box>& obstacles) {
  struct Segment {
    Point a, b;
    double len;
  };
  std::vector<Segment> segments;
  for (std::size_t i = 1; i < points.size(); ++i)
    segments.push_back({points[i - 1], points[i], std::hypot(points[i].x - points[i - 1].x, points[i].y - points[i - 1].y)});
  std::stable_sort(segments.begin(), segments.end(), [](const Segment& p, const Segment& q) { return q.len < p.len; });
  auto box_for = [&](const Segment& s) {
    return Box{(s.a.x + s.b.x) / 2 - size.width / 2, (s.a.y + s.b.y) / 2 - size.height / 2, size.width, size.height};
  };
  auto clear = [&](const Box& l) {
    return std::none_of(obstacles.begin(), obstacles.end(), [&](const Box& o) { return overlaps(l, o); });
  };
  if (segments.empty()) {
    double px = points.empty() ? 0 : points[0].x;
    double py = points.empty() ? 0 : points[0].y;
    return {px - size.width / 2, py - size.height / 2, size.width, size.height};
  }
  for (const auto& s : segments) {
    Box b = box_for(s);
    if (clear(b)) return b;
  }
  return box_for(segments.front());
}

// ── fixed.ts ──────────────────────────────────────────────────────────────────────────────────

Point boundary_point(const Box& b, Point toward) {
  Point c = center(b);
  double dx = toward.x - c.x;
  double dy = toward.y - c.y;
  if (dx == 0 && dy == 0) return c;
  double sx = dx == 0 ? kInf : b.width / 2 / std::fabs(dx);
  double sy = dy == 0 ? kInf : b.height / 2 / std::fabs(dy);
  double s = std::min(sx, sy);
  return {c.x + dx * s, c.y + dy * s};
}

Point rotate_point(Point p, Point about, double degrees) {
  if (degrees == 0) return p;
  double r = degrees * 3.14159265358979323846 / 180;
  double c = std::cos(r), s = std::sin(r);
  double dx = p.x - about.x, dy = p.y - about.y;
  return {about.x + dx * c - dy * s, about.y + dx * s + dy * c};
}

Box rotated_bounds(const Box& b, double degrees) {
  if (degrees == 0) return b;
  double r = degrees * 3.14159265358979323846 / 180;
  double c = std::fabs(std::cos(r)), s = std::fabs(std::sin(r));
  double w = b.width * c + b.height * s, h = b.width * s + b.height * c;
  Point m = center(b);
  return {m.x - w / 2, m.y - h / 2, w, h};
}

Point boundary_point(const Box& b, Point toward, double degrees) {
  if (degrees == 0) return boundary_point(b, toward);
  Point c = center(b);
  return rotate_point(boundary_point(b, rotate_point(toward, c, -degrees)), c, degrees);
}

std::map<std::string, double, std::less<>> view_rotations(const LayoutGraph& graph,
                                                          const std::vector<LayoutHint>& hints) {
  std::set<std::string, std::less<>> parents;
  for (const auto& n : graph.nodes)
    if (n.parent) parents.insert(*n.parent);
  std::map<std::string, double, std::less<>> out;
  for (const auto& h : hints)
    if (const auto* turn = std::get_if<RotateHint>(&h)) {
      // Normalised to (-180, 180]; whole turns are no turn at all.
      double d = std::fmod(turn->degrees, 360);
      if (d > 180) d -= 360;
      if (d <= -180) d += 360;
      if (parents.count(turn->element)) continue;
      if (d == 0) out.erase(turn->element);
      else out[turn->element] = d;
    }
  for (auto it = out.begin(); it != out.end();) {
    bool known = std::any_of(graph.nodes.begin(), graph.nodes.end(), [&](const LayoutNode& n) { return n.id == it->first; });
    it = known ? std::next(it) : out.erase(it);
  }
  return out;
}

namespace {

constexpr double kGap = 40;

Point relative(const Box& b, const Point2& p) { return {b.x + p.x * b.width, b.y + p.y * b.height}; }

/// Inserts corners so consecutive points are joined by horizontal and vertical segments.
std::vector<Point> orthogonalize(const std::vector<Point>& points) {
  std::vector<Point> out;
  for (const Point& p : points) {
    if (!out.empty() && out.back().x != p.x && out.back().y != p.y) out.push_back({p.x, out.back().y});
    out.push_back(p);
  }
  return simplify(out);
}

/// How far a right-angled line runs straight out of a fixed end before it turns (draw.io's jetty).
constexpr double kPortJetty = 20;

/// The side of its box a fixed end (0..1 of the box) is on: 'w', 'e', 'n' or 's'; 0 for a
/// corner or a spot inside.
char side_of(Point2 port) {
  const bool w = port.x == 0, e = port.x == 1, n = port.y == 0, s = port.y == 1;
  if ((w || e) == (n || s)) return 0;
  return w ? 'w' : e ? 'e' : n ? 'n' : 's';
}

/// Makes a right-angled line meet a fixed end on one side of its box square to that side: when
/// the segment into `points.back()` (the end at `port`, 0..1 of its box) runs along the side, or comes
/// from inside the box, the line turns `kPortJetty` out from the side and comes straight in. An
/// end at a corner, or inside the box, is left as it is.
void square_to_port(std::vector<Point>& points, Point2 port) {
  if (points.size() < 2) return;
  const char side = side_of(port);
  if (!side) return;  // a corner, or not on a side
  const bool west = side == 'w', east = side == 'e', north = side == 'n', south = side == 's';
  const Point end = points.back();
  const Point prev = points[points.size() - 2];
  const double nx = west ? -1 : east ? 1 : 0, ny = north ? -1 : south ? 1 : 0;
  // Already square: the line before the end lies straight out from the side.
  if (nx != 0 ? prev.y == end.y && (prev.x - end.x) * nx > 0 : prev.x == end.x && (prev.y - end.y) * ny > 0) return;
  const Point jetty{end.x + nx * kPortJetty, end.y + ny * kPortJetty};
  points.pop_back();
  if (nx != 0) points.push_back({jetty.x, prev.y});
  else points.push_back({prev.x, jetty.y});
  points.push_back(jetty);
  points.push_back(end);
  points = simplify(points);
}

/// draw.io's right-angled line with no waypoints into a side its `to` fixes, from a box that
/// faces that side (draw.io's OrthConnector in its simplest case): out of the facing side of
/// `source` (at `exit` when it is on that side, else its middle), across to halfway, then on
/// to the end. Nothing when the boxes do not face each other that way.
std::optional<std::vector<Point>> facing_route(const Box& source, const Box& target, Point2 entry,
                                               std::optional<Point2> exit) {
  const char in = side_of(entry);
  if (!in) return std::nullopt;
  const char out = in == 'w' ? 'e' : in == 'e' ? 'w' : in == 'n' ? 's' : 'n';
  if (exit && side_of(*exit) != out) return std::nullopt;
  const Point end = relative(target, entry);
  const Point start = exit ? relative(source, *exit)
                      : out == 'e' ? Point{source.x + source.width, source.y + source.height / 2}
                      : out == 'w' ? Point{source.x, source.y + source.height / 2}
                      : out == 's' ? Point{source.x + source.width / 2, source.y + source.height}
                                   : Point{source.x + source.width / 2, source.y};
  const bool across = in == 'w' || in == 'e';
  // The line must run forward, out of one side and into the other.
  const double gap = across ? end.x - start.x : end.y - start.y;
  if ((in == 'w' || in == 'n') ? gap <= 0 : gap >= 0) return std::nullopt;
  const double mid = across ? (start.x + end.x) / 2 : (start.y + end.y) / 2;
  const std::vector<Point> points = across ? std::vector<Point>{start, {mid, start.y}, {mid, end.y}, end}
                                           : std::vector<Point>{start, {start.x, mid}, {end.x, mid}, end};
  return simplify(points);
}

bool spans_x(const Box& b, double x) { return x >= b.x && x <= b.x + b.width; }
bool spans_y(const Box& b, double y) { return y >= b.y && y <= b.y + b.height; }
bool contains(const Box& b, Point p) { return spans_x(b, p.x) && spans_y(b, p.y); }

/// The bends of a right-angled line through waypoints, as draw.io's SegmentConnector puts them
/// (orthogonalEdgeStyle with waypoints): each waypoint sets the position of one segment, the
/// segments turn alternately, and whether the first runs horizontally or vertically comes from
/// where the first waypoint lies against the source (or, failing that, the last against the
/// target). `p0` and `pe` are fixed ends (a line's `from` and `to`); without one the end floats
/// on its box. The ends themselves are not in the result.
std::vector<Point> segment_bends(const Box& source, const Box& target, std::optional<Point> p0, std::optional<Point> pe,
                                 std::vector<Point> hints) {
  constexpr double kTol = 1;
  std::vector<Point> result;
  result.reserve(hints.size() + 2);
  auto push = [&](Point p) {
    if (result.empty() || std::abs(result.back().x - p.x) >= kTol || std::abs(result.back().y - p.y) >= kTol)
      result.push_back(p);
  };
  Point pt = p0 ? *p0 : center(source);
  if (hints.empty()) return result;
  // Waypoints within a pixel of a fixed end line up with it.
  if (p0) {
    if (std::abs(hints.front().x - p0->x) < kTol) hints.front().x = p0->x;
    if (std::abs(hints.front().y - p0->y) < kTol) hints.front().y = p0->y;
  }
  if (pe) {
    if (std::abs(hints.back().x - pe->x) < kTol) hints.back().x = pe->x;
    if (std::abs(hints.back().y - pe->y) < kTol) hints.back().y = pe->y;
  }
  Point hint = hints.front();
  bool horizontal = true;
  {
    const Box* term = p0 ? nullptr : &source;
    std::optional<Point> fixed = p0;
    Point current = hint;
    for (int i = 0; i < 2; ++i) {
      const bool fixed_vert = fixed && fixed->x == current.x;
      const bool fixed_hoz = fixed && fixed->y == current.y;
      const bool in_hoz = term && spans_y(*term, current.y);
      const bool in_vert = term && spans_x(*term, current.x);
      const bool hoz_chan = fixed_hoz || (!fixed && in_hoz);
      const bool vert_chan = fixed_vert || (!fixed && in_vert);
      // A waypoint in both channels of a floating end, or on a fixed end, says nothing: the
      // other end decides.
      if (!(i == 0 && ((hoz_chan && vert_chan) || (fixed_vert && fixed_hoz)))) {
        if (vert_chan || hoz_chan) {
          horizontal = hoz_chan;
          if (i == 1) horizontal = hints.size() % 2 == 0 ? hoz_chan : vert_chan;  // worked back from the target
          break;
        }
      }
      if (i == 1) break;  // both ends asked; the first may have taken the only waypoint
      term = pe ? nullptr : &target;
      fixed = pe;
      current = hints.back();
      if (fixed_vert && fixed_hoz) hints.erase(hints.begin());
    }
  }
  if (horizontal && ((p0 && p0->y != hint.y) || (!p0 && !spans_y(source, hint.y))))
    push({pt.x, hint.y});
  else if (!horizontal &&
           ((p0 && p0->x != hint.x) || (!p0 && !spans_x(source, hint.x))))
    push({hint.x, pt.y});
  auto take = [&](const Point& h) {
    if (horizontal) pt.y = h.y;
    else pt.x = h.x;
  };
  take(hint);
  for (const Point& h : hints) {
    horizontal = !horizontal;
    hint = h;
    take(hint);
    push(pt);
  }
  const Point end = pe ? *pe : center(target);
  if (horizontal && ((pe && pe->y != hint.y) || (!pe && !spans_y(target, hint.y))))
    push({end.x, hint.y});
  else if (!horizontal &&
           ((pe && pe->x != hint.x) || (!pe && !spans_x(target, hint.x))))
    push({hint.x, end.y});
  // Bends inside a floating end's box are dropped, all but the first and the last, as draw.io
  // drops them.
  if (!p0 && result.size() > 1) {
    auto keep = std::find_if(result.begin() + 1, result.end(), [&](Point p) { return !contains(source, p); });
    result.erase(result.begin() + 1, keep);
  }
  if (!pe)
    while (result.size() > 1 && contains(target, result.back())) result.pop_back();
  // A last bend within a pixel of a fixed end is the end, and the bend before it lines up with it.
  if (pe && !result.empty() && std::abs(pe->x - result.back().x) <= kTol && std::abs(pe->y - result.back().y) <= kTol) {
    result.pop_back();
    if (!result.empty()) {
      if (std::abs(result.back().x - pe->x) < kTol) result.back().x = pe->x;
      if (std::abs(result.back().y - pe->y) < kTol) result.back().y = pe->y;
    }
  }
  return result;
}

/// Where a right-angled line leaves a floating end towards `next`, as draw.io's orthogonal
/// perimeters put it: straight above, below or beside `next` when the box spans it, else towards
/// its centre. On the box's edge; clip_to_outlines carries it on to a round outline.
Point orthogonal_end(const Box& b, Point next) {
  const Point c = center(b);
  if (spans_x(b, next.x) && !spans_y(b, next.y)) return {next.x, next.y < c.y ? b.y : b.y + b.height};
  if (spans_y(b, next.y) && !spans_x(b, next.x)) return {next.x < c.x ? b.x : b.x + b.width, next.y};
  return boundary_point(b, next);
}

}  // namespace

Geometry fixed_layout(const LayoutGraph& graph, const std::vector<LayoutHint>& hints) {
  std::map<std::string, const PinAtHint*, std::less<>> pins;
  std::map<std::string, const RouteHint*, std::less<>> routes;
  for (const auto& h : hints) {
    if (const auto* p = std::get_if<PinAtHint>(&h)) pins[p->element] = p;
    else if (const auto* r = std::get_if<RouteHint>(&h)) routes[r->relationship] = r;
  }
  // Parents in the order their first child appears, as a JavaScript Map keeps them.
  std::vector<std::pair<std::string, std::vector<std::string>>> children;
  auto children_of = [&](std::string_view id) -> std::vector<std::string>* {
    for (auto& [k, v] : children)
      if (k == id) return &v;
    return nullptr;
  };
  // Adornments are placed on their parents last; they neither make a container nor size one.
  std::unordered_set<std::string_view> ids;
  std::unordered_map<std::string_view, ContainerHeader> headers;
  for (const auto& n : graph.nodes) {
    ids.insert(n.id);
    if (n.header != ContainerHeader::Top) headers.emplace(n.id, n.header);
  }
  std::vector<bool> is_adornment(graph.nodes.size());
  for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
    const auto& n = graph.nodes[i];
    is_adornment[i] = n.anchor && n.parent && ids.count(*n.parent);
  }
  std::unordered_map<std::string_view, const LayoutNode*> adornments;
  for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
    const auto& n = graph.nodes[i];
    if (is_adornment[i]) {
      adornments.emplace(n.id, &n);
      continue;
    }
    if (!n.parent) continue;
    if (auto* kids = children_of(*n.parent))
      kids->push_back(n.id);
    else
      children.push_back({*n.parent, {n.id}});
  }

  Geometry g;
  auto& nodes = g.nodes;
  for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
    const auto& n = graph.nodes[i];
    if (is_adornment[i]) continue;
    auto pin = pins.find(n.id);
    if (pin != pins.end())
      nodes.set(n.id, Box{pin->second->x, pin->second->y, pin->second->width.value_or(n.width),
                          pin->second->height.value_or(n.height)});
  }
  // Unpinned leaves go in a row under everything that is pinned.
  double bottom = max_of(nodes.begin(), nodes.end(), [](const Box& b) { return b.y + b.height; }, 0);
  double cursor = 0;
  for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
    const auto& n = graph.nodes[i];
    if (nodes.contains(n.id) || children_of(n.id) || is_adornment[i]) continue;
    nodes.set(n.id, Box{cursor, bottom + kGap, n.width, n.height});
    cursor += n.width + kGap;
  }
  // Unpinned containers wrap their children, innermost first.
  std::function<int(const std::string&)> depth = [&](const std::string& id) {
    for (const auto& n : graph.nodes)
      if (n.id == id) return n.parent ? 1 + depth(*n.parent) : 0;
    return 0;
  };
  std::vector<std::string> parents;
  for (const auto& [k, _] : children) parents.push_back(k);
  std::stable_sort(parents.begin(), parents.end(),
                   [&](const std::string& a, const std::string& b) { return depth(b) < depth(a); });
  for (const auto& id : parents) {
    if (nodes.contains(id)) continue;
    std::vector<Box> kids;
    for (const auto& k : *children_of(id))
      if (const Box* b = nodes.find(k)) kids.push_back(*b);
    if (kids.empty()) continue;
    const auto header = headers.find(id);
    const ContainerPadding pad = container_padding(header == headers.end() ? ContainerHeader::Top : header->second);
    double x0 = min_of(kids.begin(), kids.end(), [](const Box& k) { return k.x; }) - pad.left;
    double y0 = min_of(kids.begin(), kids.end(), [](const Box& k) { return k.y; }) - pad.top;
    double x1 = max_of(kids.begin(), kids.end(), [](const Box& k) { return k.x + k.width; }) + pad.right;
    double y1 = max_of(kids.begin(), kids.end(), [](const Box& k) { return k.y + k.height; }) + pad.bottom;
    nodes.set(id, Box{x0, y0, x1 - x0, y1 - y0});
  }
  // Adornments on the spot of their parent's box, a carrier before what it carries (an adornment
  // can carry one). Its size is its own (`size`); a `pin … at` does not move it off its parent.
  // In graph order, so the boxes come out in the same order every time.
  auto place = [&](auto& self, const LayoutNode& n) -> void {
    if (!adornments.erase(n.id)) return;  // placed already
    if (auto it = adornments.find(*n.parent); it != adornments.end()) self(self, *it->second);
    if (const Box* parent = nodes.find(*n.parent))
      nodes.set(n.id, anchored_box(*n.anchor, *parent, Size{n.width, n.height}));
  };
  for (std::size_t i = 0; i < graph.nodes.size(); ++i)
    if (is_adornment[i]) place(place, graph.nodes[i]);

  const auto rotations = view_rotations(graph, hints);
  auto turn = [&](const std::string& id) {
    auto it = rotations.find(id);
    return it == rotations.end() ? 0.0 : it->second;
  };
  for (const auto& [id, degrees] : rotations) g.rotations.set(id, degrees);

  // What a line goes round: a box with nothing in it. A group its members are `in` (a lane) is
  // a region lines cross, as they cross a container's outline to reach what it holds.
  std::vector<std::string> leaves;
  for (const auto& n : graph.nodes)
    if (!children_of(n.id) && n.grouping == Grouping::None) leaves.push_back(n.id);
  for (const auto& e : graph.edges) {
    const Box* s = nodes.find(e.source);
    const Box* t = nodes.find(e.target);
    if (!s || !t) continue;
    // A line on a loop's limit is routed round the loop, however the view routes its lines.
    const bool on_limit = is_loop_port(e.source_port) || is_loop_port(e.target_port);
    auto route_it = routes.find(e.id);
    const RouteHint* route = route_it == routes.end() ? nullptr : route_it->second;
    std::vector<Point> via;
    if (route)
      for (const auto& p : route->points) via.push_back({p.x, p.y});
    std::vector<Point> points;
    // A right-angled line meets a side it is fixed to square to it, at either end.
    auto square_ends = [&](std::vector<Point>& line) {
      if (route && route->entry) square_to_port(line, *route->entry);
      if (route && route->exit) {
        std::ranges::reverse(line);
        square_to_port(line, *route->exit);
        std::ranges::reverse(line);
      }
    };
    // An imported right-angled line with no waypoints into a side, bent halfway as draw.io bends
    // it when its boxes face each other.
    auto facing_line = e.routing == EdgeRouting::Orthogonal && e.drawio_bends && via.empty() && route &&
                                route->entry && turn(e.source) == 0 && turn(e.target) == 0
                            ? facing_route(*s, *t, *route->entry, route->exit)
                            : std::nullopt;
    if ((e.routing == EdgeRouting::Orthogonal || on_limit) && via.empty() && !(route && route->exit) &&
        !(route && route->entry)) {
      const Box sb = rotated_bounds(*s, turn(e.source)), tb = rotated_bounds(*t, turn(e.target));
      std::vector<Box> obstacles;
      for (const auto& id : leaves) {
        if (id == e.source || id == e.target) continue;
        const Box o = rotated_bounds(*nodes.find(id), turn(id));
        // A group round an end, or a member inside a group at an end, is not in the way.
        if (within(sb, o) || within(tb, o) || within(o, sb) || within(o, tb)) continue;
        obstacles.push_back(o);
      }
      points = route_line(e, sb, tb, obstacles);
    } else if (facing_line) {
      // An imported right-angled line with no waypoints, between two boxes that face each other.
      points = std::move(*facing_line);
    } else if (e.routing == EdgeRouting::Orthogonal && e.drawio_bends && !via.empty() && turn(e.source) == 0 &&
               turn(e.target) == 0) {
      // An imported line at right angles through waypoints, bent as draw.io bends it. Other lines
      // pass through each of theirs (docs/guide/fixed-views.md), as the canvas writes them.
      std::optional<Point> p0, pe;
      if (route && route->exit) p0 = relative(*s, *route->exit);
      if (route && route->entry) pe = relative(*t, *route->entry);
      std::vector<Point> bends = segment_bends(*s, *t, p0, pe, std::move(via));
      points.push_back(p0 ? *p0 : orthogonal_end(*s, bends.empty() ? (pe ? *pe : center(*t)) : bends.front()));
      points.insert(points.end(), bends.begin(), bends.end());
      points.push_back(pe ? *pe : orthogonal_end(*t, bends.empty() ? points.front() : bends.back()));
      points = orthogonalize(points);
      square_ends(points);
    } else {
      // On a turned box, `from` and `to` turn with it, and lines meet its turned outline.
      double ts = turn(e.source), tt = turn(e.target);
      Point start = route && route->exit ? rotate_point(relative(*s, *route->exit), center(*s), ts)
                                         : boundary_point(*s, via.empty() ? center(*t) : via.front(), ts);
      Point end = route && route->entry ? rotate_point(relative(*t, *route->entry), center(*t), tt)
                                        : boundary_point(*t, via.empty() ? center(*s) : via.back(), tt);
      points.push_back(start);
      points.insert(points.end(), via.begin(), via.end());
      points.push_back(end);
      if (e.routing == EdgeRouting::Orthogonal) {
        points = orthogonalize(points);
        if (ts == 0 && tt == 0) square_ends(points);
      }
    }
    EdgeRoute r;
    if (e.label) r.label = e.label_anchor ? label_at(points, *e.label, *e.label_anchor) : label_on_route(points, *e.label);
    r.points = std::move(points);
    g.edges.set(e.id, std::move(r));
  }

  double width = 0, height = 0;
  for (const auto& id : nodes.keys()) {
    Box b = rotated_bounds(*nodes.find(id), turn(id));
    width = std::max(width, b.x + b.width);
    height = std::max(height, b.y + b.height);
  }
  for (const auto& r : g.edges)
    for (const auto& p : r.points) {
      width = std::max(width, p.x);
      height = std::max(height, p.y);
    }
  g.width = width;
  g.height = height;
  for (const auto& h : hints) {
    if (std::holds_alternative<RouteHint>(h) || std::holds_alternative<PinAtHint>(h)) continue;
    if (!hint_satisfied(h, nodes, graph.options.direction)) g.ignored_hints.push_back(h);
  }
  return g;
}

namespace {

/// How far a point lies outside a node's outline: > 0 outside, <= 0 on or inside. Only shapes
/// whose outline leaves the box's edges are handled; others return nullopt.
std::optional<double> outside(const std::string& shape, const Box& b, Point p, double degrees = 0) {
  double cx = b.x + b.width / 2, cy = b.y + b.height / 2;
  if (degrees != 0) {
    // In the shape's own, unturned frame; a turned box's outline leaves its bounds whatever the shape.
    p = rotate_point(p, {cx, cy}, -degrees);
    if (auto o = outside(shape, b, p)) return o;
    return std::max(std::abs(p.x - cx) / (b.width / 2), std::abs(p.y - cy) / (b.height / 2)) - 1;
  }
  if (shape == "rhombus")
    return std::abs(p.x - cx) / (b.width / 2) + std::abs(p.y - cy) / (b.height / 2) - 1;
  if (shape == "ellipse") {
    double dx = (p.x - cx) / (b.width / 2), dy = (p.y - cy) / (b.height / 2);
    return dx * dx + dy * dy - 1;
  }
  if (shape == "circle" || shape == "interface" || shape == "category") {
    double r = std::min(b.width, b.height) / 2;
    return std::hypot(p.x - cx, p.y - cy) / r - 1;
  }
  return std::nullopt;
}

/// Moves a route's end from the box's edge onto the outline: along the end segment, away from
/// its neighbour `from`, to where it first meets the shape. Leaves it when the line misses.
void clip_end(Point& end, Point from, const std::string& shape, const Box& b, double degrees = 0) {
  auto outside = [&](const std::string& sh, const Box& box, Point p) { return dd::outside(sh, box, p, degrees); };
  if (!outside(shape, b, end) || *outside(shape, b, end) <= 0) return;
  double dx = end.x - from.x, dy = end.y - from.y, len = std::hypot(dx, dy);
  if (len == 0) return;
  dx /= len;
  dy /= len;
  auto at = [&](double t) { return Point{end.x + dx * t, end.y + dy * t}; };
  double reach = b.width + b.height, step = 0.5, lo = 0, hi = -1;
  for (double t = step; t <= reach; t += step)
    if (*outside(shape, b, at(t)) <= 0) {
      hi = t;
      lo = t - step;
      break;
    }
  if (hi < 0) return;
  for (int i = 0; i < 30; ++i) {
    double mid = (lo + hi) / 2;
    (*outside(shape, b, at(mid)) <= 0 ? hi : lo) = mid;
  }
  Point p = at(hi);
  end = {round2(p.x), round2(p.y)};
}

}  // namespace

/// Layered routes start and end on the nodes' boxes; diamonds, ellipses and circles are smaller
/// than their boxes, so their edges are carried on to the outline.
void clip_to_outlines(Geometry& g, const LayoutGraph& graph, const ResolvedView& view, const Measure& measure) {
  std::unordered_map<std::string, std::string> shapes;
  for (const auto& e : view.elements) shapes[e.id] = measure.outline ? measure.outline(e) : base_shape(e.shape, e.kind);
  auto shape_of = [&](const std::string& id) {
    auto it = shapes.find(id);
    return it == shapes.end() ? std::string() : it->second;
  };
  auto turn = [&](const std::string& id) {
    const double* d = g.rotations.find(id);
    return d ? *d : 0.0;
  };
  for (const auto& e : graph.edges) {
    const EdgeRoute* found = g.edges.find(e.id);
    if (!found || found->points.size() < 2 || e.source_port || e.target_port) continue;
    EdgeRoute route = *found;
    auto& pts = route.points;
    if (const Box* b = g.nodes.find(e.source)) clip_end(pts.front(), pts[1], shape_of(e.source), *b, turn(e.source));
    if (const Box* b = g.nodes.find(e.target))
      clip_end(pts.back(), pts[pts.size() - 2], shape_of(e.target), *b, turn(e.target));
    g.edges.set(e.id, std::move(route));
  }
}

namespace {

/// Whether the segment from `a` to `b` passes through `box` (Liang-Barsky clipping).
bool segment_crosses(const Box& box, Point a, Point b) {
  double t0 = 0, t1 = 1;
  const double dx = b.x - a.x, dy = b.y - a.y;
  auto clip = [&](double p, double q) {
    if (p == 0) return q > 0;
    const double r = q / p;
    if (p < 0) {
      if (r > t1) return false;
      t0 = std::max(t0, r);
    } else {
      if (r < t0) return false;
      t1 = std::min(t1, r);
    }
    return true;
  };
  return box.width > 0 && box.height > 0 && clip(-dx, a.x - box.x) && clip(dx, box.x + box.width - a.x) &&
         clip(-dy, a.y - box.y) && clip(dy, box.y + box.height - a.y) && t0 < t1;
}

/// Room between two ports on one side.
constexpr double kPortGap = 4;

bool runs_vertically(PortSide s) { return s == PortSide::West || s == PortSide::East; }

/// Where a port centred `at` along `side` of `b` (a y for west and east, an x for north and
/// south) sits, and where a line to it ends: the middle of its outer edge.
Point port_centre(const Box& b, PortSide side, double at) {
  switch (side) {
    case PortSide::North: return {at, b.y};
    case PortSide::South: return {at, b.y + b.height};
    case PortSide::West: return {b.x, at};
    case PortSide::East: break;
  }
  return {b.x + b.width, at};
}
Point port_end(Point centre, PortSide side, const Port& port) {
  switch (side) {
    case PortSide::North: return {centre.x, centre.y - port.height / 2};
    case PortSide::South: return {centre.x, centre.y + port.height / 2};
    case PortSide::West: return {centre.x - port.width / 2, centre.y};
    case PortSide::East: break;
  }
  return {centre.x + port.width / 2, centre.y};
}

/// Moves a route's end (`end` is 0 or its last index) to `to`. An orthogonal route stays
/// orthogonal: the point before the end moves with it, or a straight one gets two bends.
void move_end(std::vector<Point>& pts, std::size_t end, Point to, PortSide side) {
  constexpr double kStraight = 1e-6;
  const std::size_t next = end == 0 ? 1 : end - 1;
  const Point from = pts[end];
  Point& near = pts[next];
  const bool flat = std::fabs(from.y - near.y) < kStraight, upright = std::fabs(from.x - near.x) < kStraight;
  if (pts.size() > 2) {
    if (flat) near.y = to.y;
    else if (upright) near.x = to.x;
  } else if ((flat || upright) && std::fabs(to.x - near.x) > kStraight && std::fabs(to.y - near.y) > kStraight) {
    // Leave the port straight out of its side, then turn halfway.
    std::vector<Point> bends;
    if (runs_vertically(side)) {
      const double mid = (to.x + near.x) / 2;
      bends = {{mid, to.y}, {mid, near.y}};
    } else {
      const double mid = (to.y + near.y) / 2;
      bends = {{to.x, mid}, {near.x, mid}};
    }
    if (end != 0) std::reverse(bends.begin(), bends.end());
    pts.insert(pts.begin() + 1, bends.begin(), bends.end());
    if (end != 0) end = pts.size() - 1;
  }
  pts[end] = to;
}

}  // namespace

void place_ports(Geometry& g, const LayoutGraph& graph, const std::vector<LayoutHint>& hints) {
  std::map<std::string_view, const PinAtHint*, std::less<>> pins;
  for (const auto& h : hints)
    if (const auto* at = std::get_if<PinAtHint>(&h)) pins[at->element] = at;
  std::set<std::string, std::less<>> placed_pins;
  // A loop's limits are ports of every loop, under the same names, and the layout has already
  // ended its lines at them: they are not placed here.
  auto placed_here = [](const LayoutNode& n) {
    return std::any_of(n.ports.begin(), n.ports.end(), [](const Port& p) { return !is_loop_port(p.id); });
  };
  if (std::none_of(graph.nodes.begin(), graph.nodes.end(), placed_here)) return;
  // Where each port's first line ends, found once.
  std::unordered_map<std::string_view, Point> first_end;
  for (const auto& e : graph.edges) {
    if (!e.source_port && !e.target_port) continue;
    const EdgeRoute* route = g.edges.find(e.id);
    if (!route || route->points.empty()) continue;
    if (e.source_port) first_end.try_emplace(*e.source_port, route->points.front());
    if (e.target_port) first_end.try_emplace(*e.target_port, route->points.back());
  }
  // Where each port's lines end, on which side of which owner.
  struct PortEnd {
    Point end;
    PortSide side;
    Box owner;
  };
  std::map<std::string, PortEnd, std::less<>> ends;
  for (const auto& n : graph.nodes) {
    if (!placed_here(n)) continue;
    const Box* found = g.nodes.find(n.id);
    if (!found) continue;
    const Box owner = *found;
    struct Placed {
      const Port* port;
      PortSide side;
      double at;  // along the side; NaN until it is given a place
    };
    std::vector<Placed> placed;
    placed.reserve(n.ports.size());
    for (const auto& port : n.ports) {
      if (is_loop_port(port.id)) continue;
      std::optional<Point> near;
      if (auto pin = pins.find(port.id); pin != pins.end()) {
        const PinAtHint& at = *pin->second;
        near = Point{at.x + at.width.value_or(port.width) / 2, at.y + at.height.value_or(port.height) / 2};
        placed_pins.insert(port.id);
      } else if (auto end = first_end.find(port.id); end != first_end.end()) {
        near = end->second;
      }
      // The port's own side wins; a pin then only slides it along that side. Without one, a pin or
      // its line's end picks the nearest side.
      const PortSide side = port.side ? *port.side : near ? nearest_side(owner, *near) : PortSide::West;
      const double at = !near ? std::numeric_limits<double>::quiet_NaN() : runs_vertically(side) ? near->y : near->x;
      placed.push_back({&port, side, at});
    }
    for (PortSide side : {PortSide::North, PortSide::South, PortSide::West, PortSide::East}) {
      std::vector<Placed*> on;
      for (auto& p : placed)
        if (p.side == side) on.push_back(&p);
      if (on.empty()) continue;
      const bool vertical = runs_vertically(side);
      const double start = vertical ? owner.y : owner.x;
      const double length = vertical ? owner.height : owner.width;
      // Ports without a line or a pin share the side evenly.
      const auto free = static_cast<double>(std::count_if(on.begin(), on.end(), [](const Placed* p) { return std::isnan(p->at); }));
      double k = 0;
      for (Placed* p : on)
        if (std::isnan(p->at)) p->at = start + length * ++k / (free + 1);
      std::stable_sort(on.begin(), on.end(), [](const Placed* a, const Placed* b) { return a->at < b->at; });
      auto half = [&](const Placed* p) { return (vertical ? p->port->height : p->port->width) / 2; };
      // Within the side where they fit, and apart: pushed forwards, then back from its end.
      for (Placed* p : on) p->at = std::clamp(p->at, start + std::min(half(p), length / 2), start + std::max(length - half(p), length / 2));
      for (std::size_t i = 1; i < on.size(); ++i)
        on[i]->at = std::max(on[i]->at, on[i - 1]->at + half(on[i - 1]) + kPortGap + half(on[i]));
      if (on.back()->at + half(on.back()) > start + length) {
        on.back()->at = std::max(start + length - half(on.back()), start + half(on.back()));
        for (std::size_t i = on.size() - 1; i-- > 0;)
          on[i]->at = std::min(on[i]->at, on[i + 1]->at - half(on[i + 1]) - kPortGap - half(on[i]));
      }
    }
    for (const auto& p : placed) {
      const Point c = port_centre(owner, p.side, p.at);
      g.nodes.set(p.port->id, Box{c.x - p.port->width / 2, c.y - p.port->height / 2, p.port->width, p.port->height});
      ends.emplace(p.port->id, PortEnd{port_end(c, p.side, *p.port), p.side, owner});
      g.width = std::max(g.width, c.x + p.port->width / 2);
      g.height = std::max(g.height, c.y + p.port->height / 2);
    }
  }
  if (ends.empty()) return;
  const bool fixed = graph.options.algorithm == "fixed";

  // Lines end at their ports. One that the layout ended on another side of the owner, or along
  // no route a hint gives, is routed again from port to port around the nodes.
  std::set<std::string_view, std::less<>> routed;
  for (const auto& h : hints)
    if (const auto* route = std::get_if<RouteHint>(&h)) routed.insert(route->relationship);
  std::set<std::string_view, std::less<>> parents;
  for (const auto& n : graph.nodes)
    if (n.parent) parents.insert(*n.parent);
  std::optional<std::vector<Box>> leaves;
  for (const auto& e : graph.edges) {
    const PortEnd* from = nullptr;
    const PortEnd* to = nullptr;
    if (e.source_port)
      if (auto it = ends.find(*e.source_port); it != ends.end()) from = &it->second;
    if (e.target_port)
      if (auto it = ends.find(*e.target_port); it != ends.end()) to = &it->second;
    if (!from && !to) continue;
    const EdgeRoute* route = g.edges.find(e.id);
    if (!route || route->points.size() < 2) continue;
    EdgeRoute moved = *route;
    // A loop's limit at the other end: the layout already ended the line on it, so that end
    // stays where it is, on the limit's side, and the loop's box is in the way of a new route.
    std::optional<PortEnd> limit;
    const bool on_limit = is_loop_port(e.source_port) || is_loop_port(e.target_port);
    if (on_limit) {
      const bool at_source = is_loop_port(e.source_port);
      if (const Box* loop = g.nodes.find(at_source ? e.source : e.target)) {
        limit = PortEnd{at_source ? moved.points.front() : moved.points.back(),
                        loop_port_side(at_source ? *e.source_port : *e.target_port), *loop};
        (at_source ? from : to) = &*limit;
      }
    }
    // Whether `points` run through the inside of the owner of `end`.
    auto crosses_owner = [](const PortEnd* end, const std::vector<Point>& points) {
      if (!end) return false;
      const Box inner{end->owner.x + 1, end->owner.y + 1, end->owner.width - 2, end->owner.height - 2};
      for (std::size_t i = 1; i < points.size(); ++i)
        if (segment_crosses(inner, points[i - 1], points[i])) return true;
      return false;
    };
    // A straight line (a fixed layout's, unless orthogonal) just ends at its ports, while that
    // keeps it out of their owners.
    // A line on a loop's limit is orthogonal in a fixed layout too (fixed_layout).
    const bool straight_line = fixed && e.routing != EdgeRouting::Orthogonal && !on_limit;
    if (straight_line) {
      EdgeRoute straight = moved;
      if (from) straight.points.front() = from->end;
      if (to) straight.points.back() = to->end;
      if (!crosses_owner(from, straight.points) && !crosses_owner(to, straight.points)) {
        g.edges.set(e.id, std::move(straight));
        continue;
      }
    }
    // Off the port's side, or through its owner to get there.
    auto astray = [&](const PortEnd* end, Point p) {
      return end && (nearest_side(end->owner, p) != end->side || crosses_owner(end, moved.points));
    };
    if (!routed.count(e.id) && (straight_line || astray(from, moved.points.front()) || astray(to, moved.points.back()))) {
      const Box* source = g.nodes.find(e.source);
      const Box* target = g.nodes.find(e.target);
      if (source && target) {
        if (!leaves) {
          leaves.emplace();
          for (const auto& n : graph.nodes)
            if (!parents.count(n.id))
              if (const Box* b = g.nodes.find(n.id)) leaves->push_back(*b);
        }
        // A port end leaves straight out of its side; the owner is in the way like any node.
        // Only the nodes near the line and its ends' owners count, which keeps the route's grid small.
        Box window = from ? from->owner : *source;
        auto take_in = [&](const Box& b) {
          const double x0 = std::min(window.x, b.x), y0 = std::min(window.y, b.y);
          const double x1 = std::max(window.x + window.width, b.x + b.width);
          const double y1 = std::max(window.y + window.height, b.y + b.height);
          window = {x0, y0, x1 - x0, y1 - y0};
        };
        take_in(to ? to->owner : *target);
        for (const Point& p : moved.points) take_in({p.x, p.y, 0, 0});
        const double reach = 4 * kRouteMargin + std::max(window.width, window.height) / 4;
        window = {window.x - reach, window.y - reach, window.width + 2 * reach, window.height + 2 * reach};
        std::vector<Box> obstacles;
        if (limit) obstacles.push_back(limit->owner);
        for (const Box& b : *leaves)
          if (overlaps(b, window) && (from || !(b == *source)) && (to || !(b == *target)))
            obstacles.push_back(b);
        const Box a = from ? Box{from->end.x, from->end.y, 0, 0} : *source;
        const Box b = to ? Box{to->end.x, to->end.y, 0, 0} : *target;
        moved.points = route_edge(a, b, obstacles, from ? std::optional(from->side) : std::nullopt,
                                  to ? std::optional(to->side) : std::nullopt);
        if (moved.label) moved.label = label_on_route(moved.points, {moved.label->width, moved.label->height}, obstacles);
      }
    }
    if (from) move_end(moved.points, 0, from->end, from->side);
    if (to) move_end(moved.points, moved.points.size() - 1, to->end, to->side);
    g.edges.set(e.id, std::move(moved));
  }
  // A port's pin is met on its owner's edge.
  std::erase_if(g.ignored_hints, [&](const LayoutHint& h) {
    const auto* at = std::get_if<PinAtHint>(&h);
    return at && placed_pins.count(at->element);
  });
}

namespace {

/// Places each table's rows in its box, and carries each line written on a row on to that row.
void place_rows(Geometry& g, const LayoutGraph& graph, const std::vector<LayoutHint>& hints) {
  if (graph.rows.empty()) return;
  // A row's table places and sizes it: a hint that would move, size or turn it does nothing.
  std::set<std::string_view, std::less<>> rows;
  for (const auto& row : graph.rows) rows.insert(row.id);
  for (const auto& h : hints) {
    const ElementId* on = std::visit(
        [](const auto& hint) -> const ElementId* {
          using H = std::decay_t<decltype(hint)>;
          if constexpr (std::is_same_v<H, PinHint> || std::is_same_v<H, PinAtHint> || std::is_same_v<H, SizeHint> ||
                        std::is_same_v<H, RotateHint>)
            return &hint.element;
          else
            return nullptr;
        },
        h);
    if (on && rows.count(*on) && std::find(g.ignored_hints.begin(), g.ignored_hints.end(), h) == g.ignored_hints.end())
      g.ignored_hints.push_back(h);
  }
  // A table is at least as large as its rows and the room under the last one, whatever size a pin
  // gave it (as to_layout_graph sizes it).
  std::map<std::string_view, Size, std::less<>> least;
  for (const auto& row : graph.rows) {
    Size& size = least[row.table];
    size.width = std::max(size.width, std::ceil(row.width));
    size.height = std::max(size.height, row.y + row.height + kTableFooter);
  }
  for (const auto& [id, size] : least)
    if (const Box* table = g.nodes.find(id); table && (table->width < size.width || table->height < size.height))
      g.nodes.set(std::string(id), Box{table->x, table->y, std::max(table->width, size.width), std::max(table->height, size.height)});
  for (const auto& row : graph.rows)
    if (const Box* table = g.nodes.find(row.table)) {
      g.nodes.set(row.id, Box{table->x + row.indent, table->y + row.y, table->width - row.indent, row.height});
      g.row_tables.emplace(row.id, row.table);
    }
  // A line written to a row is drawn square from the row's side, ignoring the engine's route:
  // that one was made for the table as a whole and would cross it. A `route` for it is reported.
  // Lines between the same two tables each get a lane of their own, kLaneGap apart.
  constexpr double kLaneGap = 10;
  std::map<std::pair<std::string_view, std::string_view>, int, std::less<>> lanes;
  for (const auto& e : graph.edges) {
    if (!e.source_row && !e.target_row) continue;
    const EdgeRoute* found = g.edges.find(e.id);
    if (!found) continue;
    // Row ends first, so a row-to-box line is always worked out from its row's side.
    const bool flip = !e.source_row;
    const std::string& near_id = flip ? *e.target_row : *e.source_row;
    const std::optional<std::string>& far_row = flip ? e.source_row : e.target_row;
    const Box* near_row = g.nodes.find(near_id);
    const Box* near = g.nodes.find(flip ? e.target : e.source);
    const Box* far = g.nodes.find(flip ? e.source : e.target);
    const Box* far_row_box = far_row ? g.nodes.find(*far_row) : nullptr;
    if (!near_row || !near || !far || (far_row && !far_row_box)) continue;
    for (const auto& h : hints)
      if (const auto* route = std::get_if<RouteHint>(&h);
          route && route->relationship == e.id &&
          std::find(g.ignored_hints.begin(), g.ignored_hints.end(), h) == g.ignored_hints.end())
        g.ignored_hints.push_back(h);
    const std::string_view a = e.source, b = e.target;
    const int lane = lanes[a < b ? std::pair{a, b} : std::pair{b, a}]++;
    const double y1 = near_row->y + near_row->height / 2;
    const double y2 = far_row_box ? far_row_box->y + far_row_box->height / 2 : far->y + far->height / 2;
    const double near_right = near->x + near->width, far_right = far->x + far->width;
    std::vector<Point> pts;
    if (near->x < far_right && far->x < near_right) {
      // One above the other, or the same table: a bracket out to the right of both.
      const double x = std::max(near_right, far_right) + kRowStub + lane * kLaneGap;
      pts = {{near_right, y1}, {x, y1}, {x, y2}, {far_right, y2}};
    } else {
      const bool right = far->x >= near_right;
      const double from = right ? near_right : near->x;
      const double to = right ? far->x : far_right;
      if (far_row_box || (y1 >= far->y && y1 <= far->y + far->height)) {
        // Side to side, with a step halfway when the two are not level (lanes either side of it).
        const double y_end = far_row_box ? y2 : y1;
        const double lo = std::min(from, to), hi = std::max(from, to);
        const double mid = std::clamp((from + to) / 2 + ((lane + 1) / 2) * kLaneGap * (lane % 2 ? 1 : -1),
                                      std::min(lo + kRowStub / 2, (lo + hi) / 2), std::max(hi - kRowStub / 2, (lo + hi) / 2));
        pts = {{from, y1}};
        if (std::abs(y_end - y1) >= kEps) {
          pts.push_back({mid, y1});
          pts.push_back({mid, y_end});
        }
        pts.push_back({to, y_end});
      } else {
        // Out of the row, then down or up into the box's top or bottom.
        const double cx = far->x + far->width / 2 + lane * kLaneGap;
        pts = {{from, y1}, {cx, y1}, {cx, y1 < far->y ? far->y : far->y + far->height}};
      }
    }
    if (flip) std::reverse(pts.begin(), pts.end());
    EdgeRoute route{std::move(pts), std::nullopt};
    if (e.label)
      route.label = e.label_anchor ? label_at(route.points, *e.label, *e.label_anchor) : label_on_route(route.points, *e.label);
    g.edges.set(e.id, std::move(route));
  }
}

constexpr double kDecorationGap = 24;
constexpr double kBoxPadding = 16;
constexpr double kBoxHeader = 20;

/// A legend's size without a renderer, which alone knows what it lists.
constexpr Size kLegendEstimate{160, 120};

/// Size without a renderer: each line in Inter at the default theme's size, 16 px a line.
Size estimate(const Decoration& d) {
  static const double size = default_theme().font_size;
  const TextLines text = text_lines(d.text ? std::string_view(*d.text) : std::string_view(), Face::Inter);
  return {std::max(40.0, std::ceil(text.widest_ems * size) + 24), static_cast<double>(text.count) * 16 + 16};
}

}  // namespace

void place_decorations(Geometry& g, const ResolvedView& view, const Measure& measure) {
  g.decorations.clear();
  const auto& decorations = view.view.decorations;
  if (decorations.empty()) return;
  auto size_of = [&](const Decoration& d) {
    Size s = d.kind != DecorationKind::Legend ? (measure.decoration ? measure.decoration(d) : estimate(d))
             : measure.legend                 ? measure.legend(d, view)
                                              : kLegendEstimate;
    if (d.width) s.width = *d.width;
    if (d.height) s.height = *d.height;
    return s;
  };
  // Placed notes and text must not cover nodes, edge labels or each other; boxes may (that is
  // their job).
  std::vector<Box> taken;
  for (const auto& id : g.nodes.keys())
    if (id.rfind("group:", 0) != 0) taken.push_back(*g.nodes.find(id));
  for (const auto& e : g.edges)
    if (e.label) taken.push_back(*e.label);
  auto clear = [&](const Box& b, const Box* except) {
    for (const auto& t : taken)
      if (!(except && t == *except) && overlaps(b, t)) return false;
    return true;
  };
  auto anchored = [&](const Decoration& d) {
    return d.kind == DecorationKind::Box || d.at || (d.placement && d.reference && g.nodes.find(*d.reference));
  };

  // First everything with a place of its own: boxes, positioned items and attached ones.
  for (std::size_t i = 0; i < decorations.size(); ++i) {
    const Decoration& d = decorations[i];
    if (!anchored(d)) continue;
    DecorationGeometry out;
    out.index = i;
    if (d.kind == DecorationKind::Box) {
      if (!d.around.empty()) {
        double x0 = kInf, y0 = kInf, x1 = -kInf, y1 = -kInf;
        for (const auto& id : d.around) {
          const Box* b = g.nodes.find(id);
          if (!b) continue;
          x0 = std::min(x0, b->x);
          y0 = std::min(y0, b->y);
          x1 = std::max(x1, b->x + b->width);
          y1 = std::max(y1, b->y + b->height);
        }
        if (x0 == kInf) continue;  // nothing it frames is in the view
        double header = d.text && !d.text->empty() ? kBoxHeader : 0;
        out.box = {x0 - kBoxPadding, y0 - kBoxPadding - header, x1 - x0 + 2 * kBoxPadding,
                   y1 - y0 + 2 * kBoxPadding + header};
      } else if (d.at && d.width && d.height) {
        out.box = {d.at->x, d.at->y, *d.width, *d.height};
      } else {
        continue;
      }
      g.decorations.push_back(std::move(out));
      continue;
    }
    Size size = size_of(d);
    if (d.at) {
      out.box = {d.at->x, d.at->y, size.width, size.height};
    } else {
      const Box r = *g.nodes.find(*d.reference);
      Box b{0, 0, size.width, size.height};
      switch (*d.placement) {
        case Placement::Below: b.x = r.x + r.width / 2 - size.width / 2; b.y = r.y + r.height + kDecorationGap; break;
        case Placement::Above: b.x = r.x + r.width / 2 - size.width / 2; b.y = r.y - kDecorationGap - size.height; break;
        case Placement::RightOf: b.x = r.x + r.width + kDecorationGap; b.y = r.y + r.height / 2 - size.height / 2; break;
        case Placement::LeftOf: b.x = r.x - kDecorationGap - size.width; b.y = r.y + r.height / 2 - size.height / 2; break;
      }
      // Step outwards, away from the element, until nothing is covered.
      for (int step = 0; step < 100 && !clear(b, &r); ++step) {
        switch (*d.placement) {
          case Placement::Below: b.y += 8; break;
          case Placement::Above: b.y -= 8; break;
          case Placement::RightOf: b.x += 8; break;
          case Placement::LeftOf: b.x -= 8; break;
        }
      }
      out.box = b;
      if (d.kind == DecorationKind::Note) {
        Point from = center(b), to = center(r);
        out.connector = {boundary_point(b, to), boundary_point(r, from)};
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
  for (const auto& b : g.nodes) extend(b);
  for (const auto& e : g.edges)
    if (e.label) extend(*e.label);
  for (const auto& d : g.decorations) extend(d.box);
  if (g.sequence) {
    min_x = std::min(min_x, g.sequence->left);
    max_x = std::max(max_x, g.sequence->right);
  }
  if (min_x == kInf) min_x = min_y = max_x = 0;
  double text_height = 0;
  for (const auto& d : decorations)
    if (d.kind == DecorationKind::Text && !anchored(d)) text_height += size_of(d).height + 8;
  double text_y = min_y - kDecorationGap - text_height + 8;
  double note_y = min_y;
  for (std::size_t i = 0; i < decorations.size(); ++i) {
    const Decoration& d = decorations[i];
    if (anchored(d)) continue;
    Size size = size_of(d);
    DecorationGeometry out;
    out.index = i;
    if (d.kind == DecorationKind::Text) {
      out.box = {min_x, text_y, size.width, size.height};
      text_y += size.height + 8;
    } else {
      Box b{max_x + kDecorationGap * 2, note_y, size.width, size.height};
      while (!clear(b, nullptr)) b.y += 8;
      out.box = b;
      note_y = b.y + size.height + 12;
    }
    taken.push_back(out.box);
    g.decorations.push_back(std::move(out));
  }
  std::stable_sort(g.decorations.begin(), g.decorations.end(),
                   [](const auto& a, const auto& b) { return a.index < b.index; });
}

namespace {

constexpr double kConnectorGap = 40;

/// Places the connectors of a fixed layout, which has no `pin` for them: each just off a side of
/// its end, out of the source along the view's direction and into the target against it, out of
/// a port's side for a line at a port, or off another side where that one is taken (but at a loop,
/// always off the limit the line is at, whether or not it is free). A straight line
/// joins them, long enough for the label. Containers and lanes stay as the fixed layout drew them.
void place_fixed_connectors(Geometry& g, const std::vector<LayoutNode>& connectors,
                            const std::vector<LayoutEdge>& stubs, const ResolvedView& view) {
  if (connectors.empty()) return;
  Point along{0, 1};
  switch (view.view.layout.direction) {
    case Direction::Down: break;
    case Direction::Up: along = {0, -1}; break;
    case Direction::Right: along = {1, 0}; break;
    case Direction::Left: along = {-1, 0}; break;
  }
  std::unordered_map<std::string_view, const ResolvedConnector*> lines;
  for (const auto& c : view.connectors) lines.emplace(c.relationship.id, &c);
  std::unordered_map<std::string_view, const LayoutEdge*> stub_of;
  for (const auto& s : stubs) stub_of.emplace(s.id, &s);
  auto inside = [](const Box& a, const Box& of) {
    return a.x >= of.x && a.y >= of.y && a.x + a.width <= of.x + of.width && a.y + a.height <= of.y + of.height;
  };
  for (const auto& n : connectors) {
    auto of = connector_of(n.id);
    if (!of) continue;
    auto line = lines.find(of->first);
    if (line == lines.end()) continue;
    const Relationship& r = line->second->relationship;
    const bool source = of->second == ConnectorEnd::Source;
    const Box* found = g.nodes.find(source ? r.source.element : r.target.element);
    if (!found) continue;
    Box end = *found;
    auto stub = stub_of.find(n.id);
    const std::optional<Size> label = stub != stub_of.end() ? stub->second->label : std::nullopt;
    Point mid_end = center(end);
    Point first = source ? along : Point{-along.x, -along.y};
    // At a row (place_rows placed it), the short line leaves its table from the row's side, east
    // first, then west: never through the table's other rows.
    bool at_row = false;
    if (stub != stub_of.end() && (source ? stub->second->source_row : stub->second->target_row))
      if (const Box* table = g.nodes.find(source ? stub->second->source : stub->second->target)) {
        mid_end = {table->x + table->width / 2, found->y + found->height / 2};
        end = *table;  // east and west only, so the side's middle is the row's
        first = {1, 0};
        at_row = true;
      }
    // At a port, the short line leaves outward from the side of its owner the port is on; at a
    // loop's limit, from that limit, and only there.
    bool on_limit = false;
    if (stub != stub_of.end()) {
      if (const auto& port = source ? stub->second->source_port : stub->second->target_port; is_loop_port(port)) {
        on_limit = true;
        first = loop_port_side(*port) == PortSide::North ? Point{0, -1} : Point{0, 1};
      } else if (port) {
        if (const Box* owner = g.nodes.find(source ? stub->second->source : stub->second->target)) {
          switch (nearest_side(*owner, mid_end)) {
            case PortSide::North: first = {0, -1}; break;
            case PortSide::South: first = {0, 1}; break;
            case PortSide::East: first = {1, 0}; break;
            case PortSide::West: first = {-1, 0}; break;
          }
        }
      }
    }
    const Point turned{-first.y, first.x};
    Box box{};
    Point side{}, near{};
    bool placed = false;
    // At a row, east and west only (the opposite of `first`, then the turns, are skipped).
    const std::array<Point, 4> sides{first, Point{-first.x, -first.y}, turned, Point{-turned.x, -turned.y}};
    for (std::size_t k = 0; k < (at_row ? 2U : 4U); ++k) {
      const Point u = sides[k];
      const bool vertical = u.x == 0;
      // The middle of the end's side, and room for the label beside the line.
      const Point at{mid_end.x + u.x * end.width / 2, mid_end.y + u.y * end.height / 2};
      const double gap = std::max(kConnectorGap, label ? (vertical ? label->height : label->width) + 24 : 0.0);
      const double half = vertical ? n.height / 2 : n.width / 2;
      const Point c{at.x + u.x * (gap + half), at.y + u.y * (gap + half)};
      const Box b{c.x - n.width / 2, c.y - n.height / 2, n.width, n.height};
      const Box room{b.x - 8, b.y - 8, b.width + 16, b.height + 16};
      // Clear of every box but the containers the end is in.
      bool clear = true;
      for (const auto& other : g.nodes)
        if (!inside(end, other) && overlaps(room, other)) clear = false;
      if (!placed || clear) {
        box = b;
        side = at;
        near = {c.x - u.x * half, c.y - u.y * half};
        placed = true;
      }
      if (clear || on_limit) break;
    }
    g.nodes.set(n.id, box);
    EdgeRoute route;
    route.points = source ? std::vector<Point>{side, near} : std::vector<Point>{near, side};
    if (label) route.label = label_on_route(route.points, *label, {box, end});
    g.edges.set(n.id, std::move(route));
    g.width = std::max(g.width, box.x + box.width);
    g.height = std::max(g.height, box.y + box.height);
  }
}

/// The point halfway along a route, by length: where a label with no spot of its own sits.
Point midpoint(const std::vector<Point>& points) {
  const Box at = label_at(points, Size{0, 0}, LabelAnchor{});
  return {at.x, at.y};
}

/// Routes each line that ends on a line, once the line it ends on has its route: from its
/// element's outline, or the middle of a line, to the middle of the line it ends on, through the
/// waypoints its route hint gives. Then the dashed line of each element attached to a line.
void route_lines_on_lines(Geometry& g, const ResolvedView& view, const Measure& measure) {
  std::map<std::string, const RouteHint*, std::less<>> hints;
  bool any = false;
  for (const auto& r : view.relationships) any = any || r.source.relationship || r.target.relationship;
  for (const auto& e : view.elements) any = any || e.on_relationship;
  if (!any) return;
  for (const auto& h : view.view.hints)
    if (const auto* route = std::get_if<RouteHint>(&h)) hints[route->relationship] = route;
  // The view lists a line on a line after the line it ends on (resolve_view).
  for (const auto& r : view.relationships) {
    if (!r.source.relationship && !r.target.relationship) continue;
    auto line_point = [&](const Endpoint& end) -> std::optional<Point> {
      if (!end.relationship) return std::nullopt;
      const EdgeRoute* on = g.edges.find(*end.relationship);
      // A line drawn as connectors: the short line at its source, else at its target.
      if (!on) on = g.edges.find(connector_id(*end.relationship, ConnectorEnd::Source));
      if (!on) on = g.edges.find(connector_id(*end.relationship, ConnectorEnd::Target));
      if (!on || on->points.empty()) return std::nullopt;
      return midpoint(on->points);
    };
    const std::optional<Point> source_at = line_point(r.source);
    const std::optional<Point> target_at = line_point(r.target);
    const Box* source_box = r.source.relationship ? nullptr : g.nodes.find(r.source.element);
    const Box* target_box = r.target.relationship ? nullptr : g.nodes.find(r.target.element);
    if ((!source_at && !source_box) || (!target_at && !target_box)) continue;
    std::vector<Point> waypoints;
    if (auto it = hints.find(r.id); it != hints.end())
      for (const auto& p : it->second->points) waypoints.push_back({p.x, p.y});
    // An element's end leaves its outline toward the next point of the route.
    const Point toward_source = !waypoints.empty() ? waypoints.front() : target_at ? *target_at : center(*target_box);
    const Point toward_target = !waypoints.empty() ? waypoints.back() : source_at ? *source_at : center(*source_box);
    EdgeRoute route;
    route.points.push_back(source_at ? *source_at : boundary_point(*source_box, toward_source));
    route.points.insert(route.points.end(), waypoints.begin(), waypoints.end());
    route.points.push_back(target_at ? *target_at : boundary_point(*target_box, toward_target));
    if (measure.edge_label)
      if (auto size = measure.edge_label(r, relationship_classifier_line(r, view.kinds, view.libraries)))
        route.label = label_on_route(route.points, *size, {});
    g.edges.set(r.id, std::move(route));
  }
  for (const auto& e : view.elements) {
    if (!e.on_relationship) continue;
    const EdgeRoute* on = g.edges.find(*e.on_relationship);
    // A line drawn as connectors: what is on it hangs from the short line at its source.
    if (!on) on = g.edges.find(connector_id(*e.on_relationship, ConnectorEnd::Source));
    if (!on) on = g.edges.find(connector_id(*e.on_relationship, ConnectorEnd::Target));
    const Box* box = g.nodes.find(e.id);
    if (!on || on->points.empty() || !box) continue;
    const Point to = midpoint(on->points);
    g.attachments.set(e.id, std::vector<Point>{boundary_point(*box, to), to});
  }
}

}  // namespace

Result<Geometry> layout(const ResolvedView& view, const Measure& measure) {
  Geometry g = layout_nodes(view, measure);
  place_decorations(g, view, measure);
  return g;
}

Geometry layout_nodes(const ResolvedView& view, const Measure& measure, const Geometry* previous,
                      LayeredRouting routing) {
  const auto& algorithm = view.view.layout.algorithm;
  Geometry g;
  if (algorithm == "sequence") {
    // Participants take their `size`; they are not turned.
    Measure sized = measure;
    std::map<std::string, Size, std::less<>> sizes;
    for (const auto& h : view.view.hints)
      if (const auto* size = std::get_if<SizeHint>(&h)) sizes[size->element] = {size->width, size->height};
    if (!sizes.empty())
      sized.node = [&measure, sizes](const Element& e) {
        auto it = sizes.find(e.id);
        return it == sizes.end() ? measure.node(e) : it->second;
      };
    g = sequence_layout(view, sized);
  } else if (algorithm == "fixed") {
    // Connectors have no `pin`: they go beside their ends once those are placed.
    LayoutGraph whole = to_layout_graph(view, measure);
    std::vector<LayoutNode> connectors;
    std::vector<LayoutEdge> stubs;
    if (!view.connectors.empty()) {
      // to_layout_graph appends them, so a stable partition keeps every other node in its order.
      auto node_cut = std::stable_partition(whole.nodes.begin(), whole.nodes.end(),
                                            [](const LayoutNode& n) { return !connector_of(n.id); });
      connectors.assign(std::make_move_iterator(node_cut), std::make_move_iterator(whole.nodes.end()));
      whole.nodes.erase(node_cut, whole.nodes.end());
      auto edge_cut = std::stable_partition(whole.edges.begin(), whole.edges.end(),
                                            [](const LayoutEdge& e) { return !connector_of(e.id); });
      stubs.assign(std::make_move_iterator(edge_cut), std::make_move_iterator(whole.edges.end()));
      whole.edges.erase(edge_cut, whole.edges.end());
    }
    // A table is at least as large as its rows, a pinned size too, before any line is routed to it.
    // Copied only when there are tables to raise.
    std::optional<std::vector<LayoutHint>> raised;
    if (!whole.rows.empty()) {
      raised = view.view.hints;
      std::map<std::string_view, const LayoutNode*, std::less<>> tables;
      for (const auto& row : whole.rows) tables.emplace(row.table, nullptr);
      for (const auto& n : whole.nodes)
        if (auto t = tables.find(n.id); t != tables.end()) t->second = &n;
      for (auto& h : *raised)
        if (auto* at = std::get_if<PinAtHint>(&h))
          if (auto t = tables.find(at->element); t != tables.end() && t->second) {
            if (at->width) at->width = std::max(*at->width, t->second->width);
            if (at->height) at->height = std::max(*at->height, t->second->height);
          }
    }
    const std::vector<LayoutHint>& hints = raised ? *raised : view.view.hints;
    // A group without a `pin … at` of its own goes round its members, as in the other engines;
    // a pinned one, and a pinned container, stay where they are pinned.
    std::unordered_set<std::string_view> pinned;  // hashed: O(pins + nodes)
    for (const auto& h : view.view.hints)
      if (const auto* at = std::get_if<PinAtHint>(&h)) pinned.insert(at->element);
    GroupOptions options;
    options.keep = &pinned;
    // Every box as placed, pinned, so the lines to groups keep their `route`, ends and labels.
    options.reroute = [&](const LayoutGraph& graph, const Geometry& placed) {
      std::vector<LayoutHint> all = hints;
      all.reserve(all.size() + placed.nodes.size());
      for (const auto& id : placed.nodes.keys()) {
        const Box& b = *placed.nodes.find(id);
        all.push_back(PinAtHint{id, b.x, b.y, b.width, b.height});
      }
      return fixed_layout(graph, all);
    };
    g = layout_around_groups(
        whole, [&](const LayoutGraph& graph) { return fixed_layout(graph, hints); }, options);
    place_rows(g, whole, view.view.hints);
    place_ports(g, whole, view.view.hints);
    place_sets(g, whole, view);
    place_fixed_connectors(g, connectors, stubs, view);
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
      if (it == rotations.end()) continue;
      unturned[n.id] = {n.width, n.height};
      Box slot = rotated_bounds({0, 0, n.width, n.height}, it->second);
      n.width = slot.width;
      n.height = slot.height;
    }
    std::vector<LayoutHint> hints = view.view.hints;
    for (auto& h : hints)
      if (auto* at = std::get_if<PinAtHint>(&h); at && unturned.count(at->element)) {
        const Size& size = unturned.at(at->element);
        Box slot = rotated_bounds({at->x, at->y, size.width, size.height}, rotations.at(at->element));
        at->x = slot.x;
        at->y = slot.y;
      }
    g = graph_layout(graph, hints, previous, routing);
    for (const auto& [id, size] : unturned) {
      const Box* slot = g.nodes.find(id);
      if (!slot) continue;
      Point c = center(*slot);
      g.nodes.set(id, Box{c.x - size.width / 2, c.y - size.height / 2, size.width, size.height});
      g.rotations.set(id, rotations.at(id));
    }
    // Hints the engine reported were weighed against the slots; report them as written.
    for (auto& h : g.ignored_hints)
      if (auto* at = std::get_if<PinAtHint>(&h))
        for (const auto& written : view.view.hints)
          if (const auto* w = std::get_if<PinAtHint>(&written); w && w->element == at->element) *at = *w;
    clip_to_outlines(g, graph, view, measure);
    place_rows(g, graph, view.view.hints);
    place_ports(g, graph, view.view.hints);
    place_sets(g, graph, view);
  }
  if (algorithm != "sequence") route_lines_on_lines(g, view, measure);
  // A turn the drawing does not show (a container's, or in a sequence view) is reported, and so
  // is a connector the view cannot draw (neither end shown, or a sequence view).
  for (const auto& h : view.view.hints) {
    if (const auto* turn = std::get_if<RotateHint>(&h);
        turn && std::fmod(turn->degrees, 360) != 0 && !g.rotations.contains(turn->element) &&
        std::find(g.ignored_hints.begin(), g.ignored_hints.end(), h) == g.ignored_hints.end())
      g.ignored_hints.push_back(h);
    if (const auto* cut = std::get_if<ConnectorHint>(&h);
        cut && std::none_of(view.connectors.begin(), view.connectors.end(),
                            [&](const ResolvedConnector& c) { return c.relationship.id == cut->relationship; }))
      g.ignored_hints.push_back(h);
  }
  return g;
}

}  // namespace dd
