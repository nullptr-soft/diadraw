#include "diadraw/model/views.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <variant>

#include "diadraw/model/views_dynamic.hpp"
#include "views_c4.hpp"
#include "views_instances.hpp"

namespace dd {

namespace {

    /// Whether the selector picks `e`, by its kind or one it is built on, and by its tag.
    bool picks_element(const KindTable& kinds, const KindSelector& by, const Element& e)
    {
        return by.kind ? by.matches(e, kinds.lineage(e.kind)) : by.matches(e);
    }

    /// The nearest element around another, at any depth, that passes `test`; null when none does.
    /// The answers on the way up are kept, so asking about every element walks each part of the
    /// tree once, also in a model read from JSON, where parents may form a cycle. `model` must
    /// outlive it, and `test` must keep giving the same answers.
    template <class Test> class Enclosing {
    public:
        /// Prepares to look for the nearest ancestor that `test` accepts.
        Enclosing(const Model& model, Test test)
            : model_(model)
            , test_(std::move(test))
        {
        }

        /// The nearest element above `e` that passes the test, or nullptr. Remembers the answer for
        /// every element on the way, so asking about each element of a model takes time in their
        /// number.
        [[nodiscard]] const Element* operator()(const Element& e)
        {
            path_.clear();
            const Element* found = nullptr;
            for (const Element* at = &e; at->parent;) {
                // Kept before the walk goes on, so one that comes back to an element it passed
                // stops.
                const auto [kept, fresh] = known_.try_emplace(at->id, nullptr);
                if (!fresh) {
                    found = kept->second;
                    break;
                }
                path_.push_back(at->id);
                const Element* parent = model_.elements.find(*at->parent);
                if (!parent) {
                    break;
                }
                if (test_(*parent)) {
                    found = parent;
                    break;
                }
                at = parent;
            }
            if (found) {
                for (std::string_view id : path_) {
                    known_[id] = found;
                }
            }
            return found;
        }

    private:
        const Model& model_;
        Test test_;
        std::unordered_map<std::string_view, const Element*> known_; // views of the model's ids
        std::vector<std::string_view> path_;
    };

    /// What a view's `exclude` takes, told for each element the view would hold (`ask`): what its
    /// selectors pick among those and the elements they are inside. The rest of the model does not
    /// matter to the view, and is not looked at. The model, the view, `kinds` and `alone` must
    /// outlive it; the sets hold views of the model's ids.
    class Excluding {
    public:
        /// `alone` are the elements that go without what is inside them
        /// (ViewResolver::own_elements), and `in_scope` what `*` picks.
        Excluding(const Model& model, const View& view, const KindTable& kinds,
            const std::unordered_set<std::string_view>& alone,
            const std::vector<const Element*>& in_scope)
            : model_(model)
            , table_(kinds)
            , alone_(alone)
        {
            bool scope_named = false; // once, however many `*` there are
            for (const auto& s : view.exclude) {
                if (is_wildcard_selector(s)) {
                    if (!std::exchange(scope_named, true)) {
                        for (const Element* e : in_scope) {
                            named_.insert(e->id);
                        }
                    }
                } else if (const Element* e = model.elements.find(s)) {
                    named_.insert(e->id);
                } else if (auto by = parse_kind_selector(s)) {
                    kinds_.push_back({ &s, std::move(*by) });
                }
            }
            idle_ = kinds_.size();
        }

        /// Whether a selector picks `e` itself. Each that does counts as used (any_idle).
        [[nodiscard]] bool picks(const Element& e)
        {
            bool any = named_.contains(e.id);
            for (auto& k : kinds_) {
                if ((any && k.used) || !picks_element(table_, k.by, e)) {
                    continue;
                }
                any = true;
                if (!std::exchange(k.used, true)) {
                    --idle_;
                }
            }
            return any;
        }
        /// Whether a selector picks `e`, and takes what is inside it too.
        [[nodiscard]] bool takes_inside(const Element& e)
        {
            return !alone_.contains(e.id) && picks(e);
        }

        /// Looks at `e`, which the view would hold, and at what it is inside.
        void ask(const Element& e)
        {
            if (picks(e)) {
                picked_.insert(e.id);
            }
            if (e.parent && takes_all_in(*e.parent)) {
                inside_.push_back(e.id);
            }
        }
        /// Whether `ask` found `id` picked, as an element the view would hold or one round it.
        [[nodiscard]] bool picked(std::string_view id) const { return picked_.contains(id); }
        /// Takes out of `held`, all of which was asked about, what is picked or inside that.
        void take_from(NameSet& held) const
        {
            auto take = [&](std::string_view id) {
                if (const auto it = held.find(id); it != held.end()) {
                    held.erase(it);
                }
            };
            for (std::string_view id : picked_) {
                take(id);
            }
            for (std::string_view id : inside_) {
                take(id);
            }
        }

        /// Whether a kind or tag selector has taken nothing of what was asked about.
        [[nodiscard]] bool any_idle() const { return idle_ > 0; }
        /// Adds the selectors by kind or tag that picked nothing to `out`.
        void append_idle_to(std::vector<ViewMembers::Idle>& out) const
        {
            for (const auto& k : kinds_) {
                if (!k.used) {
                    out.push_back({ false, *k.selector });
                }
            }
        }

    private:
        struct ByKind {
            const Selector* selector;
            KindSelector by;
            bool used = false;
        };

        /// Whether what is inside `id` goes: a selector takes `id`, or something round it, with
        /// what is inside. Each element is looked at once, so the walk ends at a cycle too.
        bool takes_all_in(std::string_view id)
        {
            path_.clear();
            bool taken = false;
            for (std::string_view at = id;;) {
                const auto [kept, fresh] = taking_.try_emplace(at, false);
                if (!fresh) {
                    taken = kept->second;
                    // Back on this walk: each element of a cycle is inside all the others.
                    const auto from = std::find(path_.begin(), path_.end(), &kept->second);
                    taken = taken
                        || std::any_of(from, path_.end(), [](const bool* own) { return *own; });
                    break;
                }
                const Element* e = model_.elements.find(at);
                if (e && takes_inside(*e)) {
                    picked_.insert(e->id);
                    kept->second = true;
                }
                path_.push_back(&kept->second); // which stays where it is as `taking_` grows
                if (!e || !e->parent) {
                    break;
                }
                at = *e->parent;
            }
            // From the outermost in.
            for (auto it = path_.rbegin(); it != path_.rend(); ++it) {
                taken = taken || **it;
                **it = taken;
            }
            return taken;
        }

        const Model& model_;
        const KindTable& table_;
        const std::unordered_set<std::string_view>& alone_;
        std::unordered_set<std::string_view> named_;
        std::vector<ByKind> kinds_;
        std::size_t idle_ = 0;
        std::unordered_set<std::string_view> picked_;
        /// What was asked about and goes with something it is inside.
        std::vector<std::string_view> inside_;
        /// The answers of takes_all_in.
        std::unordered_map<std::string_view, bool> taking_;
        std::vector<bool*> path_;
    };

} // namespace

std::vector<const Element*> ViewResolver::selector_candidates() const
{
    std::vector<const Element*> out;
    if (view_.scope) {
        for (const auto& e : model_.elements) {
            if (e.parent && *e.parent == *view_.scope && !kinds_.is_port(e.kind)) {
                out.push_back(&e);
            }
        }
        return out;
    }
    out.reserve(model_.elements.size());
    auto closed = [this](const Element& e) { return kinds_.is_closed(e.kind); };
    // Most documents have no closed element, and then nothing is hidden; this costs one lookup per
    // element, each kind's answer kept.
    if (std::none_of(model_.elements.begin(), model_.elements.end(), closed)) {
        for (const auto& e : model_.elements) {
            out.push_back(&e);
        }
        return out;
    }
    Enclosing closed_round(model_, closed);
    for (const auto& e : model_.elements) {
        if (!closed_round(e)) {
            out.push_back(&e);
        }
    }
    return out;
}

const Element* ViewResolver::neighbour_shown(const ElementId& scope, const Element& e) const
{
    if (!e.parent || !kinds_.is_port(e.kind)) {
        return &e;
    }
    const Element* owner = model_.elements.find(*e.parent);
    if (!owner) {
        return &e;
    }
    // A model read from JSON may have parents in a cycle: no walk up takes more steps than
    // there are elements.
    std::string_view up = scope;
    for (std::size_t step = 0; step <= model_.elements.size(); ++step) {
        if (up == owner->id) {
            return nullptr;
        }
        const Element* at = model_.elements.find(up);
        if (!at || !at->parent) {
            break;
        }
        up = *at->parent;
    }
    return owner;
}

std::unordered_set<std::string_view> ViewResolver::own_elements() const
{
    std::unordered_set<std::string_view> out;
    const Element* e = view_.scope ? model_.elements.find(*view_.scope) : nullptr;
    while (e && out.insert(e->id).second) {
        e = e->parent ? model_.elements.find(*e->parent) : nullptr;
    }
    return out;
}

std::unordered_map<std::string_view, const Element*> ViewResolver::covered_includes(
    const std::vector<const Element*>* candidates) const
{
    std::unordered_map<std::string_view, const Element*> out;
    auto may_be_covered = [&](const Selector& s) {
        const Element* e = model_.elements.find(s);
        return e ? e->parent.has_value() : parse_kind_selector(s).has_value();
    };
    if (view_.exclude.empty()
        || std::none_of(view_.include.begin(), view_.include.end(), may_be_covered)) {
        return out;
    }
    std::vector<const Element*> own;
    if (!candidates) {
        own = selector_candidates();
    }
    const std::vector<const Element*>& in_scope = candidates ? *candidates : own;
    const auto alone = own_elements();
    Excluding excluding(model_, view_, kinds_, alone, in_scope);
    Enclosing taken_round(model_, [&](const Element& e) { return excluding.takes_inside(e); });
    for (const auto& s : view_.include) {
        if (const Element* e = model_.elements.find(s)) {
            const Element* round = e->parent && !excluding.picks(*e) ? taken_round(*e) : nullptr;
            if (round) {
                out.emplace(s, round);
            }
            continue;
        }
        const auto by = parse_kind_selector(s);
        if (!by) {
            continue;
        }
        // Stops at the first element it picks that stays, most often the first of all.
        const Element* round = nullptr;
        const bool all_go = std::all_of(in_scope.begin(), in_scope.end(), [&](const Element* e) {
            if (!picks_element(kinds_, *by, *e) || excluding.picks(*e)) {
                return true;
            }
            const Element* taken = taken_round(*e);
            round = round ? round : taken;
            return taken != nullptr;
        });
        if (all_go && round) {
            out.emplace(s, round);
        }
    }
    return out;
}

bool ViewResolver::brings_neighbours() const
{
    return view_.scope && model_.elements.contains(*view_.scope)
        && std::find(view_.include.begin(), view_.include.end(), kNeighboursSelector)
        != view_.include.end();
}

const Scenario* ViewResolver::viewed_scenario() const
{
    return view_.scenario ? model_.scenarios.find(*view_.scenario) : nullptr;
}

const Scenario* ViewResolver::drawn_scenario() const
{
    const Scenario* scenario = viewed_scenario();
    return scenario && view_.layout.algorithm == "sequence" ? scenario : nullptr;
}

template <class Visit>
void ViewResolver::for_each_neighbour(const ElementId& scope, Visit&& visit) const
{
    // A model read from JSON may have parents in a cycle, so no walk up takes more steps than
    // there are elements. Trees are shallow: walking up allocates nothing and beats a memo.
    const std::size_t max_steps = model_.elements.size();
    auto inside = [&](std::string_view id) {
        for (std::size_t step = 0; step <= max_steps; ++step) {
            if (id == scope) {
                return true;
            }
            const Element* e = model_.elements.find(id);
            if (!e || !e->parent) {
                return false;
            }
            id = *e->parent;
        }
        return false;
    };
    std::unordered_set<std::string_view> seen; // the model's strings outlive it
    for (const Element* e = model_.elements.find(scope);
        e && e->parent && seen.insert(*e->parent).second; e = model_.elements.find(*e->parent)) { }
    for (const auto& r : model_.relationships) {
        bool source_in = inside(r.source.element);
        if (source_in == inside(r.target.element)) {
            continue;
        }
        const Element* outer
            = model_.elements.find(source_in ? r.target.element : r.source.element);
        if (!outer || !seen.insert(outer->id).second) {
            continue;
        }
        if (!visit(*outer)) {
            return;
        }
    }
}

bool is_step_word(std::string_view word)
{
    static constexpr std::string_view kWords[] = { "activate", "deactivate", "destroy", "note",
        "divider", "delay", "ref", "coregion", "continuation", "invariant", "time", "duration",
        "autonumber", "alt", "opt", "loop", "par", "critical", "break", "group", "seq", "strict",
        "neg", "assert", "ignore", "consider", "else", "before" };
    return std::find(std::begin(kWords), std::end(kWords), word) != std::end(kWords);
}

bool is_orphan_constraint(const SequenceItem& step, const std::set<std::string, std::less<>>& names)
{
    if (const auto* t = std::get_if<SequenceTime>(&step)) {
        return !names.contains(t->message);
    }
    if (const auto* d = std::get_if<SequenceDuration>(&step)) {
        return !names.contains(d->from) || !names.contains(d->to);
    }
    if (const auto* o = std::get_if<SequenceOrder>(&step)) {
        return !names.contains(o->before) || !names.contains(o->after);
    }
    return false;
}

void drop_orphan_constraints(
    std::vector<SequenceItem>& steps, const std::set<std::string, std::less<>>& names)
{
    std::erase_if(
        steps, [&](const SequenceItem& item) { return is_orphan_constraint(item, names); });
    for (auto& item : steps) {
        if (auto* f = std::get_if<SequenceFrame>(&item)) {
            for (auto& section : f->sections) {
                drop_orphan_constraints(section.items, names);
            }
        }
        if (auto* c = std::get_if<SequenceCoregion>(&item)) {
            drop_orphan_constraints(c->items, names);
        }
    }
}

std::vector<ElementId> sequence_participants(const std::vector<SequenceItem>& steps)
{
    std::vector<ElementId> out;
    auto add = [&](const ElementId& id) {
        if (std::find(out.begin(), out.end(), id) == out.end()) {
            out.push_back(id);
        }
    };
    auto walk = [&](const auto& self, const std::vector<SequenceItem>& items) -> void {
        for (const auto& item : items) {
            std::visit(
                [&](const auto& step) {
                    using T = std::decay_t<decltype(step)>;
                    if constexpr (std::is_same_v<T, SequenceMessage>) {
                        // A lost, found or gate end names no participant.
                        if (step.from_end == MessageEnd::Lifeline) {
                            add(step.from);
                        }
                        if (step.to_end == MessageEnd::Lifeline) {
                            add(step.to);
                        }
                    } else if constexpr (std::is_same_v<T, SequenceActivation>
                        || std::is_same_v<T, SequenceDestroy>
                        || std::is_same_v<T, SequenceInvariant>) {
                        add(step.element);
                    } else if constexpr (std::is_same_v<T, SequenceNote>
                        || std::is_same_v<T, SequenceRef>
                        || std::is_same_v<T, SequenceContinuation>) {
                        for (const auto& id : step.over) {
                            add(id);
                        }
                    } else if constexpr (std::is_same_v<T, SequenceFrame>) {
                        for (const auto& section : step.sections) {
                            self(self, section.items);
                        }
                    } else if constexpr (std::is_same_v<T, SequenceCoregion>) {
                        add(step.element);
                        self(self, step.items);
                    }
                },
                static_cast<const SequenceItem::variant&>(item));
        }
    };
    walk(walk, steps);
    return out;
}

std::vector<ElementId> unhinted_lifelines(
    const std::vector<SequenceItem>& steps, const std::vector<std::string_view>& drawn)
{
    const std::unordered_set<std::string_view> in(drawn.begin(), drawn.end());
    const std::vector<ElementId> participants = sequence_participants(steps);
    // Views into `participants` and the caller's `drawn`, which outlive it.
    std::unordered_set<std::string_view> taken;
    std::vector<ElementId> out;
    out.reserve(drawn.size());
    for (const auto& id : participants) {
        if (in.contains(id) && taken.insert(id).second) {
            out.push_back(id);
        }
    }
    for (std::string_view id : drawn) {
        if (taken.insert(id).second) {
            out.emplace_back(id);
        }
    }
    return out;
}

ViewMembers ViewResolver::members() const
{
    ViewMembers out;
    const std::vector<const Element*> in_scope = selector_candidates();
    const bool neighbours = brings_neighbours();
    NameSet included;
    bool scope_included = false; // once, however many `*` there are
    for (const auto& s : view_.include) {
        if (is_wildcard_selector(s)) {
            if (!std::exchange(scope_included, true)) {
                for (const Element* e : in_scope) {
                    included.insert(e->id);
                }
            }
        } else if (model_.elements.contains(s)) {
            included.insert(s);
        } else if (auto by = parse_kind_selector(s)) {
            bool any = false;
            for (const Element* e : in_scope) {
                if (picks_element(kinds_, *by, *e)) {
                    included.insert(e->id);
                    any = true;
                }
            }
            if (!any) {
                out.idle.push_back({ true, s });
            }
        }
    }
    // The scope's neighbours: outside it, with a relationship to or from anything inside it.
    // The model's strings outlive these views of them.
    std::vector<const Element*> found;
    if (neighbours) {
        included.insert(*view_.scope);
        for_each_neighbour(*view_.scope, [&](const Element& outer) {
            // A port's line reaches its owner, which is drawn with it. A neighbour the view names
            // already still gets its parent's outline (`parents` and `needed` take each once).
            if (const Element* shown = neighbour_shown(*view_.scope, outer)) {
                included.insert(shown->id);
                found.push_back(shown);
            }
            return true;
        });
    }
    // A scenario's view without `include` shows every participant its steps use, unless the view
    // excludes it; with `include`, exactly what it lists, as any view. On the boxes a participant
    // is drawn as any element the view names; a sequence (`scenario`) draws lifelines, not ports.
    const Scenario* viewed = viewed_scenario();
    const Scenario* scenario = drawn_scenario();
    const std::vector<ElementId> participants
        = viewed ? sequence_participants(viewed->steps) : std::vector<ElementId> { };
    if (view_.include.empty()) {
        for (const auto& id : participants) {
            if (model_.elements.contains(id)) {
                included.insert(id);
            }
        }
    }
    std::unordered_set<std::string_view> participant;
    if (scenario) {
        participant.insert(participants.begin(), participants.end());
    }
    // A port is drawn on its owner's edge: one the view names brings its owner (a sequence's
    // lifeline is the owner's, unless a step names the port).
    {
        std::vector<std::string_view> owners, stand_ins;
        for (const auto& id : included) {
            const Element* e = model_.elements.find(id);
            if (!e || !e->parent || included.contains(*e->parent) || !kinds_.is_port(e->kind)) {
                continue;
            }
            if (participant.contains(id)) {
                continue;
            }
            owners.push_back(*e->parent);
            if (scenario) {
                stand_ins.push_back(e->id);
            }
        }
        for (std::string_view id : stand_ins) {
            included.erase(included.find(id));
        }
        for (std::string_view id : owners) {
            if (model_.elements.contains(id)) {
                included.emplace(id);
            }
        }
    }
    // A view that draws an owner draws its ports, unless it excludes them. A sequence draws
    // participants, not ports.
    if (!scenario) {
        std::vector<std::string_view> ports;
        for (const auto& e : model_.elements) {
            if (e.parent && included.contains(*e.parent) && !included.contains(e.id)
                && kinds_.is_port(e.kind)) {
                ports.push_back(e.id);
            }
        }
        for (std::string_view id : ports) {
            included.emplace(id);
        }
    }

    // Each neighbour's parent, one level up, unless it is drawn already.
    std::vector<std::string_view> parents;
    {
        std::unordered_set<std::string_view> listed;
        for (const Element* e : found) {
            if (e->parent && !included.contains(*e->parent) && listed.insert(*e->parent).second) {
                parents.push_back(*e->parent);
            }
        }
    }
    // `exclude` takes from everything the view would hold, the parents too.
    const std::unordered_set<std::string_view> alone
        = view_.exclude.empty() ? std::unordered_set<std::string_view> { } : own_elements();
    Excluding excluding(model_, view_, kinds_, alone, in_scope);
    if (!view_.exclude.empty()) {
        for (const auto& id : included) {
            if (const Element* e = model_.elements.find(id)) {
                excluding.ask(*e);
            }
        }
        for (std::string_view id : parents) {
            if (const Element* e = model_.elements.find(id)) {
                excluding.ask(*e);
            }
        }
        excluding.append_idle_to(out.idle);
        excluding.take_from(included);
    }
    if (!parents.empty()) {
        // A parent is drawn only round a neighbour still shown.
        std::unordered_set<std::string_view> needed;
        for (const Element* e : found) {
            if (e->parent && included.contains(e->id)) {
                needed.insert(*e->parent);
            }
        }
        for (std::string_view p : parents) {
            if (excluding.picked(p) || !needed.contains(p)) {
                continue;
            }
            included.emplace(p);
            out.outlines.emplace(p);
        }
    }
    // A port whose owner the view excludes, or draws only as an outline, has no edge to sit on: it
    // is left out, and its lines go to the owner's nearest drawn ancestor.
    if (!scenario) {
        std::vector<std::string_view> lone;
        for (const auto& id : included) {
            const Element* e = model_.elements.find(id);
            if (!e || !e->parent || !kinds_.is_port(e->kind)) {
                continue;
            }
            if (included.contains(*e->parent) && !out.outlines.contains(*e->parent)) {
                out.ports.emplace(id);
            } else {
                lone.push_back(e->id);
            }
        }
        for (std::string_view id : lone) {
            included.erase(included.find(id));
        }
    } else {
        // A sequence has a lifeline for each participant; a port no step names is not one.
        std::erase_if(included, [&](const std::string& id) {
            const Element* e = model_.elements.find(id);
            return e && e->parent && kinds_.is_port(e->kind) && !participant.contains(id);
        });
    }
    out.shown = std::move(included);
    return out;
}

PortsByOwner ViewResolver::ports_by_owner() const
{
    PortsByOwner out;
    for (const auto& e : model_.elements) {
        if (e.parent && kinds_.is_port(e.kind)) {
            out[*e.parent].push_back(&e);
        }
    }
    return out;
}

std::vector<ViewMembers::Idle> ViewResolver::idle_selectors(
    const std::vector<const Element*>* candidates, const PortsByOwner* ports) const
{
    std::vector<ViewMembers::Idle> out;
    auto by_kind = [](const Selector& s) { return parse_kind_selector(s).has_value(); };
    const bool include_kinds = std::any_of(view_.include.begin(), view_.include.end(), by_kind);
    const bool exclude_kinds = std::any_of(view_.exclude.begin(), view_.exclude.end(), by_kind);
    if (!include_kinds && !exclude_kinds) {
        return out;
    }
    std::vector<const Element*> own;
    if (!candidates) {
        own = selector_candidates();
    }
    const std::vector<const Element*>& in_scope = candidates ? *candidates : own;
    auto none_picks = [&](const KindSelector& by, const std::vector<const Element*>& among) {
        return std::none_of(among.begin(), among.end(),
            [&](const Element* e) { return picks_element(kinds_, by, *e); });
    };
    // An include selector picks from the scope, as `members` has it.
    for (const auto& s : view_.include) {
        if (auto by = parse_kind_selector(s); by && none_picks(*by, in_scope)) {
            out.push_back({ true, s });
        }
    }
    if (!exclude_kinds) {
        return out;
    }
    // An exclude selector takes from what the view holds: what include picks, or in a scenario's
    // view without `include` the participants, and for `**` more, looked at only while some exclude
    // selector has taken nothing.
    std::vector<const Element*> held;
    if (std::any_of(view_.include.begin(), view_.include.end(), is_wildcard_selector)) {
        held = in_scope;
    } else {
        std::vector<KindSelector> include_by;
        for (const auto& s : view_.include) {
            if (auto by = parse_kind_selector(s)) {
                include_by.push_back(std::move(*by));
            }
        }
        if (!include_by.empty()) {
            std::copy_if(
                in_scope.begin(), in_scope.end(), std::back_inserter(held), [&](const Element* e) {
                    return std::any_of(include_by.begin(), include_by.end(),
                        [&](const KindSelector& by) { return picks_element(kinds_, by, *e); });
                });
        }
    }
    auto hold = [&](const ElementId& id) {
        if (const Element* e = model_.elements.find(id)) {
            held.push_back(e);
        }
    };
    std::for_each(view_.include.begin(), view_.include.end(), hold);
    const Scenario* viewed = viewed_scenario();
    const std::vector<ElementId> participants
        = viewed ? sequence_participants(viewed->steps) : std::vector<ElementId> { };
    if (view_.include.empty()) {
        std::for_each(participants.begin(), participants.end(), hold);
    }
    // And the owner of a port it holds without it, as `members` adds it. In a sequence the port
    // stands for its owner, unless a step names it.
    const Scenario* sequence = drawn_scenario();
    if (std::any_of(
            held.begin(), held.end(), [&](const Element* e) { return kinds_.is_port(e->kind); })) {
        std::unordered_set<std::string_view> ids;
        for (const Element* e : held) {
            ids.insert(e->id);
        }
        std::unordered_set<std::string_view> participant;
        if (sequence) {
            participant.insert(participants.begin(), participants.end());
        }
        for (std::size_t i = 0, n = held.size(); i < n; ++i) {
            const Element* e = held[i];
            const Element* owner = e->parent && !ids.contains(*e->parent)
                    && !participant.contains(e->id) && kinds_.is_port(e->kind)
                ? model_.elements.find(*e->parent)
                : nullptr;
            if (owner && sequence) {
                held[i] = owner;
            } else if (owner && ids.insert(owner->id).second) {
                held.push_back(owner);
            }
        }
    }
    const std::unordered_set<std::string_view> alone = own_elements();
    Excluding open(model_, view_, kinds_, alone, in_scope);
    // Each owner's ports, gathered when they are first needed.
    PortsByOwner own_ports;
    auto ports_of = [&](std::string_view owner) -> std::span<const Element* const> {
        if (!ports) {
            own_ports = ports_by_owner();
            ports = &own_ports;
        }
        const auto it = ports->find(owner);
        return it == ports->end() ? std::span<const Element* const> { } : it->second;
    };
    // Asks about `e`, and about its ports, which are drawn with it but in a sequence; false once
    // every selector has taken something.
    auto ask = [&](const Element& e) {
        open.ask(e);
        return open.any_idle();
    };
    // Once for each: many ports, names or neighbours may lead to the same owner.
    std::unordered_set<std::string_view> asked;
    auto ask_with_ports = [&](const Element& e) {
        if (!asked.insert(e.id).second) {
            return true;
        }
        if (!ask(e)) {
            return false;
        }
        if (!sequence) {
            for (const Element* port : ports_of(e.id)) {
                if (!ask(*port)) {
                    return false;
                }
            }
        }
        return true;
    };
    for (const Element* e : held) {
        if (!ask_with_ports(*e)) {
            return out;
        }
    }
    if (open.any_idle() && brings_neighbours()) {
        const ElementId& scope = *view_.scope;
        if (const Element* e = model_.elements.find(scope)) {
            ask_with_ports(*e);
        }
        if (open.any_idle()) {
            for_each_neighbour(scope, [&](const Element& reached) {
                const Element* shown = neighbour_shown(scope, reached);
                if (!shown) {
                    return true;
                }
                const Element& outer = *shown;
                if (!ask_with_ports(outer)) {
                    return false;
                }
                // Its parent is drawn round it, unless the view holds the parent already.
                const Element* parent
                    = outer.parent ? model_.elements.find(*outer.parent) : nullptr;
                return !parent || ask(*parent);
            });
        }
    }
    open.append_idle_to(out);
    return out;
}

std::optional<ElementId> drawn_at(
    const Model& model, const ViewMembers& members, const ElementId& id)
{
    // A model read from JSON may have parents in a cycle: no walk up takes more steps than there
    // are elements.
    const std::size_t max_steps = model.elements.size();
    // Walked by pointer: this runs for both ends of every relationship in the model, in each view.
    const ElementId* cur = &id;
    for (std::size_t step = 0; cur && step <= max_steps; ++step) {
        // A neighbour's parent is only its outline: lines that would reach it are not drawn.
        if (members.shown.contains(*cur)) {
            // Most views have none: the id is not hashed again for them.
            if (!members.outlines.empty() && members.outlines.contains(*cur)) {
                return std::nullopt;
            }
            return *cur;
        }
        const Element* e = model.elements.find(*cur);
        cur = e && e->parent ? &*e->parent : nullptr;
    }
    return std::nullopt;
}

std::vector<DrawnLine> drawn_lines(const Model& model, const ViewMembers& members)
{
    auto parent_of = [&](std::string_view id) -> const ElementId* {
        const Element* e = model.elements.find(id);
        return e && e->parent ? &*e->parent : nullptr;
    };
    // A model read from JSON may have parents in a cycle: no walk up takes more steps than there
    // are elements.
    const std::size_t max_steps = model.elements.size();
    auto is_ancestor = [&](const ElementId& a, const ElementId& b) {
        const ElementId* cur = parent_of(b);
        for (std::size_t step = 0; cur && step <= max_steps; ++step) {
            if (*cur == a) {
                return true;
            }
            cur = parent_of(*cur);
        }
        return false;
    };
    std::vector<DrawnLine> out;
    std::vector<DrawnLine> lifted;
    // Direct relationships first, then implied ones; the first relationship for a pair wins.
    NameSet pairs;
    auto pair_key = [](const ElementId& s, const ElementId& t) { return s + '\0' + t; };
    for (const auto& r : model.relationships) {
        auto source = drawn_at(model, members, r.source.element);
        auto target = drawn_at(model, members, r.target.element);
        if (!source || !target || *source == *target) {
            continue;
        }
        if (*source == r.source.element && *target == r.target.element) {
            pairs.insert(pair_key(*source, *target));
            out.push_back(DrawnLine { &r, std::move(*source), std::move(*target), false });
        } else if (!is_ancestor(*source, *target) && !is_ancestor(*target, *source)) {
            // (An edge between an element and its own ancestor says nothing at this level.)
            lifted.push_back(DrawnLine { &r, std::move(*source), std::move(*target), true });
        }
    }
    for (DrawnLine& line : lifted) {
        if (pairs.insert(pair_key(line.source, line.target)).second) {
            out.push_back(std::move(line));
        }
    }
    return out;
}

Result<ResolvedView> resolve_view(
    const Model& model, std::string_view view_id, const KindBaseResolver& library)
{
    const View* view = model.views.find(view_id);
    if (!view) {
        return fail("View \"", view_id, "\" not found");
    }
    return ViewResolver(model, *view, library).resolve();
}

namespace {

    /// Whether parse_kind_selector reads it, without making the parts.
    bool is_kind_selector(std::string_view s)
    {
        constexpr std::string_view kTag = "tag:";
        if (s.starts_with(kTag)) {
            return true;
        }
        if (!s.starts_with("kind:")) {
            return false;
        }
        const std::size_t space = s.find(' ');
        return space == std::string_view::npos || s.substr(space + 1).starts_with(kTag);
    }

} // namespace

bool has_selectors(const LayoutHint& hint)
{
    if (const auto* align = std::get_if<AlignHint>(&hint)) {
        return std::ranges::any_of(align->elements, is_kind_selector);
    }
    const auto* end = std::get_if<PinEndHint>(&hint);
    return end && std::ranges::any_of(end->elements, is_kind_selector);
}

bool can_line_up(const std::vector<Selector>& elements)
{
    return elements.size() > 1 || (elements.size() == 1 && is_kind_selector(elements.front()));
}

HintNames::HintNames(const Model& model, const KindTable& kinds, const ViewMembers& members,
    const std::vector<LayoutHint>& hints)
    : model_(model)
    , kinds_(kinds)
    , members_(members)
    , hints_(hints)
{
    for (std::size_t i = 0; i < hints.size() && !spent_; ++i) {
        if (!has_selectors(hints[i])) {
            continue;
        }
        if (auto by_name = name(hints[i])) {
            named_.emplace(i, std::move(*by_name));
        }
    }
}

const std::vector<const Element*>* HintNames::picked(const Selector& selector) const
{
    const auto it = picked_.find(selector);
    return it == picked_.end() ? nullptr : &it->second;
}

const LayoutHint* HintNames::named(std::size_t index) const
{
    if (!has_selectors(hints_[index])) {
        return &hints_[index];
    }
    const auto it = named_.find(index);
    return it == named_.end() ? nullptr : &it->second;
}

void HintNames::index()
{
    if (std::exchange(indexed_, true)) {
        return;
    }
    for (const Element& e : model_.elements) {
        if (!members_.shown.contains(e.id) || members_.outlines.contains(e.id)
            || members_.ports.contains(e.id)) {
            continue;
        }
        placed_.push_back(&e);
        for (const std::string& tag : e.tags) {
            auto& tagged = by_tag_[tag];
            if (tagged.empty() || tagged.back() != &e) { // a tag may be given twice
                tagged.push_back(&e);
            }
        }
    }
}

bool HintNames::within_work(std::size_t steps)
{
    spent_ = spent_ || steps > work_;
    work_ -= std::min(steps, work_);
    return !spent_;
}

const std::vector<const Element*>& HintNames::look_for(const Selector& selector)
{
    const auto [kept, fresh] = picked_.try_emplace(selector);
    std::vector<const Element*>& out = kept->second;
    const auto by = fresh ? parse_kind_selector(selector) : std::nullopt;
    if (!by) {
        return out;
    }
    index();
    const auto tagged = by->tag ? by_tag_.find(*by->tag) : by_tag_.end();
    if (by->tag && tagged == by_tag_.end()) {
        return out;
    }
    const auto& among = by->tag ? tagged->second : placed_;
    if (within_work(among.size())) {
        std::ranges::copy_if(among, std::back_inserter(out),
            [&](const Element* e) { return picks_element(kinds_, *by, *e); });
    } else {
        picked_.erase(kept);
        static const std::vector<const Element*> none;
        return none;
    }
    return out;
}

std::optional<LayoutHint> HintNames::name(const LayoutHint& hint)
{
    const auto* align = std::get_if<AlignHint>(&hint);
    const std::vector<Selector>& list
        = align ? align->elements : std::get<PinEndHint>(hint).elements;
    // Views of the model's ids and of the hint's.
    std::vector<std::string_view> ids;
    std::unordered_set<std::string_view> seen, written;
    for (const Selector& s : list) {
        if (!is_kind_selector(s)) {
            written.insert(s);
            if (seen.insert(s).second) {
                ids.push_back(s);
            }
            continue;
        }
        const auto& picks = look_for(s);
        spent_ = spent_ || picks.size() > left_;
        if (spent_) {
            return std::nullopt;
        }
        left_ -= picks.size();
        for (const Element* e : picks) {
            if (seen.insert(e->id).second) {
                ids.push_back(e->id);
            }
        }
    }
    if (align) {
        // A step up looks an id up, which takes as long as the id.
        constexpr std::size_t kIdPart = 16;
        std::size_t steps = 0;
        std::unordered_set<std::string_view> round_written;
        for (std::string_view id : written) {
            const Element* e = model_.elements.find(id);
            // One already there has what is round it there too.
            while (e && e->parent && round_written.insert(*e->parent).second) {
                steps += 1 + e->parent->size() / kIdPart;
                e = model_.elements.find(*e->parent);
            }
        }
        Enclosing in_line(model_, [&](const Element& e) {
            steps += 1 + e.id.size() / kIdPart;
            return seen.contains(e.id) && (written.contains(e.id) || !round_written.contains(e.id));
        });
        std::erase_if(ids, [&](std::string_view id) {
            if (written.contains(id)) {
                return false;
            }
            const Element* e = model_.elements.find(id);
            return round_written.contains(id) || (e && in_line(*e));
        });
        if (!within_work(steps)) {
            return std::nullopt;
        }
    }
    std::vector<Selector> names(ids.begin(), ids.end());
    if (align) {
        return AlignHint { std::move(names), align->axis };
    }
    return PinEndHint { std::move(names), std::get<PinEndHint>(hint).end };
}

ResolvedView ViewResolver::resolve() const
{
    ViewMembers members = this->members();
    const NameSet& included = members.shown;
    const Scenario* scenario = viewed_scenario();
    // A box layout draws the scenario's messages as numbered lines, and no other line.
    const bool on_boxes = scenario && view_.layout.algorithm != "sequence";

    ResolvedView out;
    out.view = view_;
    if (std::ranges::any_of(view_.hints, has_selectors)) {
        out.view.hints.clear();
        const HintNames names(model_, kinds_, members, view_.hints);
        for (std::size_t i = 0; i < view_.hints.size(); ++i) {
            const LayoutHint& written = view_.hints[i];
            if (!has_selectors(written)) {
                out.view.hints.push_back(written);
                continue;
            }
            const LayoutHint* hint = names.named(i);
            const auto* align = hint ? std::get_if<AlignHint>(hint) : nullptr;
            if (hint
                && (align ? can_line_up(align->elements)
                          : !std::get<PinEndHint>(*hint).elements.empty())) {
                out.written_hints.emplace_back(out.view.hints.size(), written);
                out.view.hints.push_back(*hint);
            }
        }
    }
    if (scenario && !on_boxes) {
        out.sequence = scenario->steps;
    }
    out.theme = view_.theme ? view_.theme : model_.theme;
    out.styles = model_.styles;
    out.themes = model_.themes;
    out.kinds = model_.kinds;
    out.libraries = model_.libraries;
    // Only the rules that give a shape are looked at for it, and most documents have none.
    const bool any_shape_rule = std::any_of(model_.styles.begin(), model_.styles.end(),
        [](const StyleRule& r) { return r.style.find("shape"); });
    std::optional<RuleIndex> rules;
    if (any_shape_rule) {
        rules.emplace(model_.styles, kinds_);
    }
    const bool c4 = model_.uses_c4(); // only then can an element be a c4 instance
    InstanceTargets targets;
    for (const auto& e : model_.elements) {
        if (!included.count(e.id)) {
            continue;
        }
        for (const Fact& f : e.facts) {
            if (f.value_kind == FactValueKind::Element) {
                for (const auto& id : f.values) {
                    if (!included.count(id)) {
                        if (const Element* named = model_.elements.find(id)) {
                            out.named_by_facts.emplace(id, named->name);
                        }
                    }
                }
            }
        }
        // Most are drawn as written, and are the model's own. Of the others the view has a copy.
        const Element* instance_of = c4 ? model_.c4_instance_target(e) : nullptr;
        const std::string* shape = rules && !instance_of ? rule_shape(*rules, e) : nullptr;
        // `declared_kinds` is never stored in a model; one that has it is taken as already drawn.
        const DeclaredKind* declared
            = instance_of || !e.declared_kinds.empty() ? nullptr : kinds_.declared(e.kind);
        if (!instance_of && !shape && !declared) {
            out.elements.push_back(model_.elements.get(e.id));
            continue;
        }
        Element added = e;
        if (instance_of) {
            draw_as_its_instance(
                model_, kinds_, rules ? &*rules : nullptr, targets, *instance_of, added);
        }
        if (shape) {
            added.shape = *shape;
        }
        // Elements of a declared kind take what it comes down to.
        if (declared) {
            added.take_compartments(kinds_.compartments(added.kind));
            apply_declared_kind(*declared, added);
        }
        out.elements.push_back(std::move(added));
    }

    out.ports = std::move(members.ports); // only `shown` and `outlines` are read below

    auto visible_ancestor = [&](const ElementId& id) { return drawn_at(model_, members, id); };

    if (on_boxes) {
        // On the boxes, the scenario's messages are the lines (views_dynamic.cpp), and no other.
        out.relationships.append(scenario_message_lines(model_, members, *scenario).lines);
    } else {
        auto lines = drawn_lines(model_, members);
        out.relationships.reserve(lines.size());
        for (auto& line : lines) {
            if (!line.implied) {
                out.relationships.push_back(model_.relationships.get(line.relationship->id));
                continue;
            }
            Relationship lifted = *line.relationship;
            lifted.source = Endpoint { std::move(line.source) };
            lifted.target = Endpoint { std::move(line.target) };
            lifted.implied = true;
            out.relationships.push_back(std::move(lifted));
        }
    }
    // Lines drawn as connectors: the last `connector` for a line wins. A sequence view draws steps,
    // not lines, so it has none, and neither has a scenario on the boxes.
    if (view_.layout.algorithm != "sequence" && !on_boxes) {
        std::vector<const ConnectorHint*> cuts;
        for (const auto& h : view_.hints) {
            if (const auto* c = std::get_if<ConnectorHint>(&h)) {
                auto same = std::find_if(cuts.begin(), cuts.end(),
                    [&](const ConnectorHint* o) { return o->relationship == c->relationship; });
                if (same != cuts.end()) {
                    *same = c;
                } else {
                    cuts.push_back(c);
                }
            }
        }
        for (const ConnectorHint* cut : cuts) {
            // A line that ends on a line is drawn to the middle of that line: it has no end to put
            // a connector at, so it is drawn whole.
            const Relationship* line = model_.relationships.find(cut->relationship);
            if (!line || line->source.relationship || line->target.relationship) {
                continue;
            }
            auto shown = std::ranges::find(out.relationships, cut->relationship, &Relationship::id);
            if (shown != out.relationships.end()) {
                out.connectors.push_back({ *shown, cut->label, true, true });
                out.relationships.erase(shown);
                continue;
            }
            auto source = visible_ancestor(line->source.element);
            auto target = visible_ancestor(line->target.element);
            if (source.has_value() == target.has_value()) {
                continue; // both hidden, or not drawn at all
            }
            // Off-page: the end the view shows, lifted to its visible ancestor as any line's end
            // is.
            Relationship off_page_line = *line;
            if (source && *source != line->source.element) {
                off_page_line.source = Endpoint { *source, std::nullopt };
            }
            if (target && *target != line->target.element) {
                off_page_line.target = Endpoint { *target, std::nullopt };
            }
            off_page_line.implied
                = off_page_line.source != line->source || off_page_line.target != line->target;
            out.connectors.push_back(
                { std::move(off_page_line), cut->label, source.has_value(), target.has_value() });
        }
    }

    // A line on a line (a note on an extend line) is drawn where the line it ends on is, and its
    // other end shows; lines on those, in turn, after them.
    bool any_on_line = false;
    if (!on_boxes) {
        for (const auto& r : model_.relationships) {
            any_on_line = any_on_line || r.source.relationship || r.target.relationship;
        }
    }
    if (any_on_line) {
        NameSet shown;
        for (const auto& r : out.relationships) {
            shown.insert(r.id);
        }
        // A line drawn as connectors is shown too: a line on it ends on its short line.
        for (const auto& c : out.connectors) {
            shown.insert(c.relationship.id);
        }
        for (bool added = true; added;) {
            added = false;
            for (const auto& r : model_.relationships) {
                if (!r.source.relationship && !r.target.relationship) {
                    continue;
                }
                if (shown.count(r.id)) {
                    continue;
                }
                // Only a line whose lines are shown is copied.
                if ((r.source.relationship && !shown.count(*r.source.relationship))
                    || (r.target.relationship && !shown.count(*r.target.relationship))) {
                    continue;
                }
                Relationship copy = r;
                bool ok = true;
                for (Endpoint* end : { &copy.source, &copy.target }) {
                    if (end->relationship) {
                        continue; // shown, as checked above
                    }
                    auto at = visible_ancestor(end->element);
                    if (!at) {
                        ok = false;
                        continue;
                    }
                    if (*at != end->element) {
                        *end = Endpoint { *at };
                        copy.implied = true;
                    }
                }
                if (!ok) {
                    continue;
                }
                shown.insert(r.id);
                out.relationships.push_back(std::move(copy));
                added = true;
            }
        }
    }

    // Lines between c4 instances, drawn from the lines between what they are of.
    add_instance_lines(model_, members, out);

    // In a document drawn with the drawio theme, an item's look is in its blocks and its own style
    // (ImportedLooks): the view draws it as its draw.io style, whatever theme the view picks. Only
    // the document's theme decides: a view's own is colours and fonts for that view.
    if (is_drawio_theme(model_.theme, model_.themes)) {
        // With the rules naming drawn lines.
        ImportedLooks looks(out.styles, model_.kinds, kinds_.library());
        // An item whose look is what it had stays the model's.
        auto restyle = [&](auto& items) {
            for (std::size_t i = 0; i < items.size(); ++i) {
                std::optional<Style> look = looks.look(items[i], items[i].style);
                const std::optional<Style>& own = items[i].style;
                // In their order too, which is the order they are written out in.
                if (look.has_value() != own.has_value()
                    || (look && !std::ranges::equal(*look, *own))) {
                    items.update(i, [&](auto& item) { item.style = std::move(look); });
                }
            }
        };
        restyle(out.elements);
        restyle(out.relationships);
        for (auto& c : out.connectors) {
            c.relationship.style = looks.look(c.relationship, c.relationship.style);
        }
    }

    NameSet used;
    for (const auto& e : out.elements) {
        std::optional<GroupId> g = e.group;
        while (g && !used.count(*g)) {
            used.insert(*g);
            const Group* group = model_.groups.find(*g);
            g = group ? group->parent : std::nullopt;
        }
    }
    auto depth = [&](const Group& g) {
        int d = 0;
        // Groups from JSON may be parents in a cycle too: count no more steps than there are
        // groups.
        for (auto p = g.parent; p && static_cast<std::size_t>(d) <= model_.groups.size(); ++d) {
            const Group* parent = model_.groups.find(*p);
            p = parent ? parent->parent : std::nullopt;
        }
        return d;
    };
    for (const auto& g : model_.groups) {
        if (used.count(g.id)) {
            out.groups.push_back(g);
        }
    }
    std::stable_sort(out.groups.begin(), out.groups.end(),
        [&](const Group& a, const Group& b) { return depth(a) < depth(b); });
    // The end each group of the view's lines shares, over every line of the model in it. Worked out
    // for every group a line is in, deliberately: resolve_view knows no libraries, so it cannot
    // tell which groups are category sets (layout and the renderer do), and lines `in` a group are
    // few.
    std::map<ElementId, std::vector<const Relationship*>, std::less<>> in_group;
    for (const auto& r : out.relationships) {
        for (const auto& g : r.member_of) {
            in_group[g];
        }
    }
    if (!in_group.empty()) {
        for (const auto& r : model_.relationships) {
            for (const auto& g : r.member_of) {
                if (auto it = in_group.find(g); it != in_group.end() && r.line_in(g)) {
                    it->second.push_back(&r);
                }
            }
        }
        for (const auto& [g, lines] : in_group) {
            if (auto end = shared_end(lines)) {
                out.shared_ends.emplace(g, std::move(*end));
            }
        }
    }
    return out;
}

namespace {

    /// The scenarios no view draws, in model order.
    std::vector<const Scenario*> undrawn_scenarios(const Model& model)
    {
        std::vector<const Scenario*> out;
        if (model.scenarios.empty()) {
            return out;
        }
        std::unordered_set<std::string_view> drawn; // the views' strings outlive this call
        for (const auto& v : model.views) {
            if (v.scenario) {
                drawn.insert(*v.scenario);
            }
        }
        for (const auto& s : model.scenarios) {
            if (!drawn.contains(s.id)) {
                out.push_back(&s);
            }
        }
        return out;
    }

    /// `model` with a view for each of `undrawn`, then the default view if it has no views. The
    /// pointers stay valid across a copy of the model: its maps share their values.
    Model add_views(Model&& model, const std::vector<const Scenario*>& undrawn)
    {
        // The scenarios' views come first, so a document that tells one is opened on it.
        OrderedMap<View> views;
        const bool add_default = model.views.empty();
        auto taken = [&](const std::string& id) {
            return views.contains(id) || model.views.contains(id)
                || (add_default && id == kDefaultViewId);
        };
        for (const Scenario* s : undrawn) {
            std::string base = s->id.substr(s->id.rfind('.') + 1); // `shop.checkout` → `checkout`
            std::string id = base;
            for (int n = 2; taken(id); ++n) {
                id = base + "_" + std::to_string(n);
            }
            View v = make_view(id);
            v.include.clear(); // the participants come from the steps
            v.scenario = s->id;
            v.layout.algorithm = v.default_algorithm();
            views.set(id, std::move(v));
        }
        if (add_default) {
            views.set(std::string(kDefaultViewId), make_view(std::string(kDefaultViewId)));
        } else {
            for (const auto& v : model.views) {
                views.set(v.id, model.views.get(v.id));
            }
        }
        model.views = std::move(views);
        return std::move(model);
    }

} // namespace

Model with_default_view(const Model& model)
{
    auto undrawn = undrawn_scenarios(model);
    if (!model.views.empty() && undrawn.empty()) {
        return model;
    }
    return add_views(Model(model), undrawn);
}

Model with_default_view(Model&& model)
{
    auto undrawn = undrawn_scenarios(model);
    if (!model.views.empty() && undrawn.empty()) {
        return std::move(model);
    }
    return add_views(std::move(model), undrawn);
}

} // namespace dd
