// Port of packages/editor/src/index.ts, plus the Session facade.

#include "diadraw/editor/editor.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>

#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/model/views_dynamic.hpp"

namespace dd::editor {

bool hint_places(const LayoutHint& hint, std::string_view id) {
  if (const auto* h = std::get_if<PinHint>(&hint)) return h->element == id;
  if (const auto* h = std::get_if<PinAtHint>(&hint)) return h->element == id;
  if (const auto* h = std::get_if<AlignHint>(&hint))
    return std::find(h->elements.begin(), h->elements.end(), id) != h->elements.end();
  return false;
}

std::optional<OrderHint> order_for_drop(const Geometry& geometry, const ElementId& id, const Box& dropped,
                                        const DropLayer& layer) {
  const Box* was = geometry.nodes.find(id);
  if (!was) return std::nullopt;
  // Layers run across the flow: rows when it goes down or up, columns when it goes sideways.
  const bool rows = layer.direction == Direction::Down || layer.direction == Direction::Up;
  auto across = [rows](const Box& b) { return rows ? b.x + b.width / 2 : b.y + b.height / 2; };
  auto along = [rows](const Box& b) { return rows ? b.y + b.height / 2 : b.x + b.width / 2; };
  // Whether `at` along the flow is in the band `b` covers (false for NaN).
  auto in_band = [rows](double at, const Box& b) {
    const double from = rows ? b.y : b.x;
    return at >= from && at <= from + (rows ? b.height : b.width);
  };
  const double to = across(dropped);
  if (!std::isfinite(to) || (!layer.one_layer && !in_band(along(dropped), *was))) return std::nullopt;
  struct Mate {
    const ElementId* id;
    double at;
  };
  std::vector<Mate> mates;
  mates.reserve(layer.mates.size());
  for (const auto& m : layer.mates) {
    if (m == id) continue;
    const Box* b = geometry.nodes.find(m);
    if (!b) continue;
    if (!layer.one_layer && !in_band(along(*b), *was) && !in_band(along(*was), *b)) continue;
    mates.push_back({&m, across(*b)});
  }
  if (mates.empty()) return std::nullopt;
  std::stable_sort(mates.begin(), mates.end(), [](const Mate& a, const Mate& b) { return a.at < b.at; });
  // The place among the mates: how many lie before it across the flow.
  auto place = [&](double at) {
    return static_cast<std::size_t>(std::ranges::count_if(mates, [at](const Mate& m) { return m.at < at; }));
  };
  const std::size_t now = place(to);
  const std::size_t from = place(across(*was));
  if (now == from) return std::nullopt;
  // The mates it passed and the one it now comes before or after, so that each layout (one that
  // pulls an element forward, or one that swaps the named ones among their places) draws it there.
  OrderHint order;
  if (now > from) {
    for (std::size_t k = from; k < now; ++k) order.elements.push_back(*mates[k].id);
    order.elements.push_back(id);
    if (now < mates.size()) order.elements.push_back(*mates[now].id);
  } else {
    if (now > 0) order.elements.push_back(*mates[now - 1].id);
    order.elements.push_back(id);
    for (std::size_t k = now; k < from; ++k) order.elements.push_back(*mates[k].id);
  }
  return order;
}

std::optional<LayoutHint> hint_for_drop(const Geometry& geometry, const ElementId& id, const Box& dropped,
                                        const std::vector<ElementId>& candidates, bool freeform,
                                        const std::optional<DropLayer>& layer) {
  if (freeform) return PinAtHint{id, js_round(dropped.x), js_round(dropped.y), std::nullopt, std::nullopt};
  if (layer)
    if (auto order = order_for_drop(geometry, id, dropped, *layer)) return LayoutHint{std::move(*order)};
  Point c = center(dropped);
  struct Other {
    ElementId id;
    Point c;
    double d;
  };
  std::vector<Other> others;
  for (const auto& o : candidates) {
    if (o == id) continue;
    const Box* box = geometry.nodes.find(o);
    if (!box) continue;
    Point oc = center(*box);
    others.push_back({o, oc, std::hypot(oc.x - c.x, oc.y - c.y)});
  }
  std::stable_sort(others.begin(), others.end(), [](const Other& a, const Other& b) { return a.d < b.d; });
  if (others.empty()) return std::nullopt;

  const Other* align_h = nullptr;
  const Other* align_v = nullptr;
  for (const auto& o : others)
    if (!align_h && std::fabs(o.c.y - c.y) <= kAlignTolerance) align_h = &o;
  for (const auto& o : others)
    if (!align_v && std::fabs(o.c.x - c.x) <= kAlignTolerance) align_v = &o;
  // The nearer of the two alignments wins; on a tie, horizontal (listed first).
  if (align_h && (!align_v || align_h->d <= align_v->d)) return AlignHint{{align_h->id, id}, Axis::Horizontal};
  if (align_v) return AlignHint{{align_v->id, id}, Axis::Vertical};

  const Other& nearest = others.front();
  double dx = c.x - nearest.c.x;
  double dy = c.y - nearest.c.y;
  Placement placement = std::fabs(dx) > std::fabs(dy) ? (dx > 0 ? Placement::RightOf : Placement::LeftOf)
                        : dy > 0                     ? Placement::Below
                                                     : Placement::Above;
  return PinHint{id, placement, nearest.id};
}

AdornmentMove adornment_move(const Model& model, const Geometry& geometry, const ElementId& id, Point to) {
  const Element* e = model.elements.find(id);
  std::optional<Anchor> anchor = e ? anchor_of(*e) : std::nullopt;
  const Box* parent = anchor ? geometry.nodes.find(*e->parent) : nullptr;
  if (!parent || !geometry.nodes.contains(id)) return {};
  const double dx = to.x - (parent->x + anchor->at.x * parent->width);
  const double dy = to.y - (parent->y + anchor->at.y * parent->height);
  // Where it is already, an imported fractional offset stays as it is.
  if (!std::isfinite(dx) || !std::isfinite(dy) ||
      (std::fabs(dx - anchor->offset.x) < 0.5 && std::fabs(dy - anchor->offset.y) < 0.5))
    return {true, std::nullopt};
  Element changed = *e;
  changed.style->set("anchorOffset", js_number_string(js_round(dx)) + "," + js_number_string(js_round(dy)));
  return {true, Operation{op::UpdateElement{std::move(changed)}}};
}

namespace {

/// `was` (an `order` that named `id`, without it) with `id` put back at the place `order` gives it:
/// between its neighbours there when `was` has them next to each other, after the one before when
/// that is `was`'s last (the one after then follows it), or before the one after when that is its
/// first. Nothing when it fits none of these, or when the result would not order all of `order`.
std::optional<std::vector<ElementId>> reorder_in(std::vector<ElementId> was, const ElementId& id,
                                                 const std::vector<ElementId>& order) {
  const auto self = std::ranges::find(order, id);
  if (self == order.end()) return std::nullopt;
  const ElementId* before = self != order.begin() ? &*(self - 1) : nullptr;
  const ElementId* after = self + 1 != order.end() ? &*(self + 1) : nullptr;
  const auto before_at = before ? std::ranges::find(was, *before) : was.end();
  const auto after_at = after ? std::ranges::find(was, *after) : was.end();
  if (before_at != was.end()) {
    const auto next = before_at + 1;
    if (after ? after_at != was.end() && after_at == next : next == was.end()) {
      was.insert(next, id);
    } else if (after && after_at == was.end() && next == was.end()) {
      was.push_back(id);
      was.push_back(*after);
    } else {
      return std::nullopt;
    }
  } else if (after_at == was.begin() && after_at != was.end()) {
    // Nothing before it in `was`: the one before goes in too, when there is one.
    std::vector<ElementId> front;
    if (before) front.push_back(*before);
    front.push_back(id);
    was.insert(was.begin(), front.begin(), front.end());
  } else {
    return std::nullopt;
  }
  // Every name of `order` in its order (those it passed included), or the line would say less.
  auto at = was.begin();
  for (const auto& e : order) {
    at = std::ranges::find(at, was.end(), e);
    if (at == was.end()) return std::nullopt;
  }
  return was;
}

/// Whether a hint that places `id` still holds when `id` moves along its layer in a flow going
/// `direction`: a pin along the flow (`below` in a downward one), or an `align` along the layer.
bool holds_along_layer(const LayoutHint& hint, Direction direction) {
  const bool rows = direction == Direction::Down || direction == Direction::Up;
  if (const auto* pin = std::get_if<PinHint>(&hint))
    return rows ? pin->placement == Placement::Below || pin->placement == Placement::Above
                : pin->placement == Placement::LeftOf || pin->placement == Placement::RightOf;
  if (const auto* align = std::get_if<AlignHint>(&hint)) return (align->axis == Axis::Horizontal) == rows;
  return false;
}

/// place_operation for an `order` along a layer: `placing` are the view's hints that place `id`.
Operation row_order_operation(const View& view, std::string_view view_id, const ElementId& id, OrderHint order,
                          const std::vector<std::size_t>& placing) {
  // What each changed hint becomes, by index: nothing removes it.
  std::map<std::size_t, std::optional<LayoutHint>> changes;
  // A hint that holds the element only in a list (`align`, `order`) loses it; one left with fewer
  // than two names goes.
  auto without_id = [&](std::vector<ElementId> elements) {
    std::erase(elements, id);
    return elements;
  };
  for (std::size_t i : placing) {
    const LayoutHint& hint = view.hints[i];
    if (holds_along_layer(hint, view.layout.direction)) continue;
    if (const auto* align = std::get_if<AlignHint>(&hint)) {
      auto rest = without_id(align->elements);
      changes.emplace(i, rest.size() < 2 ? std::nullopt : std::optional<LayoutHint>{AlignHint{std::move(rest), align->axis}});
    } else {
      changes.emplace(i, std::nullopt);
    }
  }
  std::optional<std::size_t> last;
  std::vector<ElementId> last_rest;
  for (std::size_t i = 0; i < view.hints.size(); ++i) {
    const auto* was = std::get_if<OrderHint>(&view.hints[i]);
    if (!was || std::ranges::find(was->elements, id) == was->elements.end()) continue;
    auto rest = without_id(was->elements);
    changes[i] = rest.size() < 2 ? std::nullopt : std::optional<LayoutHint>{OrderHint{rest}};
    last = i;
    last_rest = std::move(rest);
  }
  bool absorbed = false;
  if (last)
    if (auto into = reorder_in(std::move(last_rest), id, order.elements)) {
      absorbed = true;
      // Already what the line says: it stays as it is.
      if (*into == std::get<OrderHint>(view.hints[*last]).elements) changes.erase(*last);
      else changes[*last] = LayoutHint{OrderHint{std::move(*into)}};
    }
  op::Batch batch;
  // Rewritten in place first, then removed last first, so the indices hold.
  for (auto& [i, change] : changes)
    if (change) batch.operations.emplace_back(op::ReplaceHint{std::string(view_id), i, std::move(*change)});
  for (auto it = changes.rbegin(); it != changes.rend(); ++it)
    if (!it->second) batch.operations.emplace_back(op::RemoveHint{std::string(view_id), it->first});
  if (!absorbed) batch.operations.emplace_back(op::AddHint{std::string(view_id), std::move(order), std::nullopt});
  return Operation{std::move(batch)};
}

}  // namespace

Result<Operation> place_operation(const Model& model, std::string_view view_id, const ElementId& id, LayoutHint hint) {
  const View* view = model.views.find(view_id);
  if (!view) return fail("View \"", view_id, "\" not found");
  std::vector<std::size_t> placing;
  for (std::size_t i = 0; i < view->hints.size(); ++i)
    if (hint_places(view->hints[i], id)) placing.push_back(i);
  if (auto* at = std::get_if<PinAtHint>(&hint); at && !at->width)
    for (std::size_t i : placing)
      if (const auto* was = std::get_if<PinAtHint>(&view->hints[i]); was && was->width && was->height) {
        at->width = was->width;
        at->height = was->height;
      }
  if (auto* order = std::get_if<OrderHint>(&hint))
    return row_order_operation(*view, view_id, id, std::move(*order), placing);
  op::Batch batch;
  // A hint of the same sort (a `pin … at` moved or resized) is rewritten where it stands; the
  // others are removed, last first so the indices hold, and a new sort of hint is appended.
  bool in_place = !placing.empty() && view->hints[placing.back()].index() == hint.index();
  if (in_place) batch.operations.emplace_back(op::ReplaceHint{std::string(view_id), placing.back(), hint});
  for (std::size_t i = placing.size() - (in_place ? 1 : 0); i-- > 0;)
    batch.operations.emplace_back(op::RemoveHint{std::string(view_id), placing[i]});
  if (!in_place) batch.operations.emplace_back(op::AddHint{std::string(view_id), std::move(hint), std::nullopt});
  return Operation{std::move(batch)};
}

Result<Operation> order_operation(const Model& model, std::string_view view_id, LayoutHint order) {
  const View* view = model.views.find(view_id);
  if (!view) return fail("View \"", view_id, "\" not found");
  // The view's first `order` becomes the new one where it stands; any others go, last first.
  std::vector<std::size_t> orders;
  for (std::size_t i = 0; i < view->hints.size(); ++i)
    if (std::holds_alternative<OrderHint>(view->hints[i])) orders.push_back(i);
  op::Batch batch;
  if (orders.empty()) {
    batch.operations.emplace_back(op::AddHint{std::string(view_id), std::move(order), std::nullopt});
    return Operation{std::move(batch)};
  }
  batch.operations.emplace_back(op::ReplaceHint{std::string(view_id), orders.front(), std::move(order)});
  for (std::size_t i = orders.size(); i-- > 1;)
    batch.operations.emplace_back(op::RemoveHint{std::string(view_id), orders[i]});
  return Operation{std::move(batch)};
}

Result<std::optional<Operation>> route_operation(const Model& model, std::string_view view_id,
                                                 const RelationshipId& relationship, const std::vector<Point>& points) {
  const View* view = model.views.find(view_id);
  if (!view) return fail("View \"", view_id, "\" not found");
  if (!model.relationships.contains(relationship)) return fail("Relationship \"", relationship, "\" not found");
  std::vector<std::size_t> routes;
  for (std::size_t i = 0; i < view->hints.size(); ++i)
    if (const auto* r = std::get_if<RouteHint>(&view->hints[i]); r && r->relationship == relationship)
      routes.push_back(i);
  // The last route wins in a fixed layout, so it is the one whose `from` and `to` stay.
  const RouteHint* was = routes.empty() ? nullptr : &std::get<RouteHint>(view->hints[routes.back()]);
  RouteHint route{relationship, {}, was ? was->exit : std::nullopt, was ? was->entry : std::nullopt};
  for (const auto& p : points) route.points.push_back({js_round(p.x), js_round(p.y)});
  bool empty = route.points.empty() && !route.exit && !route.entry;
  if (was && routes.size() == 1 && *was == route) return std::optional<Operation>{};
  if (!was && empty) return std::optional<Operation>{};
  op::Batch batch;
  if (!empty) {
    if (was) batch.operations.emplace_back(op::ReplaceHint{std::string(view_id), routes.back(), std::move(route)});
    else batch.operations.emplace_back(op::AddHint{std::string(view_id), std::move(route), std::nullopt});
  }
  for (std::size_t i = routes.size(); i-- > 0;)
    if (empty || i + 1 < routes.size())
      batch.operations.emplace_back(op::RemoveHint{std::string(view_id), routes[i]});
  if (batch.operations.size() == 1) return std::optional<Operation>{std::move(batch.operations.front())};
  return std::optional<Operation>{Operation{std::move(batch)}};
}

Result<std::optional<Operation>> move_operation(const Model& model, std::string_view view_id, const Geometry& geometry,
                                                const std::vector<ElementId>& ids, Point offset) {
  const View* view = model.views.find(view_id);
  if (!view) return fail("View \"", view_id, "\" not found");
  // A NaN or infinite offset would be printed into the text as `null`.
  if (!std::isfinite(offset.x) || !std::isfinite(offset.y)) return fail("The offset must be finite");
  if (offset.x == 0 && offset.y == 0) return std::optional<Operation>{};
  const auto& hints = view->hints;
  // What places each element, found in one pass (an `align` places all of its elements).
  std::map<std::string_view, std::vector<std::size_t>, std::less<>> placing;
  for (std::size_t i = 0; i < hints.size(); ++i) {
    if (const auto* pin = std::get_if<PinHint>(&hints[i])) placing[pin->element].push_back(i);
    else if (const auto* at = std::get_if<PinAtHint>(&hints[i])) placing[at->element].push_back(i);
    else if (const auto* align = std::get_if<AlignHint>(&hints[i]))
      for (const auto& e : align->elements) placing[e].push_back(i);
  }
  // The same hints `place_operation` would leave, planned against the view as it stands: every
  // rewrite first (a rewrite keeps every index), then the removals last first, then the new hints.
  // A run of rewrites patches the text in one pass.
  std::vector<Operation> replaced, added;
  std::set<std::size_t, std::greater<>> removed;
  std::set<std::string_view, std::less<>> moving;
  for (const auto& id : ids)
    if (geometry.nodes.contains(id) && model.elements.contains(id)) moving.insert(id);
  // The drawn children of each container (only a fixed view wraps unpinned containers round them).
  bool fixed = view->layout.algorithm == "fixed";
  std::map<std::string_view, std::vector<std::string_view>, std::less<>> children;
  // Adornments ride on their parents and do not count: they neither make nor size a container.
  // Nor do ports, which sit on their owner's edge and follow it.
  if (fixed) {
    const KindBaseResolver library = library::builtin_kind_bases(model.libraries);
    for (const auto& e : model.elements)
      if (e.parent && !anchor_of(e) && geometry.nodes.contains(e.id) && geometry.nodes.contains(*e.parent) &&
          !is_port_kind(model.kinds, e.kind, library))
        children[*e.parent].push_back(e.id);
  }
  std::set<std::string_view, std::less<>> done;
  for (const auto& id : ids) {
    if (!moving.count(id) || !done.insert(id).second) continue;
    const Box* box = geometry.nodes.find(id);
    if (fixed) {
      // An adornment rides on its parent: moved with it, it needs nothing; moved alone, it keeps
      // its parent and its spot on it, offset to where it was dropped.
      AdornmentMove adorned = adornment_move(model, geometry, id, {box->x + offset.x, box->y + offset.y});
      if (adorned.adornment) {
        // An adornment exists and has a drawn parent.
        const Element* e = model.elements.find(id);
        if (!moving.count(*e->parent) && adorned.change) added.push_back(std::move(*adorned.change));
        continue;
      }
    }
    PinAtHint pin{id, js_round(box->x + offset.x), js_round(box->y + offset.y), std::nullopt, std::nullopt};
    auto found = placing.find(std::string_view(id));
    std::vector<std::size_t> own = found == placing.end() ? std::vector<std::size_t>{} : found->second;
    bool pinned_at = std::any_of(own.begin(), own.end(),
                                 [&](std::size_t i) { return std::holds_alternative<PinAtHint>(hints[i]); });
    if (auto kids = children.find(std::string_view(id)); fixed && kids != children.end() && !pinned_at) {
      // A fixed view wraps an unpinned container round its children: when they all move, it
      // follows them as it is; otherwise it is pinned at its drawn size, as the drag showed it.
      if (std::all_of(kids->second.begin(), kids->second.end(), [&](std::string_view k) { return moving.count(k); }))
        continue;
      pin.width = std::max(1.0, js_round(box->width));
      pin.height = std::max(1.0, js_round(box->height));
    }
    for (std::size_t i : own)
      if (const auto* was = std::get_if<PinAtHint>(&hints[i]); was && was->width && was->height) {
        pin.width = was->width;
        pin.height = was->height;
      }
    bool in_place = !own.empty() && std::holds_alternative<PinAtHint>(hints[own.back()]);
    if (in_place) {
      // A move that rounds to nothing (a fraction of a unit at a high zoom) leaves its pin alone.
      if (!(own.size() == 1 && std::get<PinAtHint>(hints[own.back()]) == pin))
        replaced.emplace_back(op::ReplaceHint{std::string(view_id), own.back(), std::move(pin)});
      own.pop_back();
    } else {
      added.emplace_back(op::AddHint{std::string(view_id), std::move(pin), std::nullopt});
    }
    removed.insert(own.begin(), own.end());
  }
  if (fixed) {
    // A line whose two ends both move keeps its shape: its bend points move with them. Its last
    // route is the one a fixed layout draws; earlier ones go, as `route_operation` leaves them.
    std::map<std::string_view, std::vector<std::size_t>, std::less<>> routes;
    for (std::size_t i = 0; i < hints.size(); ++i)
      if (const auto* route = std::get_if<RouteHint>(&hints[i])) routes[route->relationship].push_back(i);
    for (const auto& [id, at] : routes) {
      const auto& last = std::get<RouteHint>(hints[at.back()]);
      const Relationship* r = model.relationships.find(id);
      if (last.points.empty() || !r || !moving.count(r->source.element) || !moving.count(r->target.element)) continue;
      RouteHint shifted{last.relationship, {}, last.exit, last.entry};
      shifted.points.reserve(last.points.size());
      for (const auto& p : last.points) shifted.points.push_back({js_round(p.x + offset.x), js_round(p.y + offset.y)});
      if (!(at.size() == 1 && shifted == last))
        replaced.emplace_back(op::ReplaceHint{std::string(view_id), at.back(), std::move(shifted)});
      removed.insert(at.begin(), at.end() - 1);
    }
  }
  std::vector<Operation> steps = std::move(replaced);
  for (std::size_t i : removed) steps.emplace_back(op::RemoveHint{std::string(view_id), i});
  for (auto& step : added) steps.push_back(std::move(step));
  if (steps.empty()) return std::optional<Operation>{};
  if (steps.size() == 1) return std::optional<Operation>{std::move(steps.front())};
  return std::optional<Operation>{Operation{op::Batch{std::move(steps)}}};
}

namespace {

/// Rewrites the last hint of `T`'s sort about `id` where it stands (or appends one), and removes
/// the earlier ones; with nullopt removes them all. Nothing when that is how the view reads already.
template <class T>
Result<std::optional<Operation>> subject_operation(const Model& model, std::string_view view_id, const ElementId& id,
                                                   std::optional<T> hint) {
  const View* view = model.views.find(view_id);
  if (!view) return fail("View \"", view_id, "\" not found");
  if (!model.elements.contains(id)) return fail("Element \"", id, "\" not found");
  std::vector<std::size_t> found;
  for (std::size_t i = 0; i < view->hints.size(); ++i)
    if (const auto* h = std::get_if<T>(&view->hints[i]); h && h->element == id) found.push_back(i);
  if (!hint && found.empty()) return std::optional<Operation>{};
  if (hint && found.size() == 1 && std::get<T>(view->hints[found[0]]) == *hint) return std::optional<Operation>{};
  op::Batch batch;
  if (hint) {
    if (!found.empty()) batch.operations.emplace_back(op::ReplaceHint{std::string(view_id), found.back(), *hint});
    else batch.operations.emplace_back(op::AddHint{std::string(view_id), *hint, std::nullopt});
  }
  // Last first, so the indices hold.
  for (std::size_t i = found.size(); i-- > 0;)
    if (!hint || i + 1 < found.size()) batch.operations.emplace_back(op::RemoveHint{std::string(view_id), found[i]});
  if (batch.operations.size() == 1) return std::optional<Operation>{std::move(batch.operations.front())};
  return std::optional<Operation>{Operation{std::move(batch)}};
}

}  // namespace

Result<std::optional<Operation>> size_operation(const Model& model, std::string_view view_id, const ElementId& id,
                                                std::optional<Size> size) {
  std::optional<SizeHint> hint;
  if (size) hint = SizeHint{id, std::max(1.0, js_round(size->width)), std::max(1.0, js_round(size->height))};
  return subject_operation(model, view_id, id, hint);
}

Result<std::optional<Operation>> fit_operation(const Model& model, std::string_view view_id,
                                               const std::vector<ElementId>& ids, const KindBaseResolver& library) {
  const View* view = model.views.find(view_id);
  if (!view) return fail("View \"", view_id, "\" not found");
  for (const auto& id : ids)
    if (!model.elements.contains(id)) return fail("Element \"", id, "\" not found");
  const std::set<std::string_view> fitted(ids.begin(), ids.end());
  // In a fixed view a container without a pin wraps its children; with one it keeps its box.
  std::set<std::string, std::less<>> containers;
  if (view->layout.algorithm == "fixed") {
    auto resolved = resolve_view(model, view_id, library ? library : library::builtin_kind_bases(model.libraries));
    if (!resolved) return resolved.error();
    // An adornment or a port does not make its parent a container.
    for (const auto& e : resolved->elements)
      if (e.parent && !anchor_of(e) && !resolved->is_port(e.id) && fitted.contains(*e.parent))
        containers.insert(*e.parent);
  }
  op::Batch batch;
  // Last first, so the indices hold.
  for (std::size_t i = view->hints.size(); i-- > 0;) {
    const LayoutHint& hint = view->hints[i];
    if (const auto* size = std::get_if<SizeHint>(&hint); size && fitted.contains(size->element)) {
      batch.operations.emplace_back(op::RemoveHint{std::string(view_id), i});
    } else if (const auto* pin = std::get_if<PinAtHint>(&hint); pin && fitted.contains(pin->element)) {
      if (containers.contains(pin->element)) {
        batch.operations.emplace_back(op::RemoveHint{std::string(view_id), i});
      } else if (pin->width || pin->height) {
        PinAtHint placed{pin->element, pin->x, pin->y, std::nullopt, std::nullopt};
        batch.operations.emplace_back(op::ReplaceHint{std::string(view_id), i, std::move(placed)});
      }
    }
  }
  if (batch.operations.empty()) return std::optional<Operation>{};
  if (batch.operations.size() == 1) return std::optional<Operation>{std::move(batch.operations.front())};
  return std::optional<Operation>{Operation{std::move(batch)}};
}

Result<std::optional<Operation>> connector_operation(const Model& model, std::string_view view_id,
                                                     const RelationshipId& relationship,
                                                     const std::optional<std::string>& label) {
  const View* view = model.views.find(view_id);
  if (!view) return fail("View \"", view_id, "\" not found");
  if (!model.relationships.contains(relationship)) return fail("Relationship \"", relationship, "\" not found");
  if (label && label->empty()) return fail("A line's connectors are matched by their label; write one, such as \"A\"");
  if (label && view->layout.algorithm == "sequence")
    return fail("A sequence view draws steps, not lines, so it draws no connectors");
  if (label && draws_scenario_on_boxes(model, *view))
    return fail("A scenario drawn on the boxes draws its messages, not lines, so it draws no connectors");
  std::vector<std::size_t> connectors, routes;
  for (std::size_t i = 0; i < view->hints.size(); ++i) {
    if (const auto* c = std::get_if<ConnectorHint>(&view->hints[i]); c && c->relationship == relationship)
      connectors.push_back(i);
    else if (const auto* r = std::get_if<RouteHint>(&view->hints[i]); r && r->relationship == relationship)
      routes.push_back(i);
  }
  op::Batch batch;
  // The hints that go, last first so that the indices before them hold.
  std::vector<std::size_t> removed;
  if (label) {
    ConnectorHint hint{relationship, *label};
    if (connectors.empty()) {
      removed = routes;
    } else {
      // The last connector wins; the earlier ones and every route go.
      if (std::get<ConnectorHint>(view->hints[connectors.back()]) != hint)
        batch.operations.emplace_back(op::ReplaceHint{std::string(view_id), connectors.back(), hint});
      removed.assign(connectors.begin(), connectors.end() - 1);
      removed.insert(removed.end(), routes.begin(), routes.end());
    }
    std::sort(removed.begin(), removed.end());
    for (std::size_t i = removed.size(); i-- > 0;)
      batch.operations.emplace_back(op::RemoveHint{std::string(view_id), removed[i]});
    if (connectors.empty())
      batch.operations.emplace_back(op::AddHint{std::string(view_id), std::move(hint), std::nullopt});
  } else {
    for (std::size_t i = connectors.size(); i-- > 0;)
      batch.operations.emplace_back(op::RemoveHint{std::string(view_id), connectors[i]});
  }
  if (batch.operations.empty()) return std::optional<Operation>{};
  if (batch.operations.size() == 1) return std::optional<Operation>{std::move(batch.operations.front())};
  return std::optional<Operation>{Operation{std::move(batch)}};
}

std::optional<std::string> connector_label(const Model& model, std::string_view view_id,
                                           const RelationshipId& relationship) {
  const View* view = model.views.find(view_id);
  if (!view) return std::nullopt;
  // The last connector for the line wins, as it does when the view is drawn.
  for (auto it = view->hints.rbegin(); it != view->hints.rend(); ++it)
    if (const auto* c = std::get_if<ConnectorHint>(&*it); c && c->relationship == relationship) return c->label;
  return std::nullopt;
}

std::string free_connector_label(const Model& model, std::string_view view_id) {
  std::set<std::string_view, std::less<>> taken;
  if (const View* view = model.views.find(view_id))
    for (const auto& h : view->hints)
      if (const auto* c = std::get_if<ConnectorHint>(&h)) taken.insert(c->label);
  for (int round = 0;; ++round)
    for (char letter = 'A'; letter <= 'Z'; ++letter) {
      std::string label(1, letter);
      if (round > 0) label += std::to_string(round);
      if (!taken.contains(label)) return label;
    }
}

Result<std::optional<Operation>> rotate_operation(const Model& model, std::string_view view_id, const ElementId& id,
                                                  double degrees) {
  double d = std::fmod(degrees, 360);
  if (d > 180) d -= 360;
  if (d <= -180) d += 360;
  d = js_round(d * 10) / 10;
  if (d == -180) d = 180;
  std::optional<RotateHint> hint;
  if (d != 0) hint = RotateHint{id, d};
  return subject_operation(model, view_id, id, hint);
}

ElementId fresh_element_id(const Model& model, std::string_view base, const std::optional<ElementId>& parent) {
  std::string local;
  for (char c : base)
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') local.push_back(c);
  if (local.empty()) local = "node";
  std::string prefix = parent ? *parent + "." : "";
  // Not a line's name, a kind or a style block's name either: a block of the new id would
  // start naming the element (or style both it and the line or the kind).
  auto named = [&](const std::string& id) {
    return std::any_of(model.styles.begin(), model.styles.end(), [&](const StyleRule& r) { return r.kind == id; });
  };
  for (int n = 1;; ++n) {
    std::string id = prefix + local + std::to_string(n);
    if (!model.elements.contains(id) && !model.scenarios.contains(id) && !model.relationships.contains(id) &&
        !named(id) && !kind_in_use(model, id))
      return id;
  }
}

std::string new_element_name(const ElementId& id, std::string_view kind_label, bool hide_name) {
  if (hide_name) return std::string(last_name(id));
  std::string label(kind_label.empty() ? std::string_view(last_name(id)) : kind_label);
  // "Accept event action" reads "accept event action" in a sentence. A label that is a name, or
  // starts with one, keeps its first capital: its first word has a capital past its first letter
  // ("BigQuery", "UML class"), a later word is capitalised ("Cloud Run", "Google Cloud product"),
  // or every later word but a joining word starts with a capital ("Cloud SQL", "Backup for GKE").
  // What makes it a sentence is a later word in lower case that is not a joining word
  // ("Food ordering AI agent"). (The labels are English, as "New" is.)
  auto upper = [](char c) { return c >= 'A' && c <= 'Z'; };
  auto lower = [](char c) { return c >= 'a' && c <= 'z'; };
  auto is_name = [&](std::string_view s) {
    static constexpr std::string_view kJoining[] = {"a",  "an", "and", "as", "by", "for", "in",
                                             "of", "on", "or",  "the", "to", "with"};
    const std::size_t first_end = std::min(s.find(' '), s.size());
    if (std::ranges::any_of(s.substr(1, first_end - 1), upper)) return true;
    bool capital_word = false;  // a later word that starts with a capital, not a joining word alone
    bool all_capitals = true;
    for (std::size_t at = first_end; at < s.size();) {
      const std::size_t start = at + 1;
      const std::size_t end = std::min(s.find(' ', start), s.size());
      const std::string_view word = s.substr(start, end - start);
      at = end;
      if (word.empty()) continue;
      if (upper(word[0]) && std::ranges::any_of(word, lower)) return true;
      if (upper(word[0]))
        capital_word = true;
      else if (std::ranges::find(kJoining, word) == std::ranges::end(kJoining))
        all_capitals = false;
    }
    return capital_word && all_capitals;
  };
  if (!label.empty() && upper(label[0]) && !is_name(label)) label[0] = ascii_lower(label[0]);
  return "New " + label;
}

Created create_operation(const Model& model, const std::string& kind, const std::optional<ElementId>& parent,
                         const std::optional<std::string>& name, const std::optional<std::string>& shape) {
  // A library kind (`alias:kind`) names its elements after the kind, not the alias.
  std::string base(kind_name(kind));
  ElementId id = fresh_element_id(model, base, parent);
  Element e = make_element(id, kind, name.value_or("New " + base), parent);
  if (!shape) return {id, op::AddElement{std::move(e)}};
  // A shape is a look: the element's own style block draws it.
  StyleRule rule{StyleTarget::Elements, id, std::nullopt, {}};
  rule.style.set("shape", *shape);
  return {id, op::Batch{{op::AddElement{std::move(e)}, op::AddStyleRule{std::move(rule), std::nullopt}}}};
}

namespace {

/// Whether an element of `lineage` (its kind and those it is built on) is of a kind on `side` of a
/// connection; an empty side takes any element.
bool takes(const std::vector<std::string>& lineage, const std::vector<std::string>& side) {
  return side.empty() || std::ranges::find_first_of(lineage, side) != lineage.end();
}

}  // namespace

Operation connect_operation(const Model& model, const ElementId& source, const ElementId& target,
                            const std::optional<std::string>& label, const std::vector<LineConnection>& connections,
                            const KindBaseResolver& bases) {
  Endpoint from{source}, to{target};
  // The line kind its library draws between the two ends' kinds (`connects`): the first that takes
  // them as drawn, else the first that takes them the other way round, and the line then runs from
  // the target (from the comment a line attaches, from the entity that takes part).
  std::optional<std::string> kind;
  if (!connections.empty()) {
    KindBaseResolver fallback;
    const KindBaseResolver& resolve_bases = bases ? bases : (fallback = library::builtin_kind_bases(model.libraries));
    auto lineage = [&](const ElementId& id) {
      const Element* e = model.elements.find(id);
      return e ? kind_lineage(model.kinds, e->kind, resolve_bases) : std::vector<std::string>{};
    };
    const std::vector<std::string> sources = lineage(source), targets = lineage(target);
    for (const auto& c : connections)
      if (takes(sources, c.source) && takes(targets, c.target)) {
        kind = c.kind;
        break;
      }
    if (!kind)
      for (const auto& c : connections)
        if (takes(targets, c.source) && takes(sources, c.target)) {
          kind = c.kind;
          std::swap(from, to);
          break;
        }
  }
  int index = 1;
  while (model.relationships.contains(dsl::relationship_id(from, to, index))) ++index;
  Relationship r = make_relationship(dsl::relationship_id(from, to, index), from, to, label);
  r.kind = std::move(kind);
  return op::AddRelationship{std::move(r)};
}

namespace {

/// The name a relationship had in the text: its id when that is a name, else nothing (derived).
std::optional<std::string> name_of(const Relationship& relationship) {
  if (dsl::is_identifier(relationship.id)) return relationship.id;
  return std::nullopt;
}


}  // namespace

/// Why relationship `existing` cannot be given `name` (nothing: derive its id from the ends).
std::optional<Error> relationship_name_problem(const Model& model, const Relationship& existing,
                                               const std::optional<std::string>& name) {
  // A line that a line ends on, or that an element is on, is written there by its name.
  if (!name && name_of(existing))
    if (auto by = named_by(model, existing.id))
      return Error{"\"" + *by + "\" names this line, so it keeps a name"};
  // A route or a connector finds a line by its ends only when no other line joins them.
  if (!name && name_of(existing) && dsl::lines_between(model, existing) > 1)
    for (const auto& view : model.views)
      for (const auto& hint : view.hints)
        if (const RelationshipId* line = hint_line(hint); line && *line == existing.id)
          return Error{"View \"" + view.id +
                       "\" routes or connects this line, and other lines join its ends, so it keeps a name"};
  if (!name || name == name_of(existing)) return std::nullopt;
  if (!dsl::is_identifier(*name))
    return Error{"\"" + *name + "\" is not a name: use letters, digits and _, not starting with a digit"};
  if (model.relationships.contains(*name)) return Error{"Another relationship is already named \"" + *name + "\""};
  // A style block names an element by its id and a line by its name, so the two differ.
  if (model.elements.contains(*name)) return Error{"An element is already named \"" + *name + "\""};
  // A kind's name picks the kind.
  if (*name == kTagKeyword) return Error{"\"tag\" starts a tag in a selector: name the line otherwise"};
  if (is_kind_name(model, *name)) return Error{"\"" + *name + "\" is a kind's name: name the line otherwise"};
  return std::nullopt;
}

Result<std::optional<Operation>> update_relationship_operation(const Model& model, const Relationship& relationship,
                                                               const std::optional<std::string>& name,
                                                               RelationshipId* renamed) {
  const Relationship* existing = model.relationships.find(relationship.id);
  if (!existing) return fail("Relationship \"", relationship.id, "\" not found");
  if (renamed) *renamed = relationship.id;
  if (relationship.kind && relationship.kind != existing->kind)
    if (auto clash = kind_name_problem(model, *relationship.kind)) return Error{std::move(*clash)};
  std::optional<std::string> was = name_of(*existing);

  op::RenameRelationships rename;
  RelationshipId id = relationship.id;
  if (name != was) {
    if (auto problem = relationship_name_problem(model, *existing, name)) return *problem;
    // Ids as reading the text back gives them: names stay, derived ids count the lines between
    // the same ends declared before them.
    rename = dsl::rederive_relationship_ids(model, {{relationship.id, name.value_or(std::string())}});
    for (const auto& r : rename.renames)
      if (r.from == relationship.id) id = r.to;
  }
  Relationship updated = relationship;
  updated.id = id;
  Relationship renamed_existing = *existing;
  renamed_existing.id = id;
  std::vector<Operation> steps;
  if (!rename.renames.empty()) steps.emplace_back(std::move(rename));
  if (!(updated == renamed_existing)) steps.emplace_back(op::UpdateRelationship{std::move(updated)});
  if (renamed) *renamed = id;
  if (steps.empty()) return std::optional<Operation>{};
  if (steps.size() == 1) return std::optional<Operation>{std::move(steps.front())};
  return std::optional<Operation>{Operation{op::Batch{std::move(steps)}}};
}

std::optional<std::string> element_id_problem(std::string_view source, const dsl::ParseResult& parsed,
                                              const ElementId& id, std::string_view local_id) {
  // A dry run of the rename: it patches a copy of the text and reads it back, only for a name that
  // passes the cheap checks before it.
  auto rename = rename_element(source, parsed, id, local_id);
  if (rename) return std::nullopt;
  return std::move(rename.error().message);
}

std::optional<std::string> kind_name_problem(const Model& model, std::string_view kind) {
  if (kind.find(':') != std::string_view::npos) return std::nullopt;  // a library's kind
  auto problem = [&](std::string_view what) {
    return "\"" + std::string(kind) + "\" is " + std::string(what) + "'s name, and a kind's name is not an id";
  };
  for (const auto& e : model.elements)
    if (last_name(e.id) == kind) return problem("an element");
  for (const auto& s : model.scenarios)
    if (last_name(s.id) == kind) return problem("a scenario");
  if (model.relationships.contains(kind)) return problem("a line");
  return std::nullopt;
}

std::vector<FieldProblem> element_problems(std::string_view source, const dsl::ParseResult& parsed,
                                           const Element& edited, std::string_view local_id,
                                           const KindResolver& kinds) {
  std::vector<FieldProblem> out;
  if (!parsed.model.elements.contains(edited.id)) return out;
  if (auto problem = element_id_problem(source, parsed, edited.id, local_id)) out.push_back({"id", std::move(*problem)});
  auto name_problem = [](std::string_view what, const std::string& value) {
    return "\"" + value + "\" is not a " + std::string(what) +
           ": use letters, digits and _, or alias:name from a library";
  };
  if (edited.kind.empty())
    out.push_back({"kind", "Every element has a kind: container, person, or one from a library"});
  else if (!is_qualified_name(edited.kind))
    out.push_back({"kind", name_problem("kind", edited.kind)});
  else if (const Element* was = parsed.model.elements.find(edited.id); was && was->kind != edited.kind)
    if (auto clash = kind_name_problem(parsed.model, edited.kind)) out.push_back({"kind", std::move(*clash)});
  if (edited.shape && !is_qualified_name(*edited.shape)) out.push_back({"shape", name_problem("shape", *edited.shape)});
  if (edited.style)
    if (auto why = inline_style_problem(*edited.style)) out.push_back({"style", std::move(*why)});
  if (auto why = attachment_problem(parsed.model, edited)) out.push_back({"on", std::move(*why)});
  const auto styled = std::find_if(edited.compartments.begin(), edited.compartments.end(),
                                   [](const Compartment& c) { return is_element_style_key(c.name); });
  if (styled != edited.compartments.end()) {
    out.push_back({"compartments", "\"" + styled->name + "\" is a style key: an element's look goes in its Style field"});
  } else if (auto why = compartments_problem(edited)) {
    out.push_back({"compartments", std::move(*why)});
  } else if (const Element* was = parsed.model.elements.find(edited.id);
             was && (was->compartments != edited.compartments || was->kind != edited.kind)) {
    // A line in a compartment the kind lacks: the text would refuse it.
    if (auto names = library::kind_compartments(parsed.model.kinds, edited.kind, kinds)) {
      const std::string_view drawn = library::table_drawn(parsed.model.kinds, edited.kind, kinds);
      for (const auto& c : edited.compartments)
        if (!drawn.empty() || std::find(names->begin(), names->end(), c.name) == names->end()) {
          out.push_back({"compartments", no_compartment_message(edited.kind, c.name, *names, drawn)});
          break;
        }
    }
  }
  if (auto why = membership_problem(parsed.model, edited.id, edited.member_of, Member::Element))
    out.push_back({"in", std::move(*why)});
  return out;
}

std::vector<FieldProblem> relationship_problems(const Model& model, const Relationship& edited,
                                                const std::optional<std::string>& name) {
  std::vector<FieldProblem> out;
  const Relationship* existing = model.relationships.find(edited.id);
  if (!existing) return out;
  if (auto problem = relationship_name_problem(model, *existing, name)) out.push_back({"name", std::move(problem->message)});
  if (edited.kind && !is_qualified_name(*edited.kind))
    out.push_back({"kind", "A kind is a name, such as async or uml:inherits"});
  else if (edited.kind && edited.kind != existing->kind)
    if (auto clash = kind_name_problem(model, *edited.kind)) out.push_back({"kind", std::move(*clash)});
  if (edited.style)
    if (auto why = inline_style_problem(*edited.style)) out.push_back({"style", std::move(*why)});
  if (auto why = membership_problem(model, edited.id, edited.member_of, Member::Line))
    out.push_back({"in", std::move(*why)});
  return out;
}

Result<std::optional<Operation>> reconnect_operation(const dsl::ParseResult& parsed, const RelationshipId& id, End end,
                                                     const Endpoint& to) {
  const Model& model = parsed.model;
  const Relationship* existing = model.relationships.find(id);
  if (!existing) return Error{"Relationship \"" + id + "\" not found"};
  op::ReconnectRelationship op{id, existing->source, existing->target, {}};
  (end == End::Source ? op.source : op.target) = to;
  if (op.source == existing->source && op.target == existing->target) return std::optional<Operation>{};
  // Derive every unnamed id again in declaration order, as reading the text back will: the moved
  // line takes its new endpoints' id, and parallel lines on either pair may renumber.
  auto named = [&](const RelationshipId& rid) {
    auto source = parsed.source_map.relationships.find(rid);
    return source == parsed.source_map.relationships.end() || source->second.id.has_value();
  };
  std::set<std::string, std::less<>> taken;
  for (const auto& r : model.relationships) {
    if (named(r.id)) continue;
    const Endpoint& source = r.id == id ? op.source : r.source;
    const Endpoint& target = r.id == id ? op.target : r.target;
    int index = 1;
    while (taken.count(dsl::relationship_id(source, target, index))) ++index;
    std::string derived = dsl::relationship_id(source, target, index);
    taken.insert(derived);
    if (derived != r.id) op.renames[r.id] = derived;
  }
  return std::optional<Operation>{std::move(op)};
}

Result<std::optional<Operation>> move_decoration_operation(const Model& model, std::string_view view_id,
                                                           std::size_t index, Point at) {
  const View* view = model.views.find(view_id);
  if (!view) return fail("View \"", view_id, "\" not found");
  if (index >= view->decorations.size()) return fail("The view has no decoration ", std::to_string(index));
  const Decoration& d = view->decorations[index];
  if (!std::isfinite(at.x) || !std::isfinite(at.y)) return fail("A decoration cannot move to a point that is not finite");
  if (!d.around.empty()) return std::optional<Operation>{};
  Decoration moved = d;
  moved.at = Point2{js_round(at.x), js_round(at.y)};
  moved.placement.reset();
  moved.reference.reset();
  if (moved == d) return std::optional<Operation>{};
  return std::optional<Operation>{op::ReplaceDecoration{view->id, index, std::move(moved)}};
}

std::optional<Operation> delete_operation(const Model& model, const Selection& selection, std::string_view view) {
  // The selected groups with every group inside them.
  std::set<std::string, std::less<>> doomed_groups;
  for (const auto& id : selection.groups)
    if (model.groups.contains(id)) doomed_groups.insert(id);
  std::vector<GroupId> removed_groups;
  if (!doomed_groups.empty()) {
    auto within = [&](const std::optional<GroupId>& group) {
      // Bounded: groups from JSON may be parents in a cycle.
      std::size_t steps = 0;
      for (auto g = group; g && steps <= model.groups.size(); ++steps) {
        if (doomed_groups.count(*g)) return true;
        const Group* found = model.groups.find(*g);
        g = found ? found->parent : std::nullopt;
      }
      return false;
    };
    for (const auto& g : model.groups)
      if (within(g.id)) removed_groups.push_back(g.id);
    doomed_groups.insert(removed_groups.begin(), removed_groups.end());
  }
  std::vector<ElementId> elements;  // the selected elements, then the selected groups' elements
  elements.reserve(selection.elements.size());
  for (const auto& id : selection.elements) elements.push_back(id);
  if (!doomed_groups.empty())
    for (const auto& e : model.elements)
      if (e.group && doomed_groups.count(*e.group)) elements.push_back(e.id);
  std::set<std::string, std::less<>> selected;
  for (const auto& id : elements)
    if (model.elements.contains(id)) selected.insert(id);
  auto covered = [&](const ElementId& id) {
    const Element* e = model.elements.find(id);
    for (auto p = e ? e->parent : std::nullopt; p;) {
      if (selected.count(*p)) return true;
      const Element* parent = model.elements.find(*p);
      p = parent ? parent->parent : std::nullopt;
    }
    return false;
  };
  // Roots in selection order (as the TypeScript Set keeps them).
  std::vector<ElementId> roots;
  std::set<std::string, std::less<>> seen;
  for (const auto& id : elements)
    if (selected.count(id) && !seen.count(id) && !covered(id)) {
      roots.push_back(id);
      seen.insert(id);
    }
  // A root that an earlier root removes (it is attached to that one) is not removed again.
  std::set<std::string, std::less<>> doomed;
  std::vector<ElementId> removed_roots;
  for (const auto& root : roots) {
    if (doomed.count(root)) continue;
    removed_roots.push_back(root);
    for (auto& id : removed_with(model, root)) doomed.insert(std::move(id));
  }
  op::Batch batch;
  // The decorations first, the last one first, so that each index still names its decoration.
  if (const View* v = selection.decorations.empty() ? nullptr : model.views.find(view)) {
    std::vector<std::size_t> indices;
    indices.reserve(selection.decorations.size());
    for (std::size_t i : selection.decorations)
      if (i < v->decorations.size()) indices.push_back(i);
    std::sort(indices.begin(), indices.end(), std::greater<>());
    indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
    for (std::size_t i : indices) batch.operations.emplace_back(op::RemoveDecoration{v->id, i});
  }
  // A line on another selected line goes with that one, so it is not removed again.
  auto taken = [&](const Relationship& r) {
    if (!r.source.relationship && !r.target.relationship) return false;
    return std::any_of(selection.relationships.begin(), selection.relationships.end(),
                       [&](const RelationshipId& other) { return other != r.id && ends_on(model, r.id, other); });
  };
  for (const auto& rid : selection.relationships) {
    const Relationship* r = model.relationships.find(rid);
    if (r && !taken(*r) && !doomed.count(r->source.element) && !doomed.count(r->target.element))
      batch.operations.emplace_back(op::RemoveRelationship{rid});
  }
  for (const auto& id : removed_roots) batch.operations.emplace_back(op::RemoveElement{id});
  // Emptied now, innermost first: a group goes once the groups in it are gone.
  auto depth = [&](const GroupId& id) {
    std::size_t d = 0;
    for (const Group* g = model.groups.find(id); g && g->parent && d <= model.groups.size(); ++d)
      g = model.groups.find(*g->parent);
    return d;
  };
  // Of siblings, the later one first: removing a block renumbers the later ones of its name.
  std::vector<std::pair<std::size_t, GroupId>> by_depth;
  by_depth.reserve(removed_groups.size());
  for (auto g = removed_groups.rbegin(); g != removed_groups.rend(); ++g)
    by_depth.emplace_back(depth(*g), std::move(*g));
  std::stable_sort(by_depth.begin(), by_depth.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  for (auto& [d, g] : by_depth) batch.operations.emplace_back(op::RemoveGroup{std::move(g)});
  if (batch.operations.empty()) return std::nullopt;
  if (batch.operations.size() == 1) return batch.operations.front();
  return Operation{std::move(batch)};
}

ViewId fresh_view_id(const Model& model) {
  for (int n = 1;; ++n) {
    std::string id = "view" + std::to_string(n);
    if (!model.views.contains(id)) return id;
  }
}

namespace {

/// Why `id` cannot name a new view of `model`, or nothing when it can.
std::optional<Error> bad_view_id(const Model& model, std::string_view id) {
  if (!dsl::is_identifier(id))
    return fail("\"", id, "\" is not a view name: use letters, digits and _, not starting with a digit");
  if (model.views.contains(id)) return fail("View \"", id, "\" already exists");
  return std::nullopt;
}

/// The views to write into the text before `id` can change, when `id` is drawn but not written:
/// the implied `default` view of a document without views, or the view of a scenario no view
/// draws. Writing a view into a document without any also writes `default`, so it stays drawn.
std::vector<Operation> write_out(const Model& declared, const Model& drawn, std::string_view id) {
  std::vector<Operation> out;
  const View* implied = declared.views.contains(id) ? nullptr : drawn.views.find(id);
  if (!implied) return out;
  out.emplace_back(op::AddView{*implied});
  if (declared.views.empty() && id != kDefaultViewId)
    if (const View* fallback = drawn.views.find(kDefaultViewId)) out.emplace_back(op::AddView{*fallback});
  return out;
}

}  // namespace

Result<Operation> add_view_operation(const Model& declared, const ViewId& id, const std::optional<ElementId>& scope) {
  Model drawn = with_default_view(declared);
  if (auto bad = bad_view_id(drawn, id)) return *bad;
  if (scope && !declared.elements.contains(*scope)) return fail("Element \"", *scope, "\" not found");
  Operation add = op::AddView{make_view(id, scope)};
  if (!declared.views.empty()) return add;
  return Operation{op::Batch{{op::AddView{make_view(std::string(kDefaultViewId))}, std::move(add)}}};
}

Result<Operation> remove_view_operation(const Model& declared, const ViewId& id) {
  if (!declared.views.contains(id)) return fail("View \"", id, "\" not found");
  if (declared.views.size() == 1) return fail("View \"", id, "\" is the only view; a document keeps one");
  return Operation{op::RemoveView{id}};
}

Result<std::optional<Operation>> rename_view_operation(const Model& declared, const ViewId& id, const ViewId& to) {
  Model drawn = with_default_view(declared);
  if (!drawn.views.contains(id)) return fail("View \"", id, "\" not found");
  if (to == id) return std::optional<Operation>{};
  if (auto bad = bad_view_id(drawn, to)) return *bad;
  // An implied view is written out and then renamed, so the session moves its layout along.
  auto ops = write_out(declared, drawn, id);
  if (ops.empty()) return std::optional<Operation>{op::RenameView{id, to}};
  ops.emplace_back(op::RenameView{id, to});
  return std::optional<Operation>{op::Batch{std::move(ops)}};
}

ReparentRoles reparent_roles(const ViewRender& render) {
  ReparentRoles roles;
  for (const auto& e : render.view.elements) {
    // An adornment rides on its parent: it neither leaves it nor makes it a container to drop in.
    const bool adornment = e.parent && anchor_of(e);
    if (e.on || e.on_relationship || adornment) roles.attached.insert(e.id);
    if (e.parent && !adornment && !render.view.is_port(e.id) && !render.geometry.row_tables.contains(e.id))
      roles.holders.insert(*e.parent);
  }
  return roles;
}

std::vector<DrawnDecoration> drawn_decorations(const ViewRender& render) {
  std::vector<DrawnDecoration> out;
  const auto& written = render.view.view.decorations;
  out.reserve(render.geometry.decorations.size());
  for (const auto& g : render.geometry.decorations) {
    if (g.index >= written.size()) continue;
    const Decoration& d = written[g.index];
    DrawnDecoration& drawn = out.emplace_back();
    drawn.index = g.index;
    drawn.kind = d.kind;
    drawn.box = g.box;
    drawn.front = d.kind != DecorationKind::Box;
    drawn.movable = d.around.empty();
    if (d.text && !d.text->empty() && d.kind != DecorationKind::Legend) drawn.name = *d.text;
    else if (d.name) drawn.name = *d.name;
    else
      drawn.name = d.kind == DecorationKind::Note   ? "Note"
                   : d.kind == DecorationKind::Text ? "Text"
                   : d.kind == DecorationKind::Box  ? "Box"
                                                    : "Legend";
  }
  return out;
}

std::vector<DrawnGroup> drawn_groups(const ViewRender& render) {
  std::vector<DrawnGroup> out;
  const auto& groups = render.view.groups;
  if (groups.empty()) return out;
  constexpr std::size_t kNone = static_cast<std::size_t>(-1);
  // Indexes built once, so each element walks its own chains: O(elements × depth), not a scan of
  // the elements per group.
  std::unordered_map<std::string_view, std::size_t> group_index;
  group_index.reserve(groups.size());
  for (std::size_t i = 0; i < groups.size(); ++i) group_index.emplace(groups[i].id, i);
  std::vector<std::size_t> parent(groups.size(), kNone), slot(groups.size(), kNone);
  for (std::size_t i = 0; i < groups.size(); ++i) {
    if (groups[i].parent)
      if (auto it = group_index.find(*groups[i].parent); it != group_index.end()) parent[i] = it->second;
    std::string node = group_node_id(groups[i].id);
    if (!render.geometry.nodes.contains(node)) continue;
    slot[i] = out.size();
    DrawnGroup& drawn = out.emplace_back();
    drawn.id = groups[i].id;
    drawn.name = groups[i].name;
    drawn.node = std::move(node);
  }
  const auto& elements = render.view.elements;
  std::unordered_map<std::string_view, std::size_t> element_index;
  element_index.reserve(elements.size());
  for (std::size_t i = 0; i < elements.size(); ++i) element_index.emplace(elements[i].id, i);
  // The element that last reached each group, so an element joins a group once, in view order.
  std::vector<std::size_t> stamp(groups.size(), kNone);
  for (std::size_t e = 0; e < elements.size(); ++e) {
    // The element, then each element it is inside: a group any of them is declared in has it.
    std::size_t at = e;
    for (std::size_t up = 0; at != kNone && up <= elements.size(); ++up) {
      const Element& el = elements[at];
      if (el.group)
        if (auto it = group_index.find(*el.group); it != group_index.end())
          for (std::size_t g = it->second, steps = 0; g != kNone && stamp[g] != e && steps <= groups.size();
               g = parent[g], ++steps) {
            stamp[g] = e;
            if (slot[g] != kNone) out[slot[g]].members.push_back(elements[e].id);
          }
      auto p = el.parent ? element_index.find(*el.parent) : element_index.end();
      at = p == element_index.end() ? kNone : p->second;
    }
  }
  return out;
}

std::vector<ElementId> drop_candidates(const Model& model, const std::vector<ElementId>& visible,
                                       const NameSet& ports) {
  std::set<std::string, std::less<>> parents;
  for (const auto& id : visible)
    if (const Element* e = model.elements.find(id); e && e->parent && !ports.contains(id)) parents.insert(*e->parent);
  std::vector<ElementId> out;
  for (const auto& id : visible)
    if (!parents.count(id) && !ports.contains(id)) out.push_back(id);
  return out;
}

// ── Session ─────────────────────────────────────────────────────────────────────────────────────

Session::Session(std::string source, ShapeProvider shapes)
    : provider_(std::move(shapes)), source_(std::move(source)), measure_(create_measure()) {
  reparse();
}

void Session::update_shapes(bool force) {
  if (!provider_) return;
  if (!force && resolved_ && uses_ == model_.libraries) return;
  uses_ = model_.libraries;
  resolved_ = true;
  art_ = provider_(model_);
  measure_ = create_measure(default_theme(), art_.shapes, art_.kinds);
}

bool Session::placed_row(std::string_view view_id, const ElementId& id) {
  auto last = last_geometry(view_id);
  return last && (*last)->row_tables.count(id) > 0;
}

void Session::set_parse_options(ParseOptionsProvider provider) {
  options_provider_ = std::move(provider);
  options_.reset();
  // The text is already parsed: asked with its model, and parsed again when it gets options or
  // was parsed with others. Without a provider it is read plainly.
  const bool had = parsed_.options.libraries != nullptr;
  if (!options_provider_) {
    if (had) reparse();
    return;
  }
  if (ask_parse_options(parsed_.model) || had) reparse();
}

bool Session::ask_parse_options(const Model& model) {
  const bool had = options_ && options_->second;
  options_.emplace(library_uses_key(model.libraries), options_provider_(model));
  return had || options_->second;
}

dsl::ParseResult Session::parse_with_options() {
  ++parses_;
  if (!options_provider_) return dsl::parse(source_);
  // Asked while the text is parsed, once its `use` lines are read: the options of the lines last
  // seen, which an edit seldom changes, else the provider's for these. One parse either way.
  bool asked = false;
  dsl::ParseResult parsed = dsl::parse(source_, [&](const std::vector<LibraryUse>& uses) {
    asked = true;
    Model with;
    with.libraries = uses;
    if (std::string key = library_uses_key(with.libraries); !options_ || options_->first != key)
      options_.emplace(std::move(key), options_provider_(with));
    return options_->second;
  });
  // No `use` lines: no options, and an edit that adds some asks (adopt).
  if (!asked) options_.emplace(library_uses_key(parsed.model.libraries), std::nullopt);
  return parsed;
}

void Session::refresh_libraries() {
  // The host has more libraries: ask again, and read the text with them when there are any.
  if (options_provider_ && ask_parse_options(parsed_.model)) {
    parsed_ = parse_with_options();
    model_ = with_default_view(parsed_.model);
    drop_layer_.reset();
  }
  update_shapes(true);
  if (listener_) listener_(SessionEvent{SessionEvent::Kind::Libraries, {}, nullptr});
}

void Session::reparse() {
  parsed_ = parse_with_options();
  model_ = with_default_view(parsed_.model);
  drop_layer_.reset();
  update_shapes();
}

void Session::set_source(std::string source) {
  std::string before = std::exchange(source_, std::move(source));
  reparse();
  if (listener_) listener_(SessionEvent{SessionEvent::Kind::Source, before, nullptr});
}

Result<ViewRender> Session::render(std::string_view view_id, bool in_notation) {
  auto view = resolve_view(model_, view_id, kind_bases(art_.kinds));
  if (!view) return view.error();
  if (!in_notation) view->view.notation.reset();
  // A notation draws the library's kinds its own way, sizes too: such a view gets its own art.
  std::optional<LibraryArt> drawn;
  if (const auto& n = view->view.notation; n && art_.notations && art_.notations(*n)) drawn = notation_art(art_, n);
  const LibraryArt& art = drawn ? *drawn : art_;
  draw_in_notation(*view, art);
  // Labels are measured in the theme's font sizes.
  Theme theme = theme_for(*view, art.themes);
  const Theme& base = default_theme();
  bool own_measure =
      drawn.has_value() || theme.font_size != base.font_size || theme.small_font_size != base.small_font_size;
  Measure themed = own_measure ? create_measure(theme, art.shapes, art.kinds) : Measure{};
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
  return ViewRender{std::move(*view), std::move(geometry), std::move(scene)};
}

namespace {

/// Whether an operation (or any step of a batch) changes the view with this id.
bool touches_view(const Operation& op, std::string_view id) {
  return std::visit(
      [&](const auto& o) -> bool {
        using T = std::decay_t<decltype(o)>;
        if constexpr (std::is_same_v<T, op::Batch>) {
          return std::any_of(o.operations.begin(), o.operations.end(),
                             [&](const Operation& step) { return touches_view(step, id); });
        } else if constexpr (requires { o.view; }) {
          if constexpr (std::is_convertible_v<decltype(o.view), std::string_view>)
            return std::string_view(o.view) == id;
          else
            return false;
        } else {
          return false;
        }
      },
      static_cast<const Operation::variant&>(op));
}

/// The view renames an operation makes (a batch's in order), as (from, to) pairs.
void view_renames(const Operation& op, std::vector<std::pair<ViewId, ViewId>>& out) {
  if (const auto* batch = std::get_if<op::Batch>(&op)) {
    for (const auto& step : batch->operations) view_renames(step, out);
  } else if (const auto* rename = std::get_if<op::RenameView>(&op)) {
    out.emplace_back(rename->id, rename->to);
  }
}

}  // namespace

Result<dsl::SourceUpdate> Session::apply(const Operation& requested) {
  auto prepared = prepare(requested);
  if (!prepared) return prepared.error();
  auto& [op, update] = *prepared;
  return adopt(op, std::move(update));
}

RelationshipId follow_line_renames(RelationshipId id, const std::vector<op::RenameRelationships::Rename>& renames) {
  for (const auto& r : renames)
    if (r.from == id) return r.to;
  return id;
}

Selection follow_line_renames(Selection selection, const std::vector<op::RenameRelationships::Rename>& renames) {
  if (renames.empty()) return selection;
  for (auto& line : selection.relationships) line = follow_line_renames(std::move(line), renames);
  return selection;
}

Result<std::pair<Operation, dsl::SourceUpdate>> Session::prepare(const Operation& requested) const {
  // A document without views is drawn in an implied `view default`, and a scenario no view draws
  // in a view of its own; neither is in the text. A change to such a view (a drag, a resize)
  // writes the view into the text first, so it has somewhere to go.
  Operation op = requested;
  std::vector<Operation> first;
  const bool any_implied = parsed_.model.views.empty() || !parsed_.model.scenarios.empty();
  if (any_implied) {
    Model drawn = with_default_view(parsed_.model);
    for (const auto& v : drawn.views)
      if (!parsed_.model.views.contains(v.id) && touches_view(requested, v.id)) {
        first = write_out(parsed_.model, drawn, v.id);
        break;
      }
  }
  if (!first.empty()) {
    op::Batch batch{std::move(first)};
    if (const auto* inner = std::get_if<op::Batch>(&requested))
      batch.operations.insert(batch.operations.end(), inner->operations.begin(), inner->operations.end());
    else
      batch.operations.push_back(requested);
    op = std::move(batch);
  }
  auto update = dsl::update_source(source_, op, &parsed_);
  if (!update) return update.error();
  return std::pair{std::move(op), std::move(*update)};
}

Result<std::optional<StepChange>> Session::edit_steps(std::string_view id, StepEdit edit,
                                                     std::optional<std::size_t> row, std::string_view text) {
  auto change = edit_scenario_steps(source_, parsed_, id, edit, row, text);
  if (!change || !*change) return change;
  // No operation made it, so no view is renamed: an empty batch says so.
  (*change)->update = adopt(op::Batch{}, std::move((*change)->update));
  return change;
}

Result<std::optional<StepChange>> Session::edit_steps_on_canvas(std::string_view id, const StepGesture& gesture) {
  auto change = edit_scenario_on_canvas(source_, parsed_, id, gesture);
  if (!change || !*change) return change;
  (*change)->update = adopt(op::Batch{}, std::move((*change)->update));
  return change;
}

dsl::SourceUpdate Session::adopt(const Operation& op, dsl::SourceUpdate update) {
  std::string before = std::exchange(source_, update.source);
  parsed_ = update.result;
  // An edit of the `use` lines may change the libraries the text is read with.
  if (options_provider_ && (!options_ || options_->first != library_uses_key(parsed_.model.libraries)) &&
      ask_parse_options(parsed_.model)) {
    parsed_ = parse_with_options();
    update.result = parsed_;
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
    for (const auto& r : update.renamed_lines) lines.emplace_back(r.from, r.to);
    for (auto& [view, geometry] : last_) geometry.edges.rename_all(lines);
  }
  model_ = with_default_view(parsed_.model);
  drop_layer_.reset();
  update_shapes();
  if (listener_) listener_(SessionEvent{SessionEvent::Kind::Source, before, &update});
  return update;
}

Result<const Geometry*> Session::last_geometry(std::string_view view_id) {
  auto last = last_.find(view_id);
  if (last == last_.end()) {
    auto rendered = render(view_id);
    if (!rendered) return rendered.error();
    last = last_.find(view_id);
    if (last == last_.end()) return fail("View \"", view_id, "\" has no layout");
  }
  return &last->second;
}

std::optional<DropLayer> Session::layer_of(const ResolvedView& view, const Geometry& last, const ElementId& id) const {
  // The nodes the layout lays out beside it may share its layer: those of the layout graph with the
  // same parent (an element or a group) and the same lanes, and neither a lane nor a box drawn
  // round its members, which no layer holds. The graph is the layout's own, so its siblings are
  // the engines'. It is built with the default measure, which does not know a library's lanes or
  // tables: the lanes are read from the drawn geometry instead, rows have no layer (drop_hint),
  // and a group of either sort is no mate.
  const LayoutGraph graph = to_layout_graph(view, default_measure());
  // Only lanes split a layer; a box drawn round its members does not (layered.cpp).
  const auto& lanes = last.lanes;
  auto lanes_of = [&lanes](const LayoutNode& n) {
    std::vector<std::string_view> in;
    for (const auto& g : n.in)
      if (lanes.contains(g)) in.push_back(g);
    std::ranges::sort(in);
    return in;
  };
  const auto self = std::ranges::find(graph.nodes, id, &LayoutNode::id);
  if (self == graph.nodes.end() || self->grouping != Grouping::None || lanes.contains(id)) return std::nullopt;
  const auto in = lanes_of(*self);
  DropLayer layer{view.view.layout.direction, {}, false};
  for (const auto& n : graph.nodes)
    // Group and connector nodes are not the model's elements.
    if (n.id != id && n.grouping == Grouping::None && !lanes.contains(n.id) && n.parent == self->parent &&
        model_.elements.contains(n.id) && lanes_of(n) == in)
      layer.mates.push_back(n.id);
  return layer;
}

Result<std::optional<LayoutHint>> Session::drop_hint(std::string_view view_id, const ElementId& id,
                                                     const Box& dropped, bool freeform) {
  // What only a notation draws (a Chen diamond) is not the model's: no hint moves it.
  if (drawn_only(id) || !model_.elements.contains(id)) return std::optional<LayoutHint>{};
  auto last = last_geometry(view_id);
  if (!last) return last.error();
  // A row stays where its table puts it.
  if ((*last)->row_tables.count(id)) return std::optional<LayoutHint>{};
  auto view = resolve_view(model_, view_id, kind_bases(art_.kinds));
  if (!view) return view.error();
  // A lifeline goes between the lifelines its middle is dropped between: an `order` of them all.
  if (view->view.layout.algorithm == "sequence") {
    const auto& seq = (*last)->sequence;
    if (!seq || !seq->lifelines.contains(id)) return std::optional<LayoutHint>{};
    const std::vector<ElementId> now = seq->lifelines.keys();
    const double x = dropped.x + dropped.width / 2;
    OrderHint order;
    order.elements.reserve(now.size());
    bool placed = false;
    for (const auto& other : now) {
      if (other == id) continue;
      if (!placed && x < seq->lifelines.find(other)->x) {
        order.elements.push_back(id);
        placed = true;
      }
      order.elements.push_back(other);
    }
    if (!placed) order.elements.push_back(id);
    if (order.elements == now) return std::optional<LayoutHint>{};
    return std::optional<LayoutHint>{std::move(order)};
  }
  // A fixed layout ignores relative hints, so a node goes exactly where it is dropped; an
  // adornment gets no hint at all, it keeps riding on its parent.
  if (view->view.layout.algorithm == "fixed") {
    if (adornment_move(model_, **last, id, {dropped.x, dropped.y}).adornment) return std::optional<LayoutHint>{};
    freeform = true;
  }
  // A port goes where it is dropped, on its owner's edge (place_ports).
  if (view->is_port(id)) freeform = true;
  std::vector<ElementId> visible;
  for (const auto& e : view->elements)
    if (!(*last)->row_tables.count(e.id)) visible.push_back(e.id);
  // The nodes the layout lays out beside it may share its layer: those of the layout graph with the
  // same parent (an element or a group) and the same lanes, and neither a lane nor a box drawn
  // round its members, which no layer holds. The graph is the layout's own, so its siblings are
  // the engines'. It is built with the default measure, which does not know a library's lanes or
  // tables: the lanes are read from the drawn geometry instead, rows have no layer (above), and a
  // group of either sort is no mate. Radial and force layouts have no layers.
  std::optional<DropLayer> layer;
  const std::string& algorithm = view->view.layout.algorithm;
  // The same for every pointer move of one drag: worked out once, until the text or a layout changes.
  if (!freeform && algorithm != "radial" && algorithm != "force") {
    if (!drop_layer_ || drop_layer_->view != view_id || drop_layer_->id != id)
      drop_layer_ = DropLayerCache{std::string(view_id), id, layer_of(*view, **last, id)};
    layer = drop_layer_->layer;
  }
  return hint_for_drop(**last, id, dropped, drop_candidates(model_, visible, view->ports), freeform, layer);
}

Result<std::string> Session::export_svg(std::string_view view_id) {
  auto r = render(view_id);
  if (!r) return r.error();
  std::optional<LibraryArt> drawn;
  if (const auto& n = r->view.view.notation; n && art_.notations && art_.notations(*n)) drawn = notation_art(art_, n);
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

Result<std::optional<dsl::SourceUpdate>> Session::drop(std::string_view view_id, const ElementId& id,
                                                       const Box& dropped, bool freeform) {
  if (drawn_only(id) || !model_.elements.contains(id)) return std::optional<dsl::SourceUpdate>{};
  if (const View* view = model_.views.find(view_id); view && view->layout.algorithm == "fixed") {
    auto last = last_geometry(view_id);
    if (!last) return last.error();
    if (AdornmentMove adorned = adornment_move(model_, **last, id, {dropped.x, dropped.y}); adorned.adornment) {
      if (!adorned.change) return std::optional<dsl::SourceUpdate>{};
      auto update = apply(*adorned.change);
      if (!update) return update.error();
      return std::optional<dsl::SourceUpdate>{std::move(*update)};
    }
  }
  auto hint = drop_hint(view_id, id, dropped, freeform);
  if (!hint) return hint.error();
  if (!*hint) return std::optional<dsl::SourceUpdate>{};
  // A lifeline's `order` lists every lifeline and is the view's one `order`; an `order` along a
  // layer goes in as place_operation says.
  const auto drawn = last_.find(view_id);
  const bool lifeline =
      drawn != last_.end() && drawn->second.sequence && std::holds_alternative<OrderHint>(**hint);
  Result<Operation> op = lifeline ? order_operation(model_, view_id, std::move(**hint))
                                  : place_operation(model_, view_id, id, std::move(**hint));
  if (!op) return op.error();
  // An `order` the text already says (one the layout did not follow) changes nothing.
  if (const auto* batch = std::get_if<op::Batch>(&*op); batch && batch->operations.empty())
    return std::optional<dsl::SourceUpdate>{};
  auto update = apply(*op);
  if (!update) return update.error();
  return std::optional<dsl::SourceUpdate>{std::move(*update)};
}

Result<dsl::SourceUpdate> Session::connect(const ElementId& source, const ElementId& target,
                                           const std::optional<std::string>& label) {
  if (drawn_only(source) || drawn_only(target)) {
    // `~employs` is the line `employs` drawn as a node: a line to the line is written `x -> employs`.
    const std::string& drawn = drawn_only(source) ? source : target;
    const auto colon = drawn.find(':');
    const std::string line = drawn.substr(1, colon == std::string::npos ? std::string::npos : colon - 1);
    if (line.find("->") != std::string::npos)  // an unnamed line's derived id
      return Error{"This box is a line drawn by the view's notation: to draw a line to it, name the line "
                   "(`name = …`) and write `x -> name`"};
    return Error{"This box is the line \"" + line + "\" drawn by the view's notation: a line to it is written `x -> " +
                 line + "`"};
  }
  return apply(connect_operation(model_, source, target, label, art_.line_connections, kind_bases(art_.kinds)));
}

std::optional<ElementId> Session::row_parent(std::string_view view_id, const std::string& kind,
                                             const std::optional<ElementId>& selected,
                                             std::optional<bool> row) const {
  if (!selected || !measure_.outline) return std::nullopt;
  if (!row) {
    Element added;
    added.kind = kind;
    apply_declared_kind(model_.kinds, added);
    row = measure_.outline(added) == "row";
  }
  if (!*row) return std::nullopt;
  // The selected element as the view draws it: with its declared kind's and its style rules' shape.
  auto view = resolve_view(model_, view_id, kind_bases(art_.kinds));
  if (!view) return std::nullopt;
  auto into = std::ranges::find(view->elements, *selected, &Element::id);
  if (into == view->elements.end()) return std::nullopt;
  const std::string table =
      measure_.container ? measure_.container(*into, view->kinds).shape : measure_.outline(*into);
  if (table == "table") return *selected;
  // Beside a selected row, so Add, Add makes an entity's attributes one after another.
  if (measure_.outline(*into) == "row") return into->parent;
  return std::nullopt;
}

bool Session::is_port(const ElementId& id) const {
  const Element* e = model_.elements.find(id);
  return e && is_port_kind(model_.kinds, e->kind, kind_bases(art_.kinds));
}

bool Session::takes_body_fill(const ElementId& id) const {
  const Element* e = model_.elements.find(id);
  if (!e) return false;
  const KindBaseResolver bases = kind_bases(art_.kinds);
  bool holds = false;
  for (const Element& child : model_.elements)
    if (child.parent == id && !is_port_kind(model_.kinds, child.kind, bases)) {
      holds = true;
      break;
    }
  // Drawn with the shape its style blocks or its declared kind give it, as resolve_view gives it.
  Element drawn = *e;
  apply_rule_shape(RuleIndex(model_.styles, model_.kinds, bases), drawn);
  apply_declared_kind(model_.kinds, drawn);
  return dd::takes_body_fill(drawn, holds, art_.kinds);
}

Result<std::pair<ElementId, dsl::SourceUpdate>> Session::create(const std::string& kind,
                                                                const std::optional<ElementId>& parent,
                                                                const std::optional<std::string>& name,
                                                                const std::optional<std::string>& shape) {
  // A port holds nothing (the language reports anything in one), so nothing is added to one.
  if (parent && is_port(*parent)) return Error{"A port holds nothing, and \"" + *parent + "\" is a port"};
  // A library kind's element is named after the kind's label, or not at all when it hides it.
  std::optional<std::string> named = name;
  if (!named && art_.kinds && kind.find(':') != std::string::npos)
    if (auto art = art_.kinds(kind))
      named = new_element_name(fresh_element_id(model_, kind_name(kind), parent), art->label, art->hide_name);
  Created c = create_operation(model_, kind, parent, named, shape);
  auto update = apply(c.operation);
  if (!update) return update.error();
  return std::pair{c.id, std::move(*update)};
}

Result<std::optional<dsl::SourceUpdate>> Session::move_decoration(std::string_view view_id, std::size_t index,
                                                                  Point at) {
  auto op = move_decoration_operation(model_, view_id, index, at);
  if (!op) return op.error();
  if (!*op) return std::optional<dsl::SourceUpdate>{};
  auto update = apply(**op);
  if (!update) return update.error();
  return std::optional<dsl::SourceUpdate>{std::move(*update)};
}

Result<std::optional<dsl::SourceUpdate>> Session::move(std::string_view view_id, const std::vector<ElementId>& ids,
                                                       Point offset) {
  auto last = last_geometry(view_id);
  if (!last) return last.error();
  // Rows go with their tables.
  std::vector<ElementId> moved;
  for (const auto& id : ids)
    if (!(*last)->row_tables.count(id)) moved.push_back(id);
  if (moved.empty()) return std::optional<dsl::SourceUpdate>{};
  auto op = move_operation(model_, view_id, **last, moved, offset);
  if (!op) return op.error();
  if (!*op) return std::optional<dsl::SourceUpdate>{};
  auto update = apply(**op);
  if (!update) return update.error();
  return std::optional<dsl::SourceUpdate>{std::move(*update)};
}

Result<std::optional<dsl::SourceUpdate>> Session::remove(const Selection& selection, std::string_view view) {
  auto op = delete_operation(model_, selection, view);
  if (!op) return std::optional<dsl::SourceUpdate>{};
  auto update = apply(*op);
  if (!update) return update.error();
  return std::optional<dsl::SourceUpdate>{std::move(*update)};
}

namespace {

Result<const View*> fixed_view(const Model& model, std::string_view view_id, std::string_view what) {
  const View* view = model.views.find(view_id);
  if (!view) return fail("View \"", view_id, "\" not found");
  if (view->layout.algorithm != "fixed")
    return fail(what, " works in views with `layout fixed`; this one is laid out automatically");
  return view;
}

}  // namespace

Result<std::optional<dsl::SourceUpdate>> Session::resize(std::string_view view_id, const ElementId& id,
                                                         const Box& box) {
  if (drawn_only(id)) return std::optional<dsl::SourceUpdate>{};  // the notation sizes it
  const View* found = model_.views.find(view_id);
  if (!found) return Error{"View \"" + std::string(view_id) + "\" not found"};
  if (!model_.elements.contains(id)) return Error{"Element \"" + id + "\" not found"};
  if (placed_row(view_id, id)) return std::optional<dsl::SourceUpdate>{};  // its table sizes it
  if (found->layout.algorithm != "fixed") {
    auto op = size_operation(model_, view_id, id, Size{box.width, box.height});
    if (!op) return op.error();
    if (!*op) return std::optional<dsl::SourceUpdate>{};
    auto update = apply(**op);
    if (!update) return update.error();
    return std::optional<dsl::SourceUpdate>{std::move(*update)};
  }
  auto view = fixed_view(model_, view_id, "Resizing");
  if (!view) return view.error();
  if (const Element* e = model_.elements.find(id); e && anchor_of(*e)) {
    // An adornment keeps its spot on its parent: the new corner goes into its anchor offset and
    // the new size into `size`.
    auto last = last_geometry(view_id);
    if (!last) return last.error();
    if (AdornmentMove adorned = adornment_move(model_, **last, id, {box.x, box.y}); adorned.adornment) {
      auto sized = size_operation(model_, view_id, id, Size{box.width, box.height});
      if (!sized) return sized.error();
      std::vector<Operation> steps;
      if (adorned.change) steps.push_back(std::move(*adorned.change));
      if (*sized) steps.push_back(std::move(**sized));
      if (steps.empty()) return std::optional<dsl::SourceUpdate>{};
      auto update = apply(steps.size() == 1 ? std::move(steps.front()) : Operation{op::Batch{std::move(steps)}});
      if (!update) return update.error();
      return std::optional<dsl::SourceUpdate>{std::move(*update)};
    }
  }
  PinAtHint pin{id, js_round(box.x), js_round(box.y), std::max(1.0, js_round(box.width)),
                std::max(1.0, js_round(box.height))};
  const auto& hints = (*view)->hints;
  for (std::size_t i = hints.size(); i-- > 0;)
    if (hint_places(hints[i], id)) {
      if (hints[i] == LayoutHint{pin}) return std::optional<dsl::SourceUpdate>{};
      break;
    }
  auto op = place_operation(model_, view_id, id, std::move(pin));
  if (!op) return op.error();
  auto update = apply(*op);
  if (!update) return update.error();
  return std::optional<dsl::SourceUpdate>{std::move(*update)};
}

Result<std::optional<dsl::SourceUpdate>> Session::fit(std::string_view view_id, const std::vector<ElementId>& ids) {
  std::vector<ElementId> written;
  for (const auto& id : ids)
    if (!drawn_only(id)) written.push_back(id);
  if (written.empty()) return std::optional<dsl::SourceUpdate>{};
  auto op = fit_operation(model_, view_id, written, kind_bases(art_.kinds));
  if (!op) return op.error();
  if (!*op) return std::optional<dsl::SourceUpdate>{};
  auto update = apply(**op);
  if (!update) return update.error();
  return std::optional<dsl::SourceUpdate>{std::move(*update)};
}

Result<std::optional<dsl::SourceUpdate>> Session::rotate(std::string_view view_id, const ElementId& id,
                                                         double degrees) {
  if (drawn_only(id) || placed_row(view_id, id)) return std::optional<dsl::SourceUpdate>{};
  auto op = rotate_operation(model_, view_id, id, degrees);
  if (!op) return op.error();
  if (!*op) return std::optional<dsl::SourceUpdate>{};
  auto update = apply(**op);
  if (!update) return update.error();
  return std::optional<dsl::SourceUpdate>{std::move(*update)};
}

Result<std::optional<dsl::SourceUpdate>> Session::reroute(std::string_view view_id, const RelationshipId& relationship,
                                                          const std::vector<Point>& points) {
  if (drawn_only(relationship)) return std::optional<dsl::SourceUpdate>{};  // a half of a line drawn as a node
  auto view = fixed_view(model_, view_id, "Moving bend points");
  if (!view) return view.error();
  // A line from a row is drawn from the row's side, square; bend points would be ignored.
  // Clearing a route (no points) is still allowed, so a leftover one can go.
  if (const Relationship* r = model_.relationships.find(relationship);
      r && !points.empty() && (placed_row(view_id, r->source.element) || placed_row(view_id, r->target.element)))
    return std::optional<dsl::SourceUpdate>{};
  auto op = route_operation(model_, view_id, relationship, points);
  if (!op) return op.error();
  if (!*op) return std::optional<dsl::SourceUpdate>{};
  auto update = apply(**op);
  if (!update) return update.error();
  return std::optional<dsl::SourceUpdate>{std::move(*update)};
}

Result<std::optional<dsl::SourceUpdate>> Session::set_connector(std::string_view view_id,
                                                                const RelationshipId& relationship,
                                                                const std::optional<std::string>& label) {
  auto op = connector_operation(model_, view_id, relationship, label);
  if (!op) return op.error();
  if (!*op) return std::optional<dsl::SourceUpdate>{};
  auto update = apply(**op);
  if (!update) return update.error();
  return std::optional<dsl::SourceUpdate>{std::move(*update)};
}

Result<std::optional<Session::Reconnected>> Session::reconnect(const RelationshipId& id, End end, const Endpoint& to) {
  if (drawn_only(id) || drawn_only(to.element) || (to.relationship && drawn_only(*to.relationship)))
    return std::optional<Reconnected>{};
  auto op = reconnect_operation(parsed_, id, end, to);
  if (!op) return op.error();
  if (!*op) return std::optional<Reconnected>{};
  const auto& reconnect = std::get<op::ReconnectRelationship>(**op);
  auto renamed = reconnect.renames.find(id);
  RelationshipId after = renamed == reconnect.renames.end() ? id : renamed->second;
  auto update = apply(**op);
  if (!update) return update.error();
  after = follow_line_renames(std::move(after), update->renamed_lines);
  return std::optional<Reconnected>{Reconnected{std::move(after), std::move(*update)}};
}

std::vector<TagLook> view_tag_looks(const Model& model, std::string_view view_id, const ThemeResolver& themes) {
  const View* view = model.views.find(view_id);
  if (!view) return {};
  const std::optional<std::string>& name = view->theme ? view->theme : model.theme;
  if (!name) return tag_looks(default_theme());
  auto theme = resolve_theme(*name, model.themes, themes);
  return tag_looks(theme ? *theme : default_theme());
}

namespace {

/// The look `look` gives an item: its element look for an element, its line look for a line.
const Style& look_for(const TagLook& look, bool line) { return line ? look.line : look.element; }

/// Whether two looks set a key in common, so that an item takes one or the other.
bool overlap(const Style& a, const Style& b) {
  return std::ranges::any_of(a, [&](const auto& kv) { return b.find(kv.first) != nullptr; });
}

/// Whether a look only colours (fill, stroke, text): one a swatch may swap for another. A look
/// that says more (a declared theme's `critical`, with its wide outline) is a tag with a meaning,
/// which a click never takes off.
bool only_colours(const Style& look) {
  return std::ranges::all_of(
      look, [](const auto& kv) { return kv.first == "fill" || kv.first == "stroke" || kv.first == "fontColor"; });
}

/// The selected items the theme draws, so that a swatch can style them. An import keeps
/// draw.io's look (ImportedLooks): its own `style "…"`, or the tag blocks the importer wrote.
struct StyledItems {
  std::vector<const Element*> elements;
  std::vector<const Relationship*> lines;
  [[nodiscard]] bool empty() const { return elements.empty() && lines.empty(); }
};
Result<StyledItems> styled_items(const Model& model, const Selection& selection) {
  StyledItems out;
  std::optional<ImportedLooks> imported;
  auto keeps_import = [&](const auto& item) {
    if (!keeps_inline_look(item.properties)) return false;
    if (!imported) imported.emplace(model.styles, model.kinds, library::builtin_kind_bases(model.libraries));
    return imported->look(item, item.style).has_value();
  };
  for (const auto& id : selection.elements) {
    const Element* e = model.elements.find(id);
    if (!e) return Error{"Element \"" + id + "\" not found"};
    if (!keeps_import(*e)) out.elements.push_back(e);
  }
  for (const auto& id : selection.relationships) {
    const Relationship* r = model.relationships.find(id);
    if (!r) return Error{"Relationship \"" + id + "\" not found"};
    if (!keeps_import(*r)) out.lines.push_back(r);
  }
  return out;
}

/// Whether `look` styles every kind of item in `items`: one for lines alone does nothing to an
/// element.
bool styles_all(const TagLook& look, const StyledItems& items) {
  return !(!items.elements.empty() && look.element.empty()) && !(!items.lines.empty() && look.line.empty());
}

bool has_tag(const std::vector<std::string>& tags, std::string_view tag) {
  return std::ranges::find(tags, tag) != tags.end();
}

/// Whether every item has the tag.
bool all_tagged(const StyledItems& items, std::string_view tag) {
  return std::ranges::all_of(items.elements, [&](const Element* e) { return has_tag(e->tags, tag); }) &&
         std::ranges::all_of(items.lines, [&](const Relationship* r) { return has_tag(r->tags, tag); });
}

}  // namespace

std::vector<StyleSwatch> style_swatches(const Model& model, const Selection& selection,
                                        const std::vector<TagLook>& looks) {
  std::vector<StyleSwatch> out;
  auto items = styled_items(model, selection);
  if (!items || items->empty()) return out;
  out.reserve(looks.size());
  for (const auto& look : looks) {
    if (!styles_all(look, *items)) continue;
    auto colour = [&](std::string_view key) {
      const std::string* v = look.element.find(key);
      if (!v && key != "fill") v = look.line.find(key);
      return v ? *v : std::string();
    };
    out.push_back({look.tag, colour("fill"), colour("stroke"), colour("fontColor"), all_tagged(*items, look.tag)});
  }
  return out;
}

Result<std::optional<Operation>> tag_look_operation(const Model& model, const Selection& selection,
                                                    const std::vector<TagLook>& looks, const std::string& tag) {
  auto clicked = std::ranges::find(looks, tag, &TagLook::tag);
  if (clicked == looks.end()) return Error{"\"" + tag + "\" is not a style of this view's theme"};
  auto items = styled_items(model, selection);
  if (!items) return items.error();
  // The same items, and the same looks, as the swatches.
  if (selection.elements.empty() && selection.relationships.empty()) return std::optional<Operation>{};
  if (items->empty()) return Error{"The selection keeps its imported look, which predefined styles do not change"};
  if (!styles_all(*clicked, *items))
    return Error{"\"" + tag + "\" styles only " + (clicked->line.empty() ? "elements" : "lines")};
  // A second click on the style every item has takes it off.
  const bool all_have = all_tagged(*items, tag);
  // Another look the item keeps (a tag with a meaning) that sets the same keys may hide the
  // clicked one, as the theme's later rule wins; the click says so rather than maybe doing
  // nothing visible.
  auto hiding = [&](const std::vector<std::string>& tags, bool line) -> const std::string* {
    for (const auto& t : tags) {
      auto other = std::ranges::find(looks, t, &TagLook::tag);
      if (t != tag && other != looks.end() && !only_colours(look_for(*other, line)) &&
          overlap(look_for(*other, line), look_for(*clicked, line)))
        return &t;
    }
    return nullptr;
  };
  if (!all_have) {
    for (const Element* e : items->elements)
      if (const std::string* t = hiding(e->tags, false))
        return Error{"\"" + e->id + "\" has \"" + *t + "\", which sets the same keys; take it off first"};
    for (const Relationship* r : items->lines)
      if (const std::string* t = hiding(r->tags, true))
        return Error{"\"" + r->id + "\" has \"" + *t + "\", which sets the same keys; take it off first"};
  }
  // The tags afterwards: `tag` added last (or taken off), and the other looks that only colour
  // and set a key the clicked one sets taken off, as the item can show only one of them. Every
  // other tag stays.
  auto retagged = [&](const std::vector<std::string>& tags, bool line) {
    const Style& wanted = look_for(*clicked, line);
    auto replaced = [&](const std::string& t) {
      if (t == tag) return all_have;
      auto other = std::ranges::find(looks, t, &TagLook::tag);
      return !all_have && other != looks.end() && only_colours(look_for(*other, line)) &&
             overlap(look_for(*other, line), wanted);
    };
    std::vector<std::string> out;
    for (const auto& t : tags)
      if (!replaced(t)) out.push_back(t);
    if (!all_have && !has_tag(out, tag)) out.push_back(tag);
    return out;
  };
  op::Batch batch;
  for (const Element* found : items->elements) {
    if (auto tags = retagged(found->tags, false); tags != found->tags) {
      Element e = *found;
      e.tags = std::move(tags);
      batch.operations.emplace_back(op::UpdateElement{std::move(e)});
    }
  }
  for (const Relationship* found : items->lines) {
    if (auto tags = retagged(found->tags, true); tags != found->tags) {
      Relationship r = *found;
      r.tags = std::move(tags);
      batch.operations.emplace_back(op::UpdateRelationship{std::move(r)});
    }
  }
  if (batch.operations.empty()) return std::optional<Operation>{};
  if (batch.operations.size() == 1) return std::optional<Operation>{std::move(batch.operations.front())};
  return std::optional<Operation>{Operation{std::move(batch)}};
}

std::vector<TagLook> Session::tag_looks(std::string_view view_id) const {
  return view_tag_looks(model_, view_id, art_.themes);
}

Result<std::optional<dsl::SourceUpdate>> Session::set_tag_look(std::string_view view_id, const Selection& selection,
                                                               const std::string& tag) {
  auto op = tag_look_operation(model_, selection, tag_looks(view_id), tag);
  if (!op) return op.error();
  if (!*op) return std::optional<dsl::SourceUpdate>{};
  auto update = apply(**op);
  if (!update) return update.error();
  return std::optional<dsl::SourceUpdate>{std::move(*update)};
}

Result<std::optional<dsl::SourceUpdate>> Session::update_element(const Element& element) {
  const Element* existing = model_.elements.find(element.id);
  if (!existing) return Error{"Element \"" + element.id + "\" not found"};
  if (*existing == element) return std::optional<dsl::SourceUpdate>{};
  if (element.kind != existing->kind)
    if (auto clash = kind_name_problem(model_, element.kind)) return Error{std::move(*clash)};
  auto update = apply(op::UpdateElement{element});
  if (!update) return update.error();
  return std::optional<dsl::SourceUpdate>{std::move(*update)};
}

void Session::follow_in_layouts(const ElementId& id, const ElementId& to,
                                const std::map<RelationshipId, RelationshipId>& relationships,
                                const std::map<GroupId, GroupId>& groups) {
  std::vector<std::pair<std::string, std::string>> nodes;
  for (auto& [from, now] : renamed_ids(parsed_.model, id, to)) nodes.emplace_back(from, std::move(now));
  for (const auto& [from, now] : groups) nodes.emplace_back(group_node_id(from), group_node_id(now));
  std::vector<std::pair<std::string, std::string>> edges(relationships.begin(), relationships.end());
  for (auto& [view, geometry] : last_) {
    // At once: groups may renumber in a chain (`z/G` becomes `z/G#2` as `a/G` becomes `z/G`).
    geometry.nodes.rename_all(nodes);
    geometry.rotations.rename_all(nodes);
    geometry.attachments.rename_all(nodes);
    geometry.edges.rename_all(edges);
    std::map<std::string, std::string, std::less<>> rows;
    auto renamed_id = [&](const std::string& old) {
      auto it = std::find_if(nodes.begin(), nodes.end(), [&](const auto& n) { return n.first == old; });
      return it == nodes.end() ? old : it->second;
    };
    for (const auto& [row, table] : geometry.row_tables) rows.emplace(renamed_id(row), renamed_id(table));
    geometry.row_tables = std::move(rows);
  }
}

Result<std::optional<Session::Reparented>> Session::reparent(std::string_view view_id, const ElementId& id,
                                                             const std::optional<ElementId>& parent,
                                                             const std::optional<Box>& dropped, bool freeform) {
  // A box a notation draws for a line, and an adornment riding on its parent, move as drops do.
  const Element* element = model_.elements.find(id);
  auto as_drop = [&]() -> Result<std::optional<Reparented>> {
    if (!dropped) return std::optional<Reparented>{};
    auto update = drop(view_id, id, *dropped, freeform);
    if (!update) return update.error();
    if (!*update) return std::optional<Reparented>{};
    return std::optional<Reparented>{Reparented{id, std::move(**update)}};
  };
  if (!element && !drawn_only(id)) return Error{"Element \"" + id + "\" not found"};
  if (drawn_only(id) || (element->parent && anchor_of(*element))) return as_drop();
  if (is_port(id)) return Error{"A port stays on its element: move the element instead"};
  if (parent && is_port(*parent)) return Error{"A port holds nothing: drop it on an element"};
  ElementId to;
  auto op = move_element_operation(parsed_, id, parent, &to);
  if (!op) return op.error();
  // Already there (a notation can draw an element in another parent than the model's): a drop.
  if (!*op) return as_drop();
  const auto& move = std::get<op::MoveElement>(**op);
  std::vector<Operation> steps{**op};
  // It lands where it was let go, as a plain drop does (`pin … at`); placed by its neighbours
  // (Option/Alt), the layout places it, except in a fixed view, which pins it.
  const View* view = model_.views.find(view_id);
  if (dropped && view && (freeform || view->layout.algorithm == "fixed")) {
    auto moved = apply_operation(model_, **op);
    if (!moved) return moved.error();
    auto place = place_operation(moved->model, view_id, to,
                                 PinAtHint{to, js_round(dropped->x), js_round(dropped->y), std::nullopt, std::nullopt});
    if (!place) return place.error();
    // One flat batch: the text patches each step in place (a nested batch would be printed).
    if (auto* inner = std::get_if<op::Batch>(&*place))
      steps.insert(steps.end(), std::make_move_iterator(inner->operations.begin()),
                   std::make_move_iterator(inner->operations.end()));
    else
      steps.push_back(std::move(*place));
  }
  const bool pinned = steps.size() > 1;
  Operation change = pinned ? Operation{op::Batch{std::move(steps)}} : std::move(steps.front());
  auto prepared = prepare(change);
  if (!prepared) return prepared.error();
  // As a rename does, a move the text cannot write in place is refused rather than printing the
  // whole file again: a reference the moved name would hide, for one. When only the pin is what
  // the text cannot patch, the move alone is written and the layout places it.
  if (!prepared->second.minimal && pinned) prepared = prepare(**op);
  if (!prepared) return prepared.error();
  if (!prepared->second.minimal)
    return Error{"\"" + id + "\" cannot move there in the text as it is written: move it in the text"};
  // The last layouts follow the new ids, so the view starts from where everything was.
  follow_in_layouts(id, to, move.relationships, move.groups);
  auto& [written, text] = *prepared;
  auto update = adopt(written, std::move(text));
  return std::optional<Reparented>{Reparented{std::move(to), std::move(update)}};
}

Result<std::optional<ElementRename>> Session::rename_element(const ElementId& id, std::string_view to) {
  auto renamed = editor::rename_element(source_, parsed_, id, to);
  if (!renamed) return renamed.error();
  if (!*renamed) return std::optional<ElementRename>{};
  // Last layouts follow the new ids, so the next layout starts from where everything was.
  const op::ChangeElementId& change = (*renamed)->operation;
  follow_in_layouts(id, change.to, change.relationships, change.groups);
  (*renamed)->update = adopt(change, std::move((*renamed)->update));
  return renamed;
}

Result<std::optional<dsl::SourceUpdate>> Session::update_relationship(const Relationship& relationship,
                                                                      const std::optional<std::string>& name,
                                                                      RelationshipId* renamed) {
  auto op = update_relationship_operation(model_, relationship, name, renamed);
  if (!op) return op.error();
  if (!*op) return std::optional<dsl::SourceUpdate>{};
  auto update = apply(**op);
  if (!update) return update.error();
  if (renamed) *renamed = follow_line_renames(std::move(*renamed), update->renamed_lines);
  return std::optional<dsl::SourceUpdate>{std::move(*update)};
}

}  // namespace dd::editor
