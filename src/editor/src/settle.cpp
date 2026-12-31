// What an edit does to the older hints of its view that it contradicts (Session::settle_hints).

#include "diadraw/editor/editor.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/base/overloaded.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/model/views.hpp"

#include "editor_detail.hpp"

namespace dd::editor {

namespace {

    using detail::Picks;
    using Renames = std::map<ElementId, ElementId, std::less<>>;

    /// Hints to look others up in, however many there are.
    class HintSet {
    public:
        /// Adds a hint. The first few are kept as they are, and the rest by their text.
        void add(const LayoutHint& hint)
        {
            if (few_.size() < kFew) {
                few_.push_back(hint);
            } else {
                texts_.insert(to_json(hint).dump());
            }
        }
        /// Whether the same hint was added.
        [[nodiscard]] bool contains(const LayoutHint& hint) const
        {
            return std::ranges::find(few_, hint) != few_.end()
                || (!texts_.empty() && texts_.contains(to_json(hint).dump()));
        }

    private:
        static constexpr std::size_t kFew = 8; ///< compared one by one, as most edits need
        std::vector<LayoutHint> few_;
        std::unordered_set<std::string> texts_; ///< the rest
    };

    /// Calls `visit` with every element `hint` says something about: for a line, its ends.
    template <class Visit>
    void for_each_named(const Model& model, const LayoutHint& hint, const Visit& visit)
    {
        auto ends = [&](const RelationshipId& id) {
            if (const Relationship* line = model.relationships.find(id)) {
                visit(line->source.element);
                visit(line->target.element);
            }
        };
        std::visit(overloaded {
                       [&](const RouteHint& h) { ends(h.relationship); },
                       [&](const ConnectorHint& h) { ends(h.relationship); },
                       [&](const PinHint& h) {
                           visit(h.element);
                           visit(h.reference);
                       },
                       [&](const AlignHint& h) { std::ranges::for_each(h.elements, visit); },
                       [&](const OrderHint& h) { std::ranges::for_each(h.elements, visit); },
                       [&](const PinEndHint& h) { std::ranges::for_each(h.elements, visit); },
                       [&](const auto& h) { visit(h.element); },
                   },
            hint);
    }

    /// What an edit says that bears on the hints of a view, its elements by their ids after it.
    class Edit {
    public:
        /// Reads what `op` says of `view`, as it is after it. `was` is the model before it and
        /// `now` after it.
        Edit(const Operation& op, const Model& was, const Model& now, const View& view,
            const KindBaseResolver& kinds)
            : was_(was)
            , view_id_(view.id)
        {
            read(op);
            move_with_groups();
            if (selects_) {
                const Picks picks(now, view, kinds);
                name_picked(moved_, picks.names);
                name_picked(placed, picks.names);
            }
            place(now);
        }

        HintSet written; ///< the hints it adds or rewrites, as it writes them
        /// Those it rewrites, by where they stand before it; not the ones after a removal, which
        /// changes the indices.
        std::vector<std::pair<std::size_t, LayoutHint>> rewritten;
        NameSet placed; ///< the elements it moves or turns
        NameSet points; ///< those it pins at a point
        Renames renames; ///< of elements, from the ids before it

    private:
        /// Reads one operation, or each of a batch.
        void read(const Operation& op)
        {
            std::visit(overloaded {
                           [&](const op::Batch& o) {
                               for (const Operation& step : o.operations) {
                                   read(step);
                               }
                           },
                           [&](const op::AddHint& o) { read(o.view, o.hint); },
                           [&](const op::RemoveHint& o) {
                               lines_moved_ = lines_moved_ || o.view == view_id_;
                           },
                           [&](const op::ReplaceHint& o) {
                               if (o.view == view_id_ && !lines_moved_) {
                                   rewritten.emplace_back(o.index, o.hint);
                               }
                               read(o.view, o.hint);
                           },
                           [&](const op::ChangeElementId& o) { rename(o.id, o.to); },
                           [&](const op::MoveElement& o) {
                               const ElementId to = moved_id(o.id, o.parent);
                               rename(o.id, to);
                               moved_.insert(to);
                               rename_groups(o.groups);
                           },
                           // What goes in a group's frame or out of it is not where the rest is.
                           [&](const op::GroupElements& o) {
                               moved_.insert(o.elements.begin(), o.elements.end());
                               for (const GroupId& id : o.nested) {
                                   moved_groups_.insert(before(id));
                               }
                               rename_groups(o.groups);
                           },
                           [&](const op::Ungroup& o) {
                               for (const GroupId& id : o.ids) {
                                   moved_groups_.insert(before(id));
                               }
                               rename_groups(o.groups);
                           },
                           [](const auto&) { },
                       },
                static_cast<const Operation::variant&>(op));
        }

        /// Notes that what is in the groups that go somewhere moves with them.
        void move_with_groups()
        {
            if (moved_groups_.empty()) {
                return;
            }
            for (const Element& e : was_.elements) {
                std::size_t steps = 0; // groups read from JSON may be parents in a cycle
                for (std::optional<GroupId> g = e.group; g && steps <= was_.groups.size();
                    ++steps) {
                    if (moved_groups_.contains(*g)) {
                        moved_.insert(e.id);
                        break;
                    }
                    const Group* found = was_.groups.find(*g);
                    g = found ? found->parent : std::nullopt;
                }
            }
        }

        /// The id that a group had before the edit, by the one that the steps so far give it: a
        /// step of a batch names a group as those before it leave it.
        [[nodiscard]] GroupId before(const GroupId& now) const
        {
            const auto renamed = groups_.find(now);
            return renamed == groups_.end() ? now : renamed->second;
        }

        /// Follows the ids that a step gives groups, old → new.
        void rename_groups(const std::map<GroupId, GroupId>& now)
        {
            std::vector<std::pair<GroupId, GroupId>>
                given; // all at once: one may take another's id
            for (const auto& [from, to] : now) {
                given.emplace_back(to, before(from));
            }
            for (auto& [to, from] : given) {
                groups_.insert_or_assign(std::move(to), std::move(from));
            }
        }

        /// Notes a hint that is written, when it is in this view.
        void read(const ViewId& in, const LayoutHint& hint)
        {
            if (in != view_id_) {
                return;
            }
            written.add(hint);
            selects_ = selects_ || has_selectors(hint);
            std::visit(overloaded {
                           [&](const PinAtHint& h) {
                               moved_.insert(h.element);
                               points.insert(h.element);
                           },
                           [&](const PinHint& h) { moved_.insert(h.element); },
                           [&](const AlignHint& h) {
                               placed.insert(h.elements.begin(), h.elements.end());
                           },
                           [&](const OrderHint& h) {
                               placed.insert(h.elements.begin(), h.elements.end());
                           },
                           // Each goes to its first or last layer, with what is inside it, as a
                           // `pin … below` moves it.
                           [&](const PinEndHint& h) {
                               moved_.insert(h.elements.begin(), h.elements.end());
                           },
                           // What is inside turns with it; its own middle stays.
                           [&](const RotateHint& h) { turned_.insert(h.element); },
                           [](const auto&) { },
                       },
                hint);
        }

        /// Adds to `names` the elements that its selectors, written with them, pick.
        static void name_picked(NameSet& names, const HintNames& hints)
        {
            std::vector<ElementId> found;
            for (const ElementId& name : names) {
                if (const auto* picked = hints.picked(name)) {
                    std::ranges::transform(
                        *picked, std::back_inserter(found), [](const Element* e) { return e->id; });
                }
            }
            names.insert(found.begin(), found.end());
        }

        /// A step of a batch names an element as the steps before it leave it.
        void rename(const ElementId& id, const ElementId& to)
        {
            if (id == to) {
                return;
            }
            auto follow = [&](const ElementId& e) {
                return is_within(e, id) ? to + e.substr(id.size()) : e;
            };
            for (auto& [from, now] : renames) {
                now = follow(now);
            }
            for (NameSet* names : { &moved_, &turned_, &placed, &points }) {
                NameSet followed;
                for (const ElementId& e : *names) {
                    followed.insert(follow(e));
                }
                *names = std::move(followed);
            }
            renames.merge(was_.renamed_ids(id, to));
        }

        /// Adds what is inside the elements moved and turned, in one pass over the model.
        void place(const Model& now)
        {
            if (moved_.empty() && turned_.empty()) {
                return;
            }
            std::unordered_map<std::string_view, std::vector<std::string_view>> children;
            for (const Element& e : now.elements) {
                if (e.parent) {
                    children[*e.parent].push_back(e.id);
                }
            }
            std::vector<std::string_view> open(moved_.begin(), moved_.end());
            for (const ElementId& id : turned_) {
                const auto inside = children.find(id);
                if (inside != children.end()) {
                    open.insert(open.end(), inside->second.begin(), inside->second.end());
                }
            }
            std::unordered_set<std::string_view> seen; // parents read from JSON may form a cycle
            while (!open.empty()) {
                const std::string_view id = open.back();
                open.pop_back();
                if (!seen.insert(id).second) {
                    continue;
                }
                placed.emplace(id);
                if (const auto inside = children.find(id); inside != children.end()) {
                    open.insert(open.end(), inside->second.begin(), inside->second.end());
                }
            }
        }

        const Model& was_;
        ViewId view_id_;
        bool lines_moved_ = false; ///< a hint was removed, so later indices are not the view's
        bool selects_ = false; ///< a hint it writes picks elements by tag
        NameSet moved_; ///< with what is inside them
        NameSet turned_; ///< what is inside them only
        NameSet moved_groups_; ///< by their ids before the edit
        std::map<GroupId, GroupId> groups_; ///< by their ids after the steps so far, those before
    };

    /// Whether `id` or what holds it is in `names`.
    [[nodiscard]] bool within_any(const ElementId& id, const NameSet& names)
    {
        return std::ranges::any_of(
            names, [&](const ElementId& name) { return is_within(id, name); });
    }

    /// The older `order`s of the view that a drop at a point breaks, each with what was dropped
    /// past others in it. The layout would keep the order, and move the others past what was
    /// dropped.
    [[nodiscard]] std::vector<std::pair<LayoutHint, NameSet>> dropped_past(
        const View& view, const Edit& edit, const Geometry& was, const Geometry& now)
    {
        std::vector<std::pair<LayoutHint, NameSet>> past;
        LayoutGraph levels; // what holds what, and the way it flows
        std::optional<FlowDirections> flow;
        for (const LayoutHint& hint : view.hints) {
            const auto* order = std::get_if<OrderHint>(&hint);
            if (!order || edit.written.contains(hint)) {
                continue;
            }
            NameSet dropped;
            std::ranges::copy_if(order->elements, std::inserter(dropped, dropped.end()),
                [&](const ElementId& id) { return within_any(id, edit.points); });
            if (dropped.empty()) {
                continue;
            }
            if (!flow) {
                levels.options = view.layout;
                for (const auto& [id, frame] : was.pin_frames) {
                    LayoutNode node;
                    node.id = id;
                    node.parent = frame;
                    levels.nodes.push_back(std::move(node));
                }
                flow.emplace(levels, view.hints);
            }
            OrderedMap<Box> boxes; // the others where they were
            for (const ElementId& id : order->elements) {
                if (const Box* box = (dropped.contains(id) ? now : was).nodes.find(id)) {
                    boxes.set(id, *box);
                }
            }
            if (hint_satisfied(hint, was.nodes, *flow, was.pin_frames)
                && !hint_satisfied(hint, boxes, *flow, was.pin_frames)) {
                past.emplace_back(hint, std::move(dropped));
            }
        }
        return past;
    }

    /// The hint with the elements it names under their new ids.
    [[nodiscard]] LayoutHint renamed(LayoutHint hint, const Renames& renames)
    {
        auto one = [&](ElementId& id) {
            if (const auto to = renames.find(id); to != renames.end()) {
                id = to->second;
            }
        };
        std::visit(overloaded {
                       [&](PinHint& h) {
                           one(h.element);
                           one(h.reference);
                       },
                       [&](AlignHint& h) { std::ranges::for_each(h.elements, one); },
                       [&](OrderHint& h) { std::ranges::for_each(h.elements, one); },
                       [&](PinEndHint& h) { std::ranges::for_each(h.elements, one); },
                       [](RouteHint&) { },
                       [](ConnectorHint&) { },
                       [&](auto& h) { one(h.element); },
                   },
            hint);
        return hint;
    }

    /// The steps that make each hint of `view` what `changed` says of it: itself, another, or
    /// nothing. The removals come last, the last one first, so that each index still names its
    /// hint.
    template <class Changed>
    [[nodiscard]] std::vector<Operation> rewrite(const View& view, const Changed& changed)
    {
        std::vector<Operation> steps, removals;
        for (std::size_t i = view.hints.size(); i-- > 0;) {
            std::optional<LayoutHint> now = changed(view.hints[i], i);
            if (!now) {
                removals.emplace_back(op::RemoveHint { view.id, i });
            } else if (*now != view.hints[i]) {
                steps.emplace_back(op::ReplaceHint { view.id, i, std::move(*now) });
            }
        }
        std::ranges::move(removals, std::back_inserter(steps));
        return steps;
    }

} // namespace

std::optional<Session::Ahead> Session::settle_hints(const Operation& op, dsl::SourceUpdate& update,
    std::optional<Ahead> ahead, const std::string& view_id, bool* still_unmet)
{
    // How often fewer older hints are tried, each a layout, once it is known that some are in the
    // way: enough to find one among dozens. With the four before that, the view as it was and the
    // one after, an edit costs at most 18 layouts; with `still_unmet`, 22.
    constexpr int kTries = 12;
    const Model& now = update.result.model;
    const View* before = model_.views.find(view_id);
    const View* after = now.views.find(view_id);
    // Changing how the view is laid out or drawn keeps its hints, for when it is changed back. With
    // other libraries the shapes are not known until the update is adopted.
    if (!before || !after || before->layout != after->layout || before->notation != after->notation
        || now.libraries != parsed_.model.libraries || after->hints.empty()) {
        return ahead;
    }
    if (!ahead || ahead->view != view_id) {
        auto drawn = lay_out(now, view_id, LayOutOptions { });
        if (!drawn) {
            return ahead;
        }
        ahead = Ahead { view_id, std::move(*drawn) };
    }
    // Lines that took a name follow it in the last layout only once the update is adopted.
    auto to_share = [&]() -> std::optional<Ahead> {
        return update.renamed_lines.empty() ? std::move(ahead) : std::nullopt;
    };
    // What the hints name that is not drawn.
    NameSet undrawn;
    for (const LayoutHint& h : after->hints) {
        for_each_named(now, h, [&](const ElementId& id) {
            if (now.elements.contains(id) && !ahead->laid_out.geometry.nodes.contains(id)) {
                undrawn.insert(id);
            }
        });
    }
    // An off-page connector is met with one of its ends drawn.
    if (std::ranges::none_of(after->hints,
            [&](const LayoutHint& h) { return detail::hint_without(now, h, undrawn) != h; })) {
        undrawn.clear();
    }
    const Edit edit(op, model_, now, *after, kind_bases(art_.kinds));
    const bool drops_ordered
        = !edit.points.empty() && std::ranges::any_of(after->hints, [&](const LayoutHint& h) {
              const auto* order = std::get_if<OrderHint>(&h);
              return order && std::ranges::any_of(order->elements, [&](const ElementId& id) {
                  return within_any(id, edit.points);
              });
          });
    if (ahead->laid_out.geometry.ignored_hints.empty() && undrawn.empty() && !drops_ordered) {
        return to_share();
    }

    std::optional<LaidOut> relaid;
    const Geometry* was = nullptr; // the view as it is without the edit
    if (const auto last = last_.find(view_id);
        shown_current_ && view_id == shown_ && last != last_.end()) {
        was = &last->second;
    } else if (ahead_ && ahead_->view == view_id) {
        was = &ahead_->laid_out.geometry;
    } else if (auto drawn = lay_out(model_, view_id, LayOutOptions { })) {
        was = &relaid.emplace(std::move(*drawn)).geometry;
    } else {
        if (still_unmet) {
            *still_unmet = true;
        }
        return to_share(); // what the edit made unmet is not known
    }
    // What was unmet before the edit too was typed so: it stays, with its warning.
    HintSet typed;
    for (const LayoutHint& h : was->ignored_hints) {
        typed.add(renamed(h, edit.renames));
    }
    if (still_unmet) {
        // So was a line that the edit only rewrites, as one without an element it releases.
        HintSet before_it;
        for (const LayoutHint& h : was->ignored_hints) {
            before_it.add(h);
        }
        for (const auto& [index, hint] : edit.rewritten) {
            if (index < before->hints.size() && before_it.contains(before->hints[index])) {
                typed.add(hint);
            }
        }
    }
    auto unmet_in = [&](const LaidOut& drawn) {
        std::vector<LayoutHint> out = drawn.geometry.ignored_hints;
        std::erase_if(out, [&](const LayoutHint& h) { return typed.contains(h); });
        return out;
    };
    std::vector<LayoutHint> unmet = unmet_in(ahead->laid_out);
    // A layout may not report what is said about an element it does not draw, so all that is said
    // about one that the edit takes out of the view goes with it.
    NameSet dropped = undrawn;
    if (!dropped.empty()) {
        NameSet drew;
        for (const auto& [from, to] : edit.renames) {
            if (was->nodes.contains(from)) {
                drew.insert(to);
            }
        }
        std::erase_if(dropped,
            [&](const ElementId& id) { return !drew.contains(id) && !was->nodes.contains(id); });
    }
    const auto past = drops_ordered ? dropped_past(*after, edit, *was, ahead->laid_out.geometry)
                                    : std::vector<std::pair<LayoutHint, NameSet>> { };
    if (unmet.empty() && dropped.empty() && past.empty()) {
        return to_share();
    }

    Model settled = now; // shares its values
    std::vector<Operation> written;
    struct Tried {
        Model model;
        LaidOut drawn;
        std::vector<LayoutHint> unmet;
    };
    // The view laid out with `steps`; nothing when there are none, or they cannot be made.
    auto try_steps = [&](const std::vector<Operation>& steps) -> std::optional<Tried> {
        if (steps.empty()) {
            return std::nullopt;
        }
        auto changed = apply_operation(settled, op::Batch { steps });
        if (!changed) {
            return std::nullopt;
        }
        auto drawn = lay_out(*changed, view_id, LayOutOptions { });
        if (!drawn) {
            return std::nullopt;
        }
        std::vector<LayoutHint> left = unmet_in(*drawn);
        return Tried { std::move(*changed), std::move(*drawn), std::move(left) };
    };
    std::optional<Picks> picks_before;
    std::optional<Picks> picks; // of `settled` as it stands: gone when that changes
    auto keep = [&](Tried tried, std::vector<Operation> steps) {
        unmet = std::move(tried.unmet);
        picks.reset();
        settled = std::move(tried.model);
        ahead = Ahead { view_id, std::move(tried.drawn) };
        std::ranges::move(steps, std::back_inserter(written));
    };
    auto view = [&]() -> const View& { return *settled.views.find(view_id); };

    // What cannot be met whatever the layout does: a size below what the children need, a route of
    // a line that takes none, and what is said about an element that is not drawn.
    NameSet outgrown;
    for (const LayoutHint& h : unmet) {
        if (const auto* size = std::get_if<SizeHint>(&h)) {
            outgrown.insert(size->element);
        }
    }
    HintSet missed;
    for (const LayoutHint& h : unmet) {
        missed.add(h);
    }
    auto steps = rewrite(
        view(), [&](const LayoutHint& h, std::size_t) -> std::optional<LayoutHint> {
            if (const auto* size = std::get_if<SizeHint>(&h);
                size && outgrown.contains(size->element)) {
                return std::nullopt;
            }
            // A line that ends on a table's row, for one, takes no bends, whatever else is said.
            if (std::holds_alternative<RouteHint>(h) && missed.contains(h)
                && !edit.written.contains(h)) {
                return std::nullopt;
            }
            const NameSet& gone = missed.contains(h) ? undrawn : dropped;
            if (const auto it = std::ranges::find(past, h, &std::pair<LayoutHint, NameSet>::first);
                it != past.end()) {
                NameSet both = it->second;
                both.insert(gone.begin(), gone.end());
                return detail::hint_without(settled, h, both);
            }
            return detail::hint_without(settled, h, gone);
        });
    if (auto tried = try_steps(steps)) {
        keep(std::move(*tried), std::move(steps));
    }

    // The elements that the selectors of `h` pick only since the edit: one it tags, adds or shows.
    auto joining = [&](const LayoutHint& h) {
        if (!picks_before) {
            picks_before.emplace(model_, *before, kind_bases(art_.kinds));
        }
        const auto* align = std::get_if<AlignHint>(&h);
        const auto& list = align ? align->elements : std::get<PinEndHint>(h).elements;
        const std::unordered_set<Selector> once(list.begin(), list.end());
        NameSet out;
        for (const Selector& s : once) {
            const auto* now_picked = picks->names.picked(s);
            if (!now_picked) {
                continue;
            }
            if (!picks_before->names.picked(s)) {
                return NameSet { }; // what it picked before is not known
            }
            for (const Element* e : *now_picked) {
                out.insert(e->id);
            }
        }
        for (const Selector& s : once) {
            const auto* picked = picks_before->names.picked(s);
            if (!picked) {
                continue;
            }
            for (const Element* e : *picked) {
                const auto to = edit.renames.find(e->id);
                out.erase(to == edit.renames.end() ? e->id : to->second);
            }
        }
        return out;
    };

    // An older hint that ties what the edit places, or turns, to something else. First those that
    // are unmet; then, for a hint of the edit that is, the ones that stand in its way.
    auto without_placed = [&](const LayoutHint& h, std::size_t i) -> std::optional<LayoutHint> {
        // A `pin … first` or `last` ties nothing to anything else: it lets go of what the edit
        // moves only when the edit left it unmet. With selectors it also lets go of what they pick
        // only since the edit.
        const bool ties = std::holds_alternative<PinHint>(h) || std::holds_alternative<AlignHint>(h)
            || std::holds_alternative<OrderHint>(h)
            || (std::holds_alternative<PinEndHint>(h) && missed.contains(h));
        const bool selects = has_selectors(h);
        if ((!ties && !selects) || edit.written.contains(h) || typed.contains(h)) {
            return h;
        }
        if (!selects) {
            return detail::hint_without(settled, h, edit.placed);
        }
        // What its selectors pick cannot leave them: when that is so of something placed, or of
        // what they pick only since the edit, the line names the others instead.
        if (!picks) {
            picks.emplace(settled, view(), kind_bases(art_.kinds));
        }
        const LayoutHint* named = picks->names.named(i);
        if (!named) {
            return h; // past the limit: it places nothing
        }
        NameSet gone = joining(h);
        if (ties) {
            gone.insert(edit.placed.begin(), edit.placed.end());
        }
        const auto rest = detail::hint_without(settled, *named, gone);
        return rest == *named ? h : rest;
    };
    if (!unmet.empty()) {
        steps = rewrite(view(), [&](const LayoutHint& h, std::size_t i) {
            return missed.contains(h) ? without_placed(h, i) : h;
        });
        if (auto tried = try_steps(steps); tried && tried->unmet.size() < unmet.size()) {
            keep(std::move(*tried), std::move(steps));
        }
    }
    if (!unmet.empty()) {
        // All of them at once tells whether any is in the way, and how much that leaves. Then as
        // many as can be are spared: half of them, a quarter and so on, the first written first.
        steps = rewrite(view(), without_placed);
        auto best = try_steps(steps);
        if (best && best->unmet.size() < unmet.size()) {
            HintSet left; // no other may go unmet instead of one of these
            for (const LayoutHint& h : best->unmet) {
                left.add(h);
            }
            auto index = [](const Operation& step) {
                const auto* removal = std::get_if<op::RemoveHint>(&step);
                return removal ? removal->index : std::get<op::ReplaceHint>(step).index;
            };
            int tries = 0;
            for (std::size_t size = steps.size() / 2; size > 0 && steps.size() > 1; size /= 2) {
                // Of the steps at the start of this round: a part spared is not looked at again.
                std::vector<std::size_t> order;
                std::ranges::transform(steps, std::back_inserter(order), index);
                std::ranges::sort(order);
                for (std::size_t from = 0; from < order.size() && tries < kTries; from += size) {
                    const std::size_t first = order[from];
                    const std::size_t end = std::min(from + size, order.size()) - 1;
                    std::vector<Operation> fewer;
                    std::ranges::copy_if(steps, std::back_inserter(fewer), [&](const auto& step) {
                        return index(step) < first || index(step) > order[end];
                    });
                    if (fewer.empty()) {
                        continue;
                    }
                    ++tries;
                    auto tried = try_steps(fewer);
                    if (tried && std::ranges::all_of(tried->unmet, [&](const LayoutHint& h) {
                            return left.contains(h);
                        })) {
                        best = std::move(tried);
                        steps = std::move(fewer);
                    }
                }
            }
            keep(std::move(*best), std::move(steps));
        }
    }
    if (!unmet.empty()) {
        // Last, a place beside a box whose pin at a point still keeps the edit's from being met, as
        // where there is no room beside it: that pin goes.
        NameSet beside;
        for (const LayoutHint& h : unmet) {
            if (const auto* pin = std::get_if<PinHint>(&h); pin && edit.written.contains(h)) {
                beside.insert(pin->reference);
            }
        }
        steps = rewrite(view(), [&](const LayoutHint& h, std::size_t) -> std::optional<LayoutHint> {
            const auto* at = std::get_if<PinAtHint>(&h);
            return at && beside.contains(at->element) && !edit.written.contains(h)
                ? std::nullopt
                : std::optional(h);
        });
        if (auto tried = try_steps(steps); tried && tried->unmet.size() < unmet.size()) {
            keep(std::move(*tried), std::move(steps));
        }
    }
    // What this has freed can move others, so it takes a few turns.
    for (int turn = 0; still_unmet && !unmet.empty() && turn < 4; ++turn) {
        HintSet left;
        for (const LayoutHint& h : unmet) {
            left.add(h);
        }
        steps = rewrite(view(), [&](const LayoutHint& h, std::size_t) -> std::optional<LayoutHint> {
            return left.contains(h) && !edit.written.contains(h) ? std::nullopt : std::optional(h);
        });
        auto tried = try_steps(steps);
        if (!tried) {
            break;
        }
        keep(std::move(*tried), std::move(steps));
    }
    if (still_unmet) {
        *still_unmet = !unmet.empty();
    }
    if (written.empty()) {
        return to_share();
    }

    const std::vector<LayoutHint> hints = view().hints;
    auto changed
        = dsl::update_source(update.source, op::Batch { std::move(written) }, &update.result);
    if (!changed) {
        if (still_unmet) {
            *still_unmet = true;
        }
        return std::nullopt; // the edit is made all the same, and the warning shows
    }
    changed->edits = dsl::diff_edit(source_, changed->source);
    changed->minimal = changed->minimal && update.minimal;
    changed->renamed_lines = std::move(update.renamed_lines);
    update = std::move(*changed);
    const View* read = update.result.model.views.find(view_id);
    if (!read || read->hints != hints) {
        if (still_unmet) {
            *still_unmet = true; // the layouts tried were of other hints
        }
        return std::nullopt;
    }
    return to_share();
}

} // namespace dd::editor
