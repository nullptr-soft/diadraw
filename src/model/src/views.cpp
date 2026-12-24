#include "diadraw/model/views.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <span>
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

    /// Whether a kind or tag selector picks an element, each element kind's lineage worked out
    /// once.
    class Picker {
    public:
        Picker(const Model& model, const KindBaseResolver& library)
            : model_(model)
            , library_(library)
        {
        }

        [[nodiscard]] bool operator()(const KindSelector& by, const Element& e)
        {
            if (!by.kind) {
                return by.matches(e);
            }
            auto it = lineages_.find(e.kind);
            if (it == lineages_.end()) {
                it = lineages_.emplace(e.kind, kind_lineage(model_.kinds, e.kind, library_)).first;
            }
            return by.matches(e, it->second);
        }

    private:
        const Model& model_;
        const KindBaseResolver& library_;
        std::unordered_map<std::string, std::vector<std::string>, StringHash, std::equal_to<>>
            lineages_;
    };

} // namespace

bool KindCheck::operator()(const Element& e)
{
    auto it = kinds_.find(e.kind);
    if (it == kinds_.end()) {
        const auto lineage = kind_lineage(model_.kinds, e.kind, library_);
        it = kinds_.emplace(e.kind, std::any_of(lineage.begin(), lineage.end(), std::ref(test_)))
                 .first;
    }
    return it->second;
}

std::vector<const Element*> ViewResolver::selector_candidates() const
{
    std::vector<const Element*> out;
    if (view_.scope) {
        for (const auto& e : model_.elements) {
            if (e.parent && *e.parent == *view_.scope
                && !is_port_kind(model_.kinds, e.kind, library_)) {
                out.push_back(&e);
            }
        }
        return out;
    }
    out.reserve(model_.elements.size());
    if (!library_.closed) {
        for (const auto& e : model_.elements) {
            out.push_back(&e);
        }
        return out;
    }
    KindCheck closed(
        model_, library_, [this](const std::string& kind) { return library_.is_closed(kind); });
    // Most documents have no closed element, and then nothing is hidden; this costs one lookup per
    // element, each kind's answer kept.
    if (std::none_of(model_.elements.begin(), model_.elements.end(),
            [&](const Element& e) { return closed(e); })) {
        for (const auto& e : model_.elements) {
            out.push_back(&e);
        }
        return out;
    }
    // Whether an element is inside a closed one, by id; the model's strings outlive it. A model
    // read from JSON may have parents in a cycle, so no walk up takes more steps than there are
    // elements.
    std::unordered_map<std::string_view, bool> hidden;
    hidden.reserve(model_.elements.size());
    const std::size_t max_steps = model_.elements.size();
    // Walks up from `e` without recursing, and keeps the answer for every element on the way.
    std::vector<std::string_view> path;
    auto inside_closed = [&](const Element& e) {
        path.clear();
        bool result = false;
        const Element* at = &e;
        for (std::size_t step = 0; at->parent && step <= max_steps; ++step) {
            if (auto known = hidden.find(at->id); known != hidden.end()) {
                result = known->second;
                break;
            }
            path.push_back(at->id);
            const Element* parent = model_.elements.find(*at->parent);
            if (!parent) {
                break;
            }
            if (closed(*parent)) {
                result = true;
                break;
            }
            at = parent;
        }
        for (std::string_view id : path) {
            hidden.emplace(id, result);
        }
        return result;
    };
    for (const auto& e : model_.elements) {
        if (!inside_closed(e)) {
            out.push_back(&e);
        }
    }
    return out;
}

const Element* ViewResolver::neighbour_shown(const ElementId& scope, const Element& e) const
{
    if (!e.parent || !is_port_kind(model_.kinds, e.kind, library_)) {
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

const KindBaseResolver& ViewResolver::no_library()
{
    static const KindBaseResolver none;
    return none;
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

void drop_orphan_constraints(
    std::vector<SequenceItem>& steps, const std::set<std::string, std::less<>>& names)
{
    std::erase_if(steps, [&](const SequenceItem& item) {
        if (const auto* t = std::get_if<SequenceTime>(&item)) {
            return !names.contains(t->message);
        }
        if (const auto* d = std::get_if<SequenceDuration>(&item)) {
            return !names.contains(d->from) || !names.contains(d->to);
        }
        if (const auto* o = std::get_if<SequenceOrder>(&item)) {
            return !names.contains(o->before) || !names.contains(o->after);
        }
        return false;
    });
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
    Picker picks(model_, library_);
    // `candidates` are the elements a kind or tag selector picks from.
    auto expand = [&](const std::vector<Selector>& selectors, bool include, const auto& candidates,
                      NameSet& into) {
        for (const auto& s : selectors) {
            if (is_wildcard_selector(s)) {
                for (const Element* e : in_scope) {
                    into.insert(e->id);
                }
            } else if (model_.elements.contains(s)) {
                into.insert(s);
            } else if (auto by = parse_kind_selector(s)) {
                bool any = false;
                for (const Element* e : candidates) {
                    if (picks(*by, *e)) {
                        into.insert(e->id);
                        any = true;
                    }
                }
                if (!any) {
                    out.idle.push_back({ include, s });
                }
            }
        }
    };

    NameSet included;
    expand(view_.include, true, in_scope, included);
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
            if (!e || !e->parent || included.contains(*e->parent)
                || !is_port_kind(model_.kinds, e->kind, library_)) {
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
                && is_port_kind(model_.kinds, e.kind, library_)) {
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
    NameSet excluded;
    if (!view_.exclude.empty()) {
        std::vector<const Element*> held;
        held.reserve(included.size() + parents.size());
        for (const auto& id : included) {
            if (const Element* e = model_.elements.find(id)) {
                held.push_back(e);
            }
        }
        for (std::string_view id : parents) {
            if (const Element* e = model_.elements.find(id)) {
                held.push_back(e);
            }
        }
        expand(view_.exclude, false, held, excluded);
    }
    for (const auto& id : excluded) {
        included.erase(id);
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
            if (excluded.contains(p) || !needed.contains(p)) {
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
            if (!e || !e->parent || !is_port_kind(model_.kinds, e->kind, library_)) {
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
            return e && e->parent && is_port_kind(model_.kinds, e->kind, library_)
                && !participant.contains(id);
        });
    }
    out.shown = std::move(included);
    return out;
}

std::vector<ViewMembers::Idle> ViewResolver::idle_selectors(
    const std::vector<const Element*>* candidates) const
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
    Picker picks(model_, library_);
    auto none_picks = [&](const KindSelector& by, const std::vector<const Element*>& among) {
        return std::none_of(
            among.begin(), among.end(), [&](const Element* e) { return picks(by, *e); });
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
    // An exclude selector picks from what the view holds: what include picks, and, for `**` or a
    // scenario's view without `include`, more, looked at only while some exclude selector has
    // picked nothing.
    std::vector<std::optional<KindSelector>> include_by;
    include_by.reserve(view_.include.size());
    for (const auto& s : view_.include) {
        include_by.push_back(parse_kind_selector(s));
    }
    std::vector<const Element*> held;
    for (const Element* e : in_scope) {
        for (std::size_t i = 0; i < view_.include.size(); ++i) {
            const Selector& s = view_.include[i];
            if (is_wildcard_selector(s) || s == e->id
                || (include_by[i] && picks(*include_by[i], *e))) {
                held.push_back(e);
                break;
            }
        }
    }
    for (const auto& s : view_.include) {
        if (const Element* e = model_.elements.find(s)) {
            held.push_back(e);
        }
    }
    // And the owners of the ports it names, and the ports of what it holds, as `members` adds
    // them.
    if (!held.empty()) {
        const std::size_t named = held.size();
        for (std::size_t i = 0; i < named; ++i) {
            if (held[i]->parent && is_port_kind(model_.kinds, held[i]->kind, library_)) {
                if (const Element* owner = model_.elements.find(*held[i]->parent)) {
                    held.push_back(owner);
                }
            }
        }
    }
    if (!drawn_scenario() && !held.empty()) {
        std::unordered_set<std::string_view> owners;
        for (const Element* e : held) {
            owners.insert(e->id);
        }
        for (const auto& e : model_.elements) {
            if (e.parent && owners.contains(*e.parent)
                && is_port_kind(model_.kinds, e.kind, library_)) {
                held.push_back(&e);
            }
        }
    }
    struct Open {
        const Selector* selector;
        KindSelector by;
    };
    std::vector<Open> open;
    for (const auto& s : view_.exclude) {
        if (auto by = parse_kind_selector(s); by && none_picks(*by, held)) {
            open.push_back({ &s, std::move(*by) });
        }
    }
    // Each owner's ports, gathered when a neighbour first needs them.
    std::optional<std::unordered_map<std::string_view, std::vector<const Element*>>> by_owner;
    auto ports_of = [&](std::string_view owner) -> const std::vector<const Element*>& {
        if (!by_owner) {
            by_owner.emplace();
            for (const auto& e : model_.elements) {
                if (e.parent && is_port_kind(model_.kinds, e.kind, library_)) {
                    (*by_owner)[*e.parent].push_back(&e);
                }
            }
        }
        static const std::vector<const Element*> kNone;
        auto it = by_owner->find(owner);
        return it == by_owner->end() ? kNone : it->second;
    };
    // Closes the selectors that pick `e`; false once none is left open.
    auto close = [&](const Element& e) {
        std::erase_if(open, [&](const Open& o) { return picks(o.by, e); });
        return !open.empty();
    };
    if (!open.empty() && brings_neighbours()) {
        const ElementId& scope = *view_.scope;
        if (const Element* e = model_.elements.find(scope)) {
            close(*e);
            // It is drawn with its ports.
            for (const Element* port : ports_of(e->id)) {
                if (!close(*port)) {
                    break;
                }
            }
        }
        if (!open.empty()) {
            for_each_neighbour(scope, [&](const Element& reached) {
                const Element* shown = neighbour_shown(scope, reached);
                if (!shown) {
                    return true;
                }
                const Element& outer = *shown;
                if (!close(outer)) {
                    return false;
                }
                // It is drawn with its ports.
                for (const Element* port : ports_of(outer.id)) {
                    if (!close(*port)) {
                        return false;
                    }
                }
                // Its parent is drawn round it, unless the view holds the parent already.
                const Element* parent
                    = outer.parent ? model_.elements.find(*outer.parent) : nullptr;
                return !parent || close(*parent);
            });
        }
    }
    if (!open.empty() && view_.include.empty()) {
        if (const Scenario* scenario = viewed_scenario()) {
            for (const auto& id : sequence_participants(scenario->steps)) {
                if (const Element* e = model_.elements.find(id); e && !close(*e)) {
                    break;
                }
            }
        }
    }
    std::vector<ViewMembers::Idle> excludes;
    for (const auto& o : open) {
        excludes.push_back({ false, *o.selector });
    }
    out.insert(out.end(), std::make_move_iterator(excludes.begin()),
        std::make_move_iterator(excludes.end()));
    return out;
}

std::optional<ElementId> drawn_at(
    const Model& model, const ViewMembers& members, const ElementId& id)
{
    // A model read from JSON may have parents in a cycle: no walk up takes more steps than there
    // are elements.
    const std::size_t max_steps = model.elements.size();
    std::optional<ElementId> cur = id;
    for (std::size_t step = 0; cur && step <= max_steps; ++step) {
        // A neighbour's parent is only its outline: lines that would reach it are not drawn.
        if (members.shown.count(*cur)) {
            return !members.outlines.empty() && members.outlines.contains(*cur) ? std::nullopt
                                                                                : cur;
        }
        const Element* e = model.elements.find(*cur);
        cur = e ? e->parent : std::nullopt;
    }
    return std::nullopt;
}

std::vector<DrawnLine> drawn_lines(const Model& model, const ViewMembers& members)
{
    auto parent_of = [&](std::string_view id) -> const std::optional<ElementId>* {
        const Element* e = model.elements.find(id);
        return e ? &e->parent : nullptr;
    };
    // A model read from JSON may have parents in a cycle: no walk up takes more steps than there
    // are elements.
    const std::size_t max_steps = model.elements.size();
    auto is_ancestor = [&](const ElementId& a, const ElementId& b) {
        const auto* p = parent_of(b);
        std::optional<ElementId> cur = p ? *p : std::nullopt;
        for (std::size_t step = 0; cur && step <= max_steps; ++step) {
            if (*cur == a) {
                return true;
            }
            p = parent_of(*cur);
            cur = p ? *p : std::nullopt;
        }
        return false;
    };
    std::vector<DrawnLine> out;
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
        }
    }
    for (const auto& r : model.relationships) {
        auto source = drawn_at(model, members, r.source.element);
        auto target = drawn_at(model, members, r.target.element);
        if (!source || !target || *source == *target) {
            continue;
        }
        if (*source == r.source.element && *target == r.target.element) {
            continue;
        }
        // An edge between an element and its own ancestor says nothing at this level.
        if (is_ancestor(*source, *target) || is_ancestor(*target, *source)) {
            continue;
        }
        auto key = pair_key(*source, *target);
        if (pairs.count(key)) {
            continue;
        }
        pairs.insert(std::move(key));
        out.push_back(DrawnLine { &r, std::move(*source), std::move(*target), true });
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

ResolvedView ViewResolver::resolve() const
{
    ViewMembers members = this->members();
    const NameSet& included = members.shown;
    const Scenario* scenario = viewed_scenario();
    // A box layout draws the scenario's messages as numbered lines, and no other line.
    const bool on_boxes = scenario && view_.layout.algorithm != "sequence";

    ResolvedView out;
    out.view = view_;
    if (scenario && !on_boxes) {
        out.sequence = scenario->steps;
    }
    out.theme = view_.theme ? view_.theme : model_.theme;
    out.styles = model_.styles;
    out.themes = model_.themes;
    out.kinds = model_.kinds;
    out.libraries = model_.libraries;
    // Elements of a declared kind take what it comes down to, worked out once per kind.
    struct Drawn {
        std::vector<std::string> declared_kinds;
        std::string kind;
        std::optional<std::string> shape;
        std::vector<std::string> compartments; // the order the declared kinds give them
    };
    std::unordered_map<std::string, Drawn, StringHash, std::equal_to<>> drawn;
    // Only the rules that give a shape are looked at for it, and most documents have none.
    const bool any_shape_rule = std::any_of(model_.styles.begin(), model_.styles.end(),
        [](const StyleRule& r) { return r.style.find("shape"); });
    std::optional<RuleIndex> rules;
    if (any_shape_rule) {
        rules.emplace(model_.styles, model_.kinds, library_);
    }
    const bool c4 = model_.uses_c4(); // only then can an element be a c4 instance
    InstanceTargets targets;
    for (const auto& e : model_.elements) {
        if (!included.count(e.id)) {
            continue;
        }
        Element& added = out.elements.emplace_back(e);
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
        if (c4 && draw_as_its_instance(model_, rules ? &*rules : nullptr, targets, added)) {
            continue;
        }
        if (rules) {
            apply_rule_shape(*rules, added);
        }
        if (model_.kinds.empty() || !added.declared_kinds.empty()) {
            continue;
        }
        auto it = drawn.find(added.kind);
        if (it == drawn.end()) {
            Element bare;
            bare.kind = added.kind;
            apply_declared_kind(model_.kinds, bare);
            std::vector<std::string> order = declared_compartments(model_.kinds, added.kind);
            it = drawn
                     .emplace(added.kind,
                         Drawn { std::move(bare.declared_kinds), std::move(bare.kind),
                             std::move(bare.shape), std::move(order) })
                     .first;
        }
        if (it->second.declared_kinds.empty()) {
            continue; // not a declared kind
        }
        added.declared_kinds = it->second.declared_kinds;
        added.kind = it->second.kind;
        if (!added.shape) {
            added.shape = it->second.shape;
        }
        added.order_compartments(it->second.compartments);
    }

    out.ports = std::move(members.ports); // only `shown` and `outlines` are read below

    auto visible_ancestor = [&](const ElementId& id) { return drawn_at(model_, members, id); };

    if (on_boxes) {
        // On the boxes, the scenario's messages are the lines (views_dynamic.cpp), and no other.
        out.relationships = scenario_message_lines(model_, members, *scenario).lines;
    } else {
        auto lines = drawn_lines(model_, members);
        out.relationships.reserve(lines.size());
        for (auto& line : lines) {
            if (!line.implied) {
                out.relationships.push_back(*line.relationship);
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
            auto shown = std::find_if(out.relationships.begin(), out.relationships.end(),
                [&](const Relationship& r) { return r.id == cut->relationship; });
            if (shown != out.relationships.end()) {
                out.connectors.push_back({ std::move(*shown), cut->label, true, true });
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

    // An imported item's look is in its blocks and its own style (ImportedLooks): the view draws
    // it as its draw.io style. A view with no imported item pays one pass over its items.
    auto imported = [](const auto& item) { return keeps_inline_look(item.properties); };
    if (std::any_of(out.elements.begin(), out.elements.end(), imported)
        || std::any_of(out.relationships.begin(), out.relationships.end(), imported)
        || std::any_of(
            out.connectors.begin(), out.connectors.end(), [](const ResolvedConnector& c) {
                return keeps_inline_look(c.relationship.properties);
            })) {
        // With the rules naming drawn lines.
        ImportedLooks looks(out.styles, model_.kinds, library_);
        // The own style is taken out first: the call reads the item's other members.
        for (auto& e : out.elements) {
            if (imported(e)) {
                std::optional<Style> own = std::move(e.style);
                e.style = looks.look(e, std::move(own));
            }
        }
        auto line = [&](Relationship& r) {
            if (!imported(r)) {
                return;
            }
            std::optional<Style> own = std::move(r.style);
            r.style = looks.look(r, std::move(own));
        };
        for (auto& r : out.relationships) {
            line(r);
        }
        for (auto& c : out.connectors) {
            line(c.relationship);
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
            v.layout.algorithm = "sequence";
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
