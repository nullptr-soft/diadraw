// Port of packages/layout/src/sequence.ts.

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>

#include "diadraw/base/text.hpp"
#include "diadraw/layout/layout.hpp"

namespace dd {

namespace {

constexpr double kGap = 60;
constexpr double kChar = 7;  // approximate width of a label character at 12 px
constexpr double kActivation = 10;
/// How far a lost message runs before its dot, and a found one from its dot.
constexpr double kStray = 70;
constexpr double kInf = std::numeric_limits<double>::infinity();

std::vector<std::string> split_lines(const std::string& s) {
  std::vector<std::string> out;
  std::size_t start = 0;
  while (true) {
    auto nl = s.find('\n', start);
    out.push_back(s.substr(start, nl == std::string::npos ? std::string::npos : nl - start));
    if (nl == std::string::npos) break;
    start = nl + 1;
  }
  return out;
}

Size text_size(const std::string& text, double min_width = 40) {
  auto lines = split_lines(text);
  double longest = -kInf;
  for (const auto& l : lines) longest = std::max(longest, static_cast<double>(utf16_length(l)));
  return {std::max(min_width, longest * kChar + 16), static_cast<double>(lines.size()) * 16 + 12};
}

/// Participants of a sequence view: listed `include` order first, then any others it uses.
std::vector<ElementId> participant_order(const ResolvedView& view) {
  std::vector<ElementId> order;
  auto visible = [&](const std::string& id) {
    return std::any_of(view.elements.begin(), view.elements.end(), [&](const Element& e) { return e.id == id; });
  };
  auto add = [&](const std::string& id) {
    if (visible(id) && std::find(order.begin(), order.end(), id) == order.end()) order.push_back(id);
  };
  for (const auto& s : view.view.include)
    if (!is_wildcard_selector(s) && visible(s)) order.push_back(s);
  std::function<void(const std::vector<SequenceItem>&)> walk = [&](const std::vector<SequenceItem>& items) {
    for (const auto& i : items) {
      if (const auto* m = std::get_if<SequenceMessage>(&i)) {
        add(m->from);
        add(m->to);
      } else if (const auto* f = std::get_if<SequenceFrame>(&i)) {
        for (const auto& s : f->sections) walk(s.items);
      } else if (const auto* c = std::get_if<SequenceCoregion>(&i)) {
        add(c->element);
        walk(c->items);
      }
    }
  };
  if (view.sequence) walk(*view.sequence);
  for (const auto& e : view.elements) add(e.id);
  return order;
}

/// A JavaScript Set of ids: insertion order, no duplicates.
struct IdSet {
  std::vector<ElementId> items;
  void add(const ElementId& id) {
    if (std::find(items.begin(), items.end(), id) == items.end()) items.push_back(id);
  }
};

}  // namespace

Geometry sequence_layout(const ResolvedView& view, const Measure& measure) {
  auto order = participant_order(view);
  std::map<std::string, std::size_t, std::less<>> index;
  for (std::size_t i = 0; i < order.size(); ++i) index.emplace(order[i], i);
  auto element_of = [&](const std::string& id) -> const Element& {
    return *std::find_if(view.elements.begin(), view.elements.end(), [&](const Element& e) { return e.id == id; });
  };
  std::vector<Size> heads;
  for (const auto& id : order) heads.push_back(measure.node(element_of(id)));
  double head_height = 40;
  for (const auto& h : heads) head_height = std::max(head_height, h.height);

  // Column centres: wide enough for the heads, then for labels of messages between columns.
  std::vector<double> xs;
  for (std::size_t i = 0; i < heads.size(); ++i)
    xs.push_back(i == 0 ? heads[i].width / 2 : xs[i - 1] + heads[i - 1].width / 2 + kGap + heads[i].width / 2);
  std::function<void(const std::vector<SequenceItem>&)> widen = [&](const std::vector<SequenceItem>& items) {
    for (const auto& item : items) {
      if (const auto* m = std::get_if<SequenceMessage>(&item); m && m->label && !m->label->empty()) {
        auto ai = index.find(m->from);
        auto bi = index.find(m->to);
        if (ai == index.end() || bi == index.end()) continue;
        std::size_t a = ai->second, b = bi->second;
        double need = text_size(*m->label).width + 24;
        if (a == b) {
          if (a + 1 < xs.size() && xs[a + 1] - xs[a] < need + 40) {
            double d = need + 40 - (xs[a + 1] - xs[a]);
            for (std::size_t k = a + 1; k < xs.size(); ++k) xs[k] += d;
          }
          continue;
        }
        std::size_t lo = std::min(a, b), hi = std::max(a, b);
        double have = xs[hi] - xs[lo];
        if (have < need)
          for (std::size_t k = hi; k < xs.size(); ++k) xs[k] += need - have;
      } else if (const auto* f = std::get_if<SequenceFrame>(&item)) {
        for (const auto& s : f->sections) widen(s.items);
      } else if (const auto* c = std::get_if<SequenceCoregion>(&item)) {
        widen(c->items);
      }
    }
  };
  if (view.sequence) widen(*view.sequence);

  Geometry g;
  for (std::size_t i = 0; i < order.size(); ++i) {
    const Size& h = heads[i];
    g.nodes.set(order[i], Box{xs[i] - h.width / 2, head_height - h.height, h.width, h.height});
  }

  SequenceGeometry seq;
  std::vector<std::pair<ElementId, std::vector<double>>> open;
  auto stack_of = [&](const std::string& id) -> std::vector<double>* {
    for (auto& [k, v] : open)
      if (k == id) return &v;
    return nullptr;
  };
  auto depth = [&](const std::string& id) {
    auto* s = stack_of(id);
    return s ? static_cast<double>(s->size()) : 0.0;
  };
  auto x_of = [&](const std::string& id) { return xs[index.at(id)]; };
  double left = 0;
  for (const auto& b : g.nodes) left = std::min(left, b.x);
  left -= 20;
  double right = 0;
  for (const auto& b : g.nodes) right = std::max(right, b.x + b.width);
  right += 20;
  int number = 0;
  double y = head_height + 30;
  // Where each created participant's head is (its middle) and each destroyed one's lifeline ends.
  std::map<ElementId, double, std::less<>> created, destroyed;
  // Each named message's points, and the constraints that name messages, placed after them.
  std::map<std::string, std::size_t, std::less<>> named;  // name → index in seq.messages
  std::vector<const SequenceTime*> times;
  std::vector<const SequenceDuration*> durations;
  std::vector<const SequenceOrder*> orders;
  const bool autonumber = view.view.autonumber.value_or(false);

  std::function<IdSet(const std::vector<SequenceItem>&, int)> run = [&](const std::vector<SequenceItem>& items,
                                                                        int nesting) {
    IdSet involved;
    for (const auto& item : items) {
      if (const auto* m = std::get_if<SequenceMessage>(&item)) {
        const bool from_line = m->from_end == MessageEnd::Lifeline;
        const bool to_line = m->to_end == MessageEnd::Lifeline;
        if ((from_line && !index.count(m->from)) || (to_line && !index.count(m->to)) || (!from_line && !to_line))
          continue;
        if (from_line) involved.add(m->from);
        if (to_line) involved.add(m->to);
        std::optional<std::string> text = m->label;
        if (autonumber) text = std::string(trim(std::to_string(++number) + " " + m->label.value_or("")));
        bool has_text = text && !text->empty();
        std::optional<Size> size;
        if (has_text) size = text_size(*text);
        y += size ? size->height - 6 : 12;
        const bool self = from_line && to_line && m->from == m->to;
        // A participant a message creates has its head here, not at the top.
        const bool creates = m->create && to_line && !self && !created.count(m->to);
        double head = 0;
        if (creates) {
          head = heads[index.at(m->to)].height;
          y += head / 2;
          created.emplace(m->to, y);
        }
        // An end off the lifelines: a gate on the diagram's edge, or the dot of a lost or found
        // message beside the lifeline it leaves or reaches.
        double x1 = from_line ? x_of(m->from) : 0;
        double x2 = to_line ? x_of(m->to) : 0;
        if (!from_line) x1 = m->from_end == MessageEnd::Gate ? left : x2 - kStray;
        if (!to_line) x2 = m->to_end == MessageEnd::Gate ? right : x1 + kStray;
        std::vector<Point> points;
        if (self) {
          double x = x1 + (depth(m->from) * kActivation) / 2;
          points = {{x, y}, {x + 40, y}, {x + 40, y + 18}, {x, y + 18}};
        } else {
          double dir = x2 > x1 ? 1 : x2 < x1 ? -1 : 0;
          const double from_x = from_line ? x1 + (dir * depth(m->from) * kActivation) / 2 : x1;
          double to_x = to_line ? x2 - (dir * depth(m->to) * kActivation) / 2 : x2;
          if (creates) to_x = x2 - dir * heads[index.at(m->to)].width / 2;
          points = {{from_x, y}, {to_x, y}};
        }
        double label_x = self ? x1 + 46 : std::min(x1, x2) + 8;
        SequenceMessageGeometry mg{.from = m->from, .to = m->to, .style = m->style, .points = std::move(points)};
        mg.from_end = m->from_end;
        mg.to_end = m->to_end;
        mg.create = creates;
        if (has_text) mg.text = text;
        if (size) mg.label = Box{label_x, y - size->height + 2, size->width, size->height - 6};
        if (m->name) named.emplace(*m->name, seq.messages.size());
        seq.messages.push_back(std::move(mg));
        y += self ? 30 : 14;
        y += head / 2;
      } else if (const auto* gone = std::get_if<SequenceDestroy>(&item)) {
        if (!index.count(gone->element) || destroyed.count(gone->element)) continue;
        involved.add(gone->element);
        y += 10;
        destroyed.emplace(gone->element, y);
        seq.destroys.push_back({x_of(gone->element), y});
        y += 16;
      } else if (const auto* co = std::get_if<SequenceCoregion>(&item)) {
        if (!index.count(co->element)) continue;
        involved.add(co->element);
        y += 4;
        const double top = y;
        for (const auto& id : run(co->items, nesting).items) involved.add(id);
        y += 4;
        seq.coregions.push_back({x_of(co->element), top, y});
        y += 6;
      } else if (const auto* c = std::get_if<SequenceContinuation>(&item)) {
        std::vector<ElementId> ids;
        for (const auto& id : c->over)
          if (index.count(id)) ids.push_back(id);
        if (ids.empty()) continue;
        double lo = kInf, hi = -kInf;
        for (const auto& id : ids) {
          involved.add(id);
          lo = std::min(lo, x_of(id));
          hi = std::max(hi, x_of(id));
        }
        const double width = std::max(hi - lo + 60, text_size(c->label).width + 20);
        y += 6;
        seq.continuations.push_back({Box{(lo + hi) / 2 - width / 2, y, width, 30}, c->label});
        y += 40;
      } else if (const auto* inv = std::get_if<SequenceInvariant>(&item)) {
        if (!index.count(inv->element)) continue;
        involved.add(inv->element);
        const Size size = text_size(inv->text, 60);
        y += 6;
        seq.invariants.push_back({Box{x_of(inv->element) - size.width / 2, y, size.width, size.height}, inv->text});
        y += size.height + 10;
      } else if (const auto* time = std::get_if<SequenceTime>(&item)) {
        times.push_back(time);  // placed by the message it names, once every message is placed
      } else if (const auto* duration = std::get_if<SequenceDuration>(&item)) {
        durations.push_back(duration);
      } else if (const auto* ordering = std::get_if<SequenceOrder>(&item)) {
        orders.push_back(ordering);
      } else if (const auto* a = std::get_if<SequenceActivation>(&item)) {
        if (a->activate) {
          if (!index.count(a->element)) continue;
          involved.add(a->element);
          if (auto* s = stack_of(a->element))
            s->push_back(y - 6);
          else
            open.push_back({a->element, {y - 6}});
        } else {
          auto* stack = stack_of(a->element);
          if (!stack || stack->empty()) continue;
          double start = stack->back();
          stack->pop_back();
          double d = static_cast<double>(stack->size());
          seq.activations.push_back({a->element, Box{x_of(a->element) - kActivation / 2 + (d * kActivation) / 2, start,
                                                     kActivation, std::max(10.0, y - start)}});
          y += 4;
        }
      } else if (const auto* n = std::get_if<SequenceNote>(&item)) {
        std::vector<ElementId> ids;
        for (const auto& id : n->over)
          if (index.count(id)) ids.push_back(id);
        if (ids.empty()) continue;
        for (const auto& id : ids) involved.add(id);
        Size size = text_size(n->text, 60);
        double x;
        double width = size.width;
        if (n->position == NotePosition::Left) {
          x = x_of(ids[0]) - 12 - width;
        } else if (n->position == NotePosition::Right) {
          x = x_of(ids[0]) + 12;
        } else {
          double lo = kInf, hi = -kInf;
          for (const auto& id : ids) {
            lo = std::min(lo, x_of(id));
            hi = std::max(hi, x_of(id));
          }
          width = std::max(width, hi - lo + 40);
          x = (lo + hi) / 2 - width / 2;
        }
        y += 6;
        seq.notes.push_back({Box{x, y, width, size.height}, n->text});
        y += size.height + 10;
      } else if (const auto* dv = std::get_if<SequenceDivider>(&item)) {
        y += 16;
        seq.dividers.push_back({y, dv->label});
        y += 20;
      } else if (const auto* dl = std::get_if<SequenceDelay>(&item)) {
        seq.delays.push_back({y, 30, dl->label});
        y += 34;
      } else if (const auto* r = std::get_if<SequenceRef>(&item)) {
        std::vector<ElementId> ids;
        for (const auto& id : r->over)
          if (index.count(id)) ids.push_back(id);
        if (ids.empty()) continue;
        for (const auto& id : ids) involved.add(id);
        double lo = kInf, hi = -kInf;
        for (const auto& id : ids) {
          lo = std::min(lo, x_of(id));
          hi = std::max(hi, x_of(id));
        }
        lo -= 30;
        hi += 30;
        y += 6;
        seq.refs.push_back({Box{lo, y, std::max(hi - lo, 100.0), 40}, r->label});
        y += 50;
      } else if (const auto* f = std::get_if<SequenceFrame>(&item)) {
        double top = y;
        y += 28;
        std::vector<LabelledY> separators;
        IdSet inner;
        for (std::size_t i = 0; i < f->sections.size(); ++i) {
          if (i > 0) {
            y += 6;
            separators.push_back({y, f->sections[i].label});
            y += 20;
          }
          for (const auto& id : run(f->sections[i].items, nesting + 1).items) inner.add(id);
        }
        y += 10;
        for (const auto& id : inner.items) involved.add(id);
        double pad = 24 + (3 - std::min(nesting, 3)) * 6;
        double lo, hi;
        if (inner.items.empty()) {
          lo = left + 10;
          hi = right - 10;
        } else {
          lo = kInf;
          hi = -kInf;
          for (const auto& id : inner.items) {
            lo = std::min(lo, x_of(id));
            hi = std::max(hi, x_of(id));
          }
          lo = lo - pad - 20;
          hi = hi + pad + 20;
        }
        FrameGeometry fg{f->frame, Box{lo, top, std::max(hi - lo, 120.0), y - top}, std::nullopt, std::move(separators)};
        if (!f->sections.empty()) fg.label = f->sections[0].label;
        seq.frames.push_back(std::move(fg));
        y += 8;
      }
    }
    return involved;
  };
  if (view.sequence) run(*view.sequence, 0);

  // Close activations that were never deactivated.
  for (const auto& [element, stack] : open) {
    for (std::size_t d = 0; d < stack.size(); ++d) {
      double start = stack[d];
      seq.activations.push_back({element, Box{x_of(element) - kActivation / 2 + (static_cast<double>(d) * kActivation) / 2,
                                              start, kActivation, std::max(10.0, y - start)}});
    }
  }
  // Time constraints beside the start of their message, duration constraints as a bracket left
  // of both, general orderings from the end of one to the start of the other.
  auto points_of = [&](std::size_t i) -> const std::vector<Point>& { return seq.messages[i].points; };
  for (const SequenceTime* t : times) {
    auto it = named.find(t->message);
    if (it == named.end()) continue;
    const Point p = points_of(it->second).front();
    const Size size = text_size(t->text);
    seq.times.push_back({{{p.x - 4, p.y}, {p.x - 14, p.y}}, Box{p.x - 16 - size.width, p.y - size.height / 2, size.width, size.height}, t->text});
  }
  for (const SequenceDuration* d : durations) {
    auto a = named.find(d->from);
    auto b = named.find(d->to);
    if (a == named.end() || b == named.end()) continue;
    const Point p = points_of(a->second).front(), q = points_of(b->second).front();
    const double x = std::min({p.x, q.x, points_of(a->second).back().x, points_of(b->second).back().x}) - 24;
    const Size size = text_size(d->text);
    seq.durations.push_back({{{x + 8, p.y}, {x, p.y}, {x, q.y}, {x + 8, q.y}},
                             Box{x - 4 - size.width, (p.y + q.y) / 2 - size.height / 2, size.width, size.height}, d->text});
  }
  for (const SequenceOrder* o : orders) {
    auto a = named.find(o->before);
    auto b = named.find(o->after);
    if (a == named.end() || b == named.end()) continue;
    seq.orderings.push_back({points_of(a->second).back(), points_of(b->second).front()});
  }

  double bottom = y + 20;
  for (const auto& id : order) {
    double top = head_height;
    if (auto c = created.find(id); c != created.end()) {
      // A created participant's head moves down to its create message.
      const Size& h = heads[index.at(id)];
      g.nodes.set(id, Box{x_of(id) - h.width / 2, c->second - h.height / 2, h.width, h.height});
      top = c->second + h.height / 2;
    }
    auto d = destroyed.find(id);
    seq.lifelines.set(id, Lifeline{x_of(id), top, d == destroyed.end() ? bottom : d->second});
  }

  std::vector<Box> all;
  for (const auto& b : g.nodes) all.push_back(b);
  for (const auto& f : seq.frames) all.push_back(f.box);
  for (const auto& n : seq.notes) all.push_back(n.first);
  for (const auto& r : seq.refs) all.push_back(r.first);
  for (const auto& c : seq.continuations) all.push_back(c.first);
  for (const auto& i : seq.invariants) all.push_back(i.first);
  for (const auto& t : seq.times) all.push_back(t.label);
  for (const auto& d : seq.durations) all.push_back(d.label);
  for (const auto& m : seq.messages)
    if (m.label) all.push_back(*m.label);
  double width = right;
  for (const auto& b : all) width = std::max(width, b.x + b.width);
  double min_left = left;
  for (const auto& b : all) min_left = std::min(min_left, b.x);
  g.width = width;
  g.height = bottom;
  seq.left = min_left;
  seq.right = width;
  g.sequence = std::move(seq);
  return g;
}

}  // namespace dd
