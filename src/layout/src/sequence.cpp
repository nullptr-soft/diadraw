// Port of packages/layout/src/sequence.ts.

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <unordered_map>

#include "diadraw/base/text.hpp"
#include "diadraw/base/text_metrics.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/render/svg.hpp"

#include "constants.hpp"

namespace dd {

namespace {

    constexpr double kParticipantGap = 60;
    /// The size labels are measured at (Inter, base/text_metrics.hpp): at least the theme's small
    /// size they are drawn in; a continuation is drawn at the theme's size and passes it.
    constexpr double kLabelSize = 12;
    constexpr double kActivation = 10;
    constexpr double kShortestBar = 20;
    /// The width of a frame's tag a canvas picks the frame by.
    constexpr double kFrameTag = 60;
    /// How far a lost message runs before its dot, and a found one from its dot.
    constexpr double kStray = 70;

    /// The room a text takes: its longest line at `font_size` and 16 px of margin, but at least
    /// `min_width`, by 16 px a line and 12 px of margin.
    Size text_size(const std::string& text, double min_width = 40, double font_size = kLabelSize)
    {
        auto lines = split_lines(text);
        double longest = -kInf;
        for (const auto& l : lines) {
            longest = std::max(longest, text_ems(l, Face::Inter) * font_size);
        }
        return { std::max(min_width, std::ceil(longest) + 16),
            static_cast<double>(lines.size()) * 16 + 12 };
    }

    /// The lifelines of a sequence view, left to right: in the order the steps first name them,
    /// then any other element the view draws. Where an `order` hint puts a lifeline before another,
    /// it is pulled forward to just before the first lifeline that must follow it; the others keep
    /// their order among themselves. As in a layered view, a hint orders each two lifelines next to
    /// each other in it, so one it names that the view does not draw breaks its chain. Where hints
    /// contradict each other, every lifeline is still drawn once and some hint is not followed
    /// (sequence_layout reports it).
    std::vector<ElementId> participant_order(const ResolvedView& view)
    {
        std::vector<std::string_view> drawn;
        drawn.reserve(view.elements.size());
        for (const auto& e : view.elements) {
            drawn.push_back(e.id);
        }
        std::vector<ElementId> order;
        if (view.sequence) {
            order = unhinted_lifelines(*view.sequence, drawn);
        } else {
            order = unhinted_lifelines({ }, drawn);
        }

        const bool hinted = std::any_of(view.view.hints.begin(), view.view.hints.end(),
            [](const LayoutHint& h) { return std::holds_alternative<OrderHint>(h); });
        if (!hinted) {
            return order;
        }
        // Keyed by the ids in `order`, which is not changed while it is used.
        std::unordered_map<std::string_view, std::size_t> at;
        at.reserve(order.size());
        for (std::size_t i = 0; i < order.size(); ++i) {
            at.emplace(order[i], i);
        }
        // Each hint asks for each of its lifelines before the next: what must come before each one.
        const std::size_t n = order.size();
        std::vector<std::vector<std::size_t>> before(n);
        bool any = false;
        for (const auto& hint : view.view.hints) {
            const auto* o = std::get_if<OrderHint>(&hint);
            if (!o) {
                continue;
            }
            std::optional<std::size_t> last;
            for (const auto& id : o->elements) {
                auto it = at.find(id);
                if (it == at.end()) { // not drawn: no pair with it
                    last.reset();
                    continue;
                }
                if (last && *last != it->second) {
                    before[it->second].push_back(*last);
                    any = true;
                }
                last = it->second;
            }
        }
        if (!any) {
            return order;
        }
        // In the unhinted order, each lifeline goes once all it must follow have gone, those pulled
        // forward in their own unhinted order. A lifeline still being placed breaks a cycle.
        for (auto& b : before) {
            std::sort(b.begin(), b.end());
        }
        enum class State : unsigned char { Waiting, Placing, Placed };
        std::vector<State> state(n, State::Waiting);
        std::vector<std::size_t> placed;
        placed.reserve(n);
        auto place = [&](const auto& self, std::size_t i) -> void {
            if (state[i] != State::Waiting) {
                return;
            }
            state[i] = State::Placing;
            for (std::size_t p : before[i]) {
                self(self, p);
            }
            state[i] = State::Placed;
            placed.push_back(i);
        };
        for (std::size_t i = 0; i < n; ++i) {
            place(place, i);
        }
        std::vector<ElementId> out;
        out.reserve(n);
        for (std::size_t i : placed) {
            out.push_back(std::move(order[i]));
        }
        return out;
    }

    /// A JavaScript Set of ids: insertion order, no duplicates.
    struct OrderedIdSet {
        std::vector<ElementId> items;
        /// Adds `id`, unless it is there already.
        void add(const ElementId& id)
        {
            if (std::find(items.begin(), items.end(), id) == items.end()) {
                items.push_back(id);
            }
        }
    };

    /// The depth of the steps a section or closing brace passes, moving down or up: those of its
    /// own frame's sections, or below a closing brace, those of the block around it.
    int content_depth(const StepLine& moved, bool down)
    {
        return moved.depth + (moved.kind == StepLine::Kind::Close && down ? 0 : 1);
    }

    /// Passes the lines a section or closing brace moves past, one at a time, away from it. Blocks
    /// nested in the steps it passes are passed whole: `nested` counts those entered and not left.
    struct Passing {
        int content;
        bool down;
        int nested = 0;
        /// Whether it can pass `l` (a line of its own frame, or the end of the block around it,
        /// stops it).
        bool pass(const StepLine& l)
        {
            if (l.depth < content) {
                return false;
            }
            if (l.depth == content && l.kind == StepLine::Kind::Open) {
                nested += down ? 1 : -1;
            }
            if (l.depth == content && l.kind == StepLine::Kind::Close) {
                nested += down ? -1 : 1;
            }
            return nested >= 0;
        }
        /// Whether the lines passed so far leave it outside any nested block.
        [[nodiscard]] bool outside() const { return nested == 0; }
    };

    /// The last line of a step, or of a frame or coregion with all its lines; nullopt when `lines`
    /// does not close it.
    std::optional<std::size_t> block_end(const std::vector<StepLine>& lines, std::size_t line)
    {
        const StepLine& moved = lines[line];
        const std::size_t end = moved.kind == StepLine::Kind::Open ? moved.end : line;
        if (end < line || end >= lines.size()) {
            return std::nullopt;
        }
        return end;
    }

    /// Whether moving the line moves a whole step, frame or coregion, rather than a section or a
    /// closing brace.
    bool moves_whole(const StepLine& l)
    {
        return l.kind == StepLine::Kind::Step || l.kind == StepLine::Kind::Open;
    }

} // namespace

bool can_move_step_line(const std::vector<StepLine>& lines, std::size_t line, std::size_t gap)
{
    const std::size_t n = lines.size();
    if (line >= n || gap > n) {
        return false;
    }
    const StepLine& moved = lines[line];
    if (moves_whole(moved)) {
        const auto end = block_end(lines, line);
        return end && (gap < line || gap > *end + 1);
    }
    if (gap == line || gap == line + 1) {
        return false;
    }
    const bool down = gap > line;
    Passing passing { content_depth(moved, down), down };
    if (down) {
        for (std::size_t i = line + 1; i < gap; ++i) {
            if (!passing.pass(lines[i])) {
                return false;
            }
        }
    } else {
        for (std::size_t i = line; i-- > gap;) {
            if (!passing.pass(lines[i])) {
                return false;
            }
        }
    }
    return passing.outside();
}

std::vector<bool> movable_step_gaps(const std::vector<StepLine>& lines, std::size_t line)
{
    const std::size_t n = lines.size();
    std::vector<bool> ok(n + 1, false);
    if (line >= n) {
        return ok;
    }
    const StepLine& moved = lines[line];
    if (moves_whole(moved)) {
        if (const auto end = block_end(lines, line)) {
            for (std::size_t g = 0; g <= n; ++g) {
                ok[g] = g < line || g > *end + 1;
            }
        }
        return ok;
    }
    // Gap g below it takes passing lines line+1 .. g-1, and gap g above it lines g .. line-1; the
    // first line it cannot pass closes every gap beyond.
    Passing below { content_depth(moved, true), true };
    for (std::size_t i = line + 1; i < n && below.pass(lines[i]); ++i) {
        ok[i + 1] = below.outside();
    }
    Passing above { content_depth(moved, false), false };
    for (std::size_t i = line; i-- > 0 && above.pass(lines[i]);) {
        ok[i] = above.outside();
    }
    return ok;
}

Geometry sequence_layout(const ResolvedView& view, const Measure& measure)
{
    auto order = participant_order(view);
    std::map<std::string, std::size_t, std::less<>> index;
    for (std::size_t i = 0; i < order.size(); ++i) {
        index.emplace(order[i], i);
    }
    // An `order` that names an element with no lifeline, or that contradicts another, is not
    // followed in full: it is reported, as other layouts report a hint they cannot follow.
    std::vector<LayoutHint> unfollowed;
    for (const auto& hint : view.view.hints) {
        const auto* o = std::get_if<OrderHint>(&hint);
        if (!o) {
            continue;
        }
        for (std::size_t k = 0; k < o->elements.size(); ++k) {
            auto b = index.find(o->elements[k]);
            auto a = k ? index.find(o->elements[k - 1]) : b;
            if (b == index.end() || a == index.end() || a->second > b->second) {
                unfollowed.push_back(hint);
                break;
            }
        }
    }
    auto element_of = [&](const std::string& id) -> const Element& {
        return *std::find_if(view.elements.begin(), view.elements.end(),
            [&](const Element& e) { return e.id == id; });
    };
    std::vector<Size> heads;
    for (const auto& id : order) {
        heads.push_back(measure.node(element_of(id)));
    }
    double head_height = 40;
    for (const auto& h : heads) {
        head_height = std::max(head_height, h.height);
    }

    // Column centres: wide enough for the heads, then for labels of messages between columns.
    std::vector<double> xs;
    for (std::size_t i = 0; i < heads.size(); ++i) {
        xs.push_back(i == 0
                ? heads[i].width / 2
                : xs[i - 1] + heads[i - 1].width / 2 + kParticipantGap + heads[i].width / 2);
    }
    std::function<void(const std::vector<SequenceItem>&)> widen
        = [&](const std::vector<SequenceItem>& items) {
              for (const auto& item : items) {
                  if (const auto* m = std::get_if<SequenceMessage>(&item);
                      m && m->label && !m->label->empty()) {
                      auto ai = index.find(m->from);
                      auto bi = index.find(m->to);
                      if (ai == index.end() || bi == index.end()) {
                          continue;
                      }
                      std::size_t a = ai->second, b = bi->second;
                      double need = text_size(*m->label).width + 24;
                      if (a == b) {
                          if (a + 1 < xs.size() && xs[a + 1] - xs[a] < need + 40) {
                              double d = need + 40 - (xs[a + 1] - xs[a]);
                              for (std::size_t k = a + 1; k < xs.size(); ++k) {
                                  xs[k] += d;
                              }
                          }
                          continue;
                      }
                      std::size_t lo = std::min(a, b), hi = std::max(a, b);
                      double have = xs[hi] - xs[lo];
                      if (have < need) {
                          for (std::size_t k = hi; k < xs.size(); ++k) {
                              xs[k] += need - have;
                          }
                      }
                  } else if (const auto* f = std::get_if<SequenceFrame>(&item)) {
                      for (const auto& s : f->sections) {
                          widen(s.items);
                      }
                  } else if (const auto* c = std::get_if<SequenceCoregion>(&item)) {
                      widen(c->items);
                  }
              }
          };
    if (view.sequence) {
        widen(*view.sequence);
    }

    Geometry g;
    for (std::size_t i = 0; i < order.size(); ++i) {
        const Size& h = heads[i];
        g.nodes.set(
            order[i], Box { xs[i] - h.width / 2, head_height - h.height, h.width, h.height });
    }

    SequenceGeometry seq;
    // Each open activation's top and the line of its `activate`, by participant.
    std::vector<std::pair<ElementId, std::vector<std::pair<double, std::size_t>>>> open;
    auto stack_of = [&](const std::string& id) -> std::vector<std::pair<double, std::size_t>>* {
        for (auto& [k, v] : open) {
            if (k == id) {
                return &v;
            }
        }
        return nullptr;
    };
    auto depth = [&](const std::string& id) {
        auto* s = stack_of(id);
        return s ? static_cast<double>(s->size()) : 0.0;
    };
    auto x_of = [&](const std::string& id) { return xs[index.at(id)]; };
    // Where a message meets a lifeline `bars` activations deep, coming from its left or right: the
    // outer edge of the bars, each half a bar further right than the one it is in.
    auto edge_of = [&](const std::string& id, double bars, bool on_left) {
        return x_of(id) + (bars == 0 ? 0 : on_left ? -kActivation / 2 : bars * kActivation / 2);
    };
    // The message just placed, while only activations follow it: an `activate` of the participant
    // it reaches starts that bar at its end, and a `deactivate` of the one it leaves ends that bar
    // at its start. One bar each.
    struct Latest {
        std::size_t message;
        bool starts, ends;
    };
    std::optional<Latest> latest;
    double left = 0;
    for (const auto& b : g.nodes) {
        left = std::min(left, b.x);
    }
    left -= 20;
    double right = 0;
    for (const auto& b : g.nodes) {
        right = std::max(right, b.x + b.width);
    }
    right += 20;
    int number = 0;
    double y = head_height + 30;
    // Where each created participant's head is (its middle) and each destroyed one's lifeline ends.
    std::map<ElementId, double, std::less<>> created, destroyed;
    // Each named message's points, and the constraints that name messages, placed after them.
    std::map<std::string, std::size_t, std::less<>> named; // name → index in seq.messages
    std::vector<const SequenceTime*> times;
    std::vector<const SequenceDuration*> durations;
    std::vector<const SequenceOrder*> orders;
    const bool autonumber = view.view.autonumber.value_or(false);
    // The scenario's lines as print writes them, where each one starts, and how deep the steps are.
    int depth_now = 0;
    std::size_t rows = 0;
    auto add_line = [&](StepLine::Kind kind, std::size_t row) {
        const std::size_t at = seq.lines.size();
        seq.lines.push_back({ kind, depth_now, row, at });
        seq.gaps.push_back(y);
        return at;
    };
    auto add_row = [&](StepLine::Kind kind) { return add_line(kind, rows++); };
    auto hit
        = [&](const Box& box, std::size_t line, std::optional<std::size_t> message = std::nullopt) {
              seq.hits.push_back({ box, line, message });
          };
    // The lines of steps that are not drawn (a participant the view leaves out), so the lines after
    // them keep their numbers.
    std::function<void(std::span<const SequenceItem>)> skip
        = [&](std::span<const SequenceItem> items) {
              for (const auto& item : items) {
                  const auto* f = std::get_if<SequenceFrame>(&item);
                  const auto* co = std::get_if<SequenceCoregion>(&item);
                  if (!f && !co) {
                      add_row(StepLine::Kind::Step);
                      continue;
                  }
                  const std::size_t head = add_row(StepLine::Kind::Open);
                  ++depth_now;
                  if (co) {
                      skip(co->items);
                  }
                  for (std::size_t i = 0; f && i < f->sections.size(); ++i) {
                      if (i > 0) {
                          --depth_now;
                          add_row(StepLine::Kind::Section);
                          ++depth_now;
                      }
                      skip(f->sections[i].items);
                  }
                  --depth_now;
                  seq.lines[head].end = add_line(StepLine::Kind::Close, seq.lines[head].row);
              }
          };

    // A step that holds no others. A function of its own, called through a pointer: `run` calls
    // itself once per nested frame, so it keeps only what it needs across that call.
    const std::function<void(const SequenceItem&, std::size_t, OrderedIdSet&)> step =
        [&](const SequenceItem& item, std::size_t line, OrderedIdSet& involved) {
            // Constraints are drawn beside their messages, and take no room here.
            if (!std::holds_alternative<SequenceActivation>(item)
                && !std::holds_alternative<SequenceTime>(item)
                && !std::holds_alternative<SequenceDuration>(item)
                && !std::holds_alternative<SequenceOrder>(item)) {
                latest.reset();
            }
            if (const auto* m = std::get_if<SequenceMessage>(&item)) {
                const bool from_line = m->from_end == MessageEnd::Lifeline;
                const bool to_line = m->to_end == MessageEnd::Lifeline;
                if ((from_line && !index.count(m->from)) || (to_line && !index.count(m->to))
                    || (!from_line && !to_line)) {
                    return;
                }
                if (from_line) {
                    involved.add(m->from);
                }
                if (to_line) {
                    involved.add(m->to);
                }
                std::optional<std::string> text = m->label;
                if (autonumber) {
                    text
                        = std::string(trim(std::to_string(++number) + " " + m->label.value_or("")));
                }
                bool has_text = text && !text->empty();
                std::optional<Size> size;
                if (has_text) {
                    size = text_size(*text);
                }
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
                // An end off the lifelines: a gate on the diagram's edge, or the dot of a lost
                // or found message beside the lifeline it leaves or reaches.
                double x1 = from_line ? x_of(m->from) : 0;
                double x2 = to_line ? x_of(m->to) : 0;
                if (!from_line) {
                    x1 = m->from_end == MessageEnd::Gate ? left : x2 - kStray;
                }
                if (!to_line) {
                    x2 = m->to_end == MessageEnd::Gate ? right : x1 + kStray;
                }
                std::vector<Point> points;
                if (self) {
                    double x = edge_of(m->from, depth(m->from), false);
                    points = { { x, y }, { x + 40, y }, { x + 40, y + 18 }, { x, y + 18 } };
                } else {
                    double dir = x2 > x1 ? 1 : x2 < x1 ? -1 : 0;
                    const double from_x
                        = from_line ? edge_of(m->from, depth(m->from), dir < 0) : x1;
                    double to_x = to_line ? edge_of(m->to, depth(m->to), dir > 0) : x2;
                    if (creates) {
                        to_x = x2 - dir * heads[index.at(m->to)].width / 2;
                    }
                    points = { { from_x, y }, { to_x, y } };
                }
                double label_x = self ? x1 + 46 : std::min(x1, x2) + 8;
                SequenceMessageGeometry mg {
                    .from = m->from, .to = m->to, .style = m->style, .points = std::move(points)
                };
                mg.from_end = m->from_end;
                mg.to_end = m->to_end;
                mg.create = creates;
                if (has_text) {
                    mg.text = text;
                }
                if (size) {
                    mg.label = Box { label_x, y - size->height + 2, size->width, size->height - 6 };
                }
                if (m->name) {
                    named.emplace(*m->name, seq.messages.size());
                }
                {
                    double lo_x = kInf, hi_x = -kInf, lo_y = kInf, hi_y = -kInf;
                    for (const auto& p : mg.points) {
                        lo_x = std::min(lo_x, p.x);
                        hi_x = std::max(hi_x, p.x);
                        lo_y = std::min(lo_y, p.y);
                        hi_y = std::max(hi_y, p.y);
                    }
                    Box area { lo_x, lo_y - 6, hi_x - lo_x, hi_y - lo_y + 12 };
                    if (mg.label) {
                        area = area.united(*mg.label);
                    }
                    hit(area, line, seq.messages.size());
                }
                latest = Latest { seq.messages.size(), to_line && !creates, from_line && !self };
                seq.messages.push_back(std::move(mg));
                y += self ? 30 : 14;
                y += head / 2;
            } else if (const auto* gone = std::get_if<SequenceDestroy>(&item)) {
                if (!index.count(gone->element) || destroyed.count(gone->element)) {
                    return;
                }
                involved.add(gone->element);
                y += 10;
                destroyed.emplace(gone->element, y);
                seq.destroys.push_back({ x_of(gone->element), y });
                hit({ x_of(gone->element) - 10, y - 10, 20, 20 }, line);
                y += 16;
            } else if (const auto* c = std::get_if<SequenceContinuation>(&item)) {
                std::vector<ElementId> ids;
                for (const auto& id : c->over) {
                    if (index.count(id)) {
                        ids.push_back(id);
                    }
                }
                if (ids.empty()) {
                    return;
                }
                double lo = kInf, hi = -kInf;
                for (const auto& id : ids) {
                    involved.add(id);
                    lo = std::min(lo, x_of(id));
                    hi = std::max(hi, x_of(id));
                }
                // Drawn at the theme's size, not the small one.
                static const double size = default_theme().font_size;
                const double width
                    = std::max(hi - lo + 60, text_size(c->label, 40, size).width + 20);
                y += 6;
                seq.continuations.push_back(
                    { Box { (lo + hi) / 2 - width / 2, y, width, 30 }, c->label });
                hit(seq.continuations.back().first, line);
                y += 40;
            } else if (const auto* inv = std::get_if<SequenceInvariant>(&item)) {
                if (!index.count(inv->element)) {
                    return;
                }
                involved.add(inv->element);
                const Size size = text_size(inv->text, 60);
                y += 6;
                seq.invariants.push_back(
                    { Box { x_of(inv->element) - size.width / 2, y, size.width, size.height },
                        inv->text });
                hit(seq.invariants.back().first, line);
                y += size.height + 10;
            } else if (const auto* time = std::get_if<SequenceTime>(&item)) {
                times.push_back(
                    time); // placed by the message it names, once every message is placed
            } else if (const auto* duration = std::get_if<SequenceDuration>(&item)) {
                durations.push_back(duration);
            } else if (const auto* ordering = std::get_if<SequenceOrder>(&item)) {
                orders.push_back(ordering);
            } else if (const auto* a = std::get_if<SequenceActivation>(&item)) {
                if (a->activate) {
                    if (!index.count(a->element)) {
                        return;
                    }
                    involved.add(a->element);
                    double top = y - 6;
                    if (latest && latest->starts
                        && seq.messages[latest->message].to == a->element) {
                        // The message ends on the bar it starts.
                        std::vector<Point>& points = seq.messages[latest->message].points;
                        const bool from_left = points.size() == 2 && points[0].x < points[1].x;
                        top = points.back().y;
                        points.back().x = edge_of(a->element, depth(a->element) + 1, from_left);
                        latest->starts = false;
                    }
                    if (auto* s = stack_of(a->element)) {
                        s->push_back({ top, line });
                    } else {
                        open.push_back({ a->element, { { top, line } } });
                    }
                } else {
                    auto* stack = stack_of(a->element);
                    if (!stack || stack->empty()) {
                        return;
                    }
                    const auto [start, opened] = stack->back();
                    stack->pop_back();
                    double d = static_cast<double>(stack->size());
                    double bottom = y;
                    if (latest && latest->ends
                        && seq.messages[latest->message].from == a->element
                        // Not a bar opened after the message left.
                        && seq.messages[latest->message].points.front().y >= start) {
                        bottom = seq.messages[latest->message].points.front().y;
                        latest->ends = false;
                    }
                    const Box bar { x_of(a->element) - kActivation / 2 + (d * kActivation) / 2,
                        start, kActivation, std::max(kShortestBar, bottom - start) };
                    y = std::max(y, bar.y + bar.height);
                    seq.activations.push_back({ a->element, bar });
                    // Its ends stand for the `activate` and `deactivate` that draw them.
                    hit({ bar.x - 2, bar.y - 4, bar.width + 4, 8 }, opened);
                    hit({ bar.x - 2, bar.y + bar.height - 4, bar.width + 4, 8 }, line);
                    y += 4;
                }
            } else if (const auto* n = std::get_if<SequenceNote>(&item)) {
                std::vector<ElementId> ids;
                for (const auto& id : n->over) {
                    if (index.count(id)) {
                        ids.push_back(id);
                    }
                }
                if (ids.empty()) {
                    return;
                }
                for (const auto& id : ids) {
                    involved.add(id);
                }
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
                seq.notes.push_back({ Box { x, y, width, size.height }, n->text });
                hit(seq.notes.back().first, line);
                y += size.height + 10;
            } else if (const auto* dv = std::get_if<SequenceDivider>(&item)) {
                y += 16;
                seq.dividers.push_back({ y, dv->label });
                hit({ left, y - 6, right - left, 12 }, line);
                y += 20;
            } else if (const auto* dl = std::get_if<SequenceDelay>(&item)) {
                seq.delays.push_back({ y, 30, dl->label });
                hit({ left, y, right - left, 30 }, line);
                y += 34;
            } else if (const auto* r = std::get_if<SequenceRef>(&item)) {
                std::vector<ElementId> ids;
                for (const auto& id : r->over) {
                    if (index.count(id)) {
                        ids.push_back(id);
                    }
                }
                if (ids.empty()) {
                    return;
                }
                for (const auto& id : ids) {
                    involved.add(id);
                }
                double lo = kInf, hi = -kInf;
                for (const auto& id : ids) {
                    lo = std::min(lo, x_of(id));
                    hi = std::max(hi, x_of(id));
                }
                lo -= 30;
                hi += 30;
                y += 6;
                seq.refs.push_back({ Box { lo, y, std::max(hi - lo, 100.0), 40 }, r->label });
                hit(seq.refs.back().first, line);
                y += 50;
            }
        };
    std::function<OrderedIdSet(const std::vector<SequenceItem>&, int)> run =
        [&](const std::vector<SequenceItem>& items, int nesting) {
            OrderedIdSet involved;
            for (const auto& item : items) {
                if (std::holds_alternative<SequenceCoregion>(item)
                    || std::holds_alternative<SequenceFrame>(item)) {
                    latest.reset();
                }
                if (const auto* co = std::get_if<SequenceCoregion>(&item)) {
                    if (!index.count(co->element)) {
                        skip({ &item, 1 });
                        continue;
                    }
                    involved.add(co->element);
                    const std::size_t head = add_row(StepLine::Kind::Open);
                    y += 4;
                    const double top = y;
                    ++depth_now;
                    for (const auto& id : run(co->items, nesting).items) {
                        involved.add(id);
                    }
                    --depth_now;
                    const std::size_t close = seq.lines[head].end
                        = add_line(StepLine::Kind::Close, seq.lines[head].row);
                    y += 4;
                    const double x = x_of(co->element);
                    seq.coregions.push_back({ x, top, y });
                    hit({ x - 12, top - 6, 24, 12 }, head);
                    hit({ x - 12, y - 6, 24, 12 }, close);
                    y += 6;
                } else if (const auto* f = std::get_if<SequenceFrame>(&item)) {
                    double top = y;
                    const std::size_t head = add_row(StepLine::Kind::Open);
                    y += 28;
                    std::vector<LabelledY> separators;
                    std::vector<std::size_t> section_lines;
                    OrderedIdSet inner;
                    ++depth_now;
                    for (std::size_t i = 0; i < f->sections.size(); ++i) {
                        if (i > 0) {
                            --depth_now;
                            section_lines.push_back(add_row(StepLine::Kind::Section));
                            ++depth_now;
                            y += 6;
                            separators.push_back({ y, f->sections[i].label });
                            y += 20;
                        }
                        for (const auto& id : run(f->sections[i].items, nesting + 1).items) {
                            inner.add(id);
                        }
                    }
                    --depth_now;
                    const std::size_t close = seq.lines[head].end
                        = add_line(StepLine::Kind::Close, seq.lines[head].row);
                    y += 10;
                    for (const auto& id : inner.items) {
                        involved.add(id);
                    }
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
                    FrameGeometry fg { f->frame, Box { lo, top, std::max(hi - lo, 120.0), y - top },
                        std::nullopt, std::move(separators) };
                    // Its top edge and tag stand for the frame, a separator for its section, the
                    // bottom edge for the closing brace.
                    hit({ fg.box.x, fg.box.y - 4, fg.box.width, 8 }, head);
                    hit({ fg.box.x, fg.box.y, std::min(fg.box.width, kFrameTag), 22 }, head);
                    for (std::size_t i = 0; i < section_lines.size(); ++i) {
                        hit({ fg.box.x, fg.separators[i].y - 5, fg.box.width, 10 },
                            section_lines[i]);
                    }
                    hit({ fg.box.x, fg.box.y + fg.box.height - 5, fg.box.width, 10 }, close);
                    if (!f->sections.empty()) {
                        fg.label = f->sections[0].label;
                    }
                    seq.frames.push_back(std::move(fg));
                    y += 8;
                } else {
                    step(item, add_row(StepLine::Kind::Step), involved);
                }
            }
            latest.reset(); // what follows a frame or its section is below it
            return involved;
        };
    if (view.sequence) {
        run(*view.sequence, 0);
    }
    seq.gaps.push_back(y);

    // Close activations that were never deactivated.
    for (const auto& [element, stack] : open) {
        for (std::size_t d = 0; d < stack.size(); ++d) {
            const auto [start, opened] = stack[d];
            const Box bar { x_of(element) - kActivation / 2
                    + (static_cast<double>(d) * kActivation) / 2,
                start, kActivation, std::max(kShortestBar, y - start) };
            seq.activations.push_back({ element, bar });
            hit({ bar.x - 2, bar.y - 4, bar.width + 4, 8 }, opened);
        }
    }
    // Time constraints beside the start of their message, duration constraints as a bracket left
    // of both, general orderings from the end of one to the start of the other.
    auto points_of
        = [&](std::size_t i) -> const std::vector<Point>& { return seq.messages[i].points; };
    for (const SequenceTime* t : times) {
        auto it = named.find(t->message);
        if (it == named.end()) {
            continue;
        }
        const Point p = points_of(it->second).front();
        const Size size = text_size(t->text);
        seq.times.push_back({ { { p.x - 4, p.y }, { p.x - 14, p.y } },
            Box { p.x - 16 - size.width, p.y - size.height / 2, size.width, size.height },
            t->text });
    }
    for (const SequenceDuration* d : durations) {
        auto a = named.find(d->from);
        auto b = named.find(d->to);
        if (a == named.end() || b == named.end()) {
            continue;
        }
        const Point p = points_of(a->second).front(), q = points_of(b->second).front();
        const double x
            = std::min({ p.x, q.x, points_of(a->second).back().x, points_of(b->second).back().x })
            - 24;
        const Size size = text_size(d->text);
        seq.durations.push_back({ { { x + 8, p.y }, { x, p.y }, { x, q.y }, { x + 8, q.y } },
            Box { x - 4 - size.width, (p.y + q.y) / 2 - size.height / 2, size.width, size.height },
            d->text });
    }
    for (const SequenceOrder* o : orders) {
        auto a = named.find(o->before);
        auto b = named.find(o->after);
        if (a == named.end() || b == named.end()) {
            continue;
        }
        seq.orderings.push_back({ points_of(a->second).back(), points_of(b->second).front() });
    }

    double bottom = y + 20;
    for (const auto& id : order) {
        double top = head_height;
        if (auto c = created.find(id); c != created.end()) {
            // A created participant's head moves down to its create message.
            const Size& h = heads[index.at(id)];
            g.nodes.set(
                id, Box { x_of(id) - h.width / 2, c->second - h.height / 2, h.width, h.height });
            top = c->second + h.height / 2;
        }
        auto d = destroyed.find(id);
        seq.lifelines.set(
            id, Lifeline { x_of(id), top, d == destroyed.end() ? bottom : d->second });
    }

    std::vector<Box> all;
    for (const auto& b : g.nodes) {
        all.push_back(b);
    }
    for (const auto& f : seq.frames) {
        all.push_back(f.box);
    }
    for (const auto& n : seq.notes) {
        all.push_back(n.first);
    }
    for (const auto& r : seq.refs) {
        all.push_back(r.first);
    }
    for (const auto& c : seq.continuations) {
        all.push_back(c.first);
    }
    for (const auto& i : seq.invariants) {
        all.push_back(i.first);
    }
    for (const auto& t : seq.times) {
        all.push_back(t.label);
    }
    for (const auto& d : seq.durations) {
        all.push_back(d.label);
    }
    for (const auto& m : seq.messages) {
        if (m.label) {
            all.push_back(*m.label);
        }
    }
    double width = right;
    for (const auto& b : all) {
        width = std::max(width, b.x + b.width);
    }
    double min_left = left;
    for (const auto& b : all) {
        min_left = std::min(min_left, b.x);
    }
    g.width = width;
    g.height = bottom;
    seq.left = min_left;
    seq.right = width;
    g.sequence = std::move(seq);
    g.ignored_hints = std::move(unfollowed);
    return g;
}

} // namespace dd
