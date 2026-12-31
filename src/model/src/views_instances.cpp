// The lines a view draws between the c4 library's instances (see views_instances.hpp).

#include "views_instances.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "views_c4.hpp"

namespace dd {

namespace {

    /// An instance the view draws: its id, and where it is drawn (itself, or a drawn ancestor).
    struct Instance {
        std::string_view id;
        ElementId drawn;
    };

    /// The instances of one element in one environment.
    struct InEnvironment {
        std::string_view environment;
        std::vector<Instance> instances;
    };

    /// A key for a pair of ids, joined by a zero byte, which no id written in the language has. Ids
    /// in a model read from JSON are not checked, so there two pairs could share a key.
    std::string pair_key(std::string_view s, std::string_view t)
    {
        std::string key(s);
        key += '\0';
        key += t;
        return key;
    }

} // namespace

void add_instance_lines(const Model& model, const ViewMembers& members, ResolvedView& out)
{
    // A scenario's view draws its steps; only a document that uses c4 has instances.
    if (out.view.scenario || model.relationships.empty() || !model.uses_c4()) {
        return;
    }
    // A model read from JSON may have parents in a cycle: no walk up takes more steps than there
    // are elements.
    const std::size_t max_steps = model.elements.size();
    C4KindRoots roots(model);
    auto environment_of = [&](const Element& e) -> std::string_view {
        const Element* at = &e;
        for (std::size_t step = 0; at->parent && step <= max_steps; ++step) {
            at = model.elements.find(*at->parent);
            if (!at) {
                break;
            }
            if (roots.is(at->kind, kC4Environment)) {
                return at->id;
            }
        }
        return { };
    };

    // The instances the view draws, by what they are of and then by environment, in model order.
    // The model's strings outlive these views of them.
    std::unordered_map<std::string_view, std::vector<InEnvironment>> by_target;
    for (const auto& e : model.elements) {
        if (!roots.is(e.kind, kC4Instance)) {
            continue;
        }
        const Fact* of = find_fact(e.facts, "of");
        if (!of || of->values.empty()) {
            continue;
        }
        const Element* target = model.elements.find(of->values.back());
        // An instance of an instance is drawn as it is, with no lines of its own.
        if (!target || roots.is(target->kind, kC4Instance)) {
            continue;
        }
        const std::string_view environment = environment_of(e);
        if (environment.empty()) {
            continue;
        }
        std::optional<ElementId> drawn = drawn_at(model, members, e.id);
        if (!drawn) {
            continue;
        }
        std::vector<InEnvironment>& groups = by_target[target->id];
        auto group = std::ranges::find(groups, environment, &InEnvironment::environment);
        if (group == groups.end()) {
            group = groups.insert(groups.end(), InEnvironment { environment, { } });
        }
        group->instances.push_back({ e.id, std::move(*drawn) });
    }
    if (by_target.empty()) {
        return;
    }

    auto parent_of = [&](std::string_view id) -> std::string_view {
        const Element* e = model.elements.find(id);
        return e && e->parent ? std::string_view(*e->parent) : std::string_view();
    };
    // Whether `a` is `b` or holds it (resolve_view's is_ancestor, which is local to it).
    auto holds = [&](std::string_view a, std::string_view b) {
        for (std::size_t step = 0; !b.empty() && step <= max_steps; ++step) {
            if (a == b) {
                return true;
            }
            b = parent_of(b);
        }
        return false;
    };
    // The elements `id` is or is inside, innermost first, that have instances in the view.
    auto with_instances = [&](std::string_view id) {
        std::vector<std::string_view> found;
        for (std::size_t step = 0; !id.empty() && step <= max_steps; ++step) {
            if (by_target.contains(id)) {
                found.push_back(id);
            }
            id = parent_of(id);
        }
        return found;
    };

    // The pairs of boxes the view joins already, and the line ids it uses: one pass over the lines
    // resolve_view drew, so that its call stays one line.
    NameSet pairs, ids;
    for (const auto& r : out.relationships) {
        pairs.insert(pair_key(r.source.element, r.target.element));
        ids.insert(r.id);
    }
    for (const auto& c : out.connectors) {
        pairs.insert(pair_key(c.relationship.source.element, c.relationship.target.element));
        ids.insert(c.relationship.id);
    }
    // The pairs of instances joined by a line between what they are of: every such line is drawn
    // between the two, as every line written between two boxes is.
    NameSet direct;
    // Copies between boxes an instance is drawn at as an ancestor, in the first pass: drawn after
    // it unless a direct copy joins the same two, so that the order of the lines does not matter.
    struct Deferred {
        std::string key;
        Relationship line;
        const Relationship* source; // the model's line it is a copy of
    };
    std::vector<Deferred> deferred;
    NameSet at_ancestors;
    // The blocks that name a line (`style calls { … }`) name its copies too, as rules the view
    // holds for their names: the cascade puts them where it puts the blocks naming any line.
    auto name_copy = [&](const Relationship& r, const std::string& id) {
        const std::size_t count = out.styles.size();
        for (std::size_t i = 0; i < count; ++i) {
            if (out.styles[i].names_by_id() && *out.styles[i].kind == r.id) {
                StyleRule rule = out.styles[i];
                rule.kind = id;
                out.styles.push_back(std::move(rule));
            }
        }
    };

    // Names a copy as a line written between its ends would be (`a->b`, `a->b#2`), unless taken.
    auto push = [&](Relationship line, const Relationship& r) {
        const std::string base = line.source.element + "->" + line.target.element;
        std::string id = base;
        for (int n = 2; ids.contains(id) || model.relationships.contains(id); ++n) {
            id = base + "#" + std::to_string(n);
        }
        ids.insert(id);
        name_copy(r, id);
        line.id = std::move(id);
        out.relationships.push_back(std::move(line));
    };
    // Adds the copies of `r` between the instances of `of_source` and of `of_target` in each
    // environment. Between two instances drawn as themselves, each line between what they are of
    // is drawn; otherwise (`lifted`: `r` is between elements inside those, or an instance is drawn
    // as an ancestor) only the first line between two boxes is, as for any lifted line.
    auto add = [&](const Relationship& r, std::string_view of_source, std::string_view of_target,
                   bool lifted) {
        // A line inside one element says nothing between its instances.
        if (holds(of_source, of_target) || holds(of_target, of_source)) {
            return;
        }
        const auto sources = by_target.find(of_source);
        const auto targets = by_target.find(of_target);
        if (sources == by_target.end() || targets == by_target.end()) {
            return;
        }
        for (const InEnvironment& from : sources->second) {
            auto to
                = std::ranges::find(targets->second, from.environment, &InEnvironment::environment);
            if (to == targets->second.end()) {
                continue;
            }
            for (const Instance& s : from.instances) {
                for (const Instance& t : to->instances) {
                    if (holds(s.drawn, t.drawn) || holds(t.drawn, s.drawn)) {
                        continue;
                    }
                    std::string key = pair_key(s.drawn, t.drawn);
                    if (pairs.contains(key)) {
                        continue;
                    }
                    const bool as_written = !lifted && s.drawn == s.id && t.drawn == t.id;
                    if (!as_written && direct.contains(key)) {
                        continue;
                    }
                    Relationship line = r;
                    line.source = Endpoint { s.drawn };
                    line.target = Endpoint { t.drawn };
                    line.implied = true;
                    line.member_of.clear();
                    if (as_written) {
                        direct.insert(std::move(key));
                    } else if (!lifted) {
                        // The first between two boxes, as for a lifted line.
                        if (!at_ancestors.insert(key).second) {
                            continue;
                        }
                        deferred.push_back({ std::move(key), std::move(line), &r });
                        continue;
                    } else {
                        pairs.insert(std::move(key));
                    }
                    push(std::move(line), r);
                }
            }
        }
    };
    for (const auto& r : model.relationships) {
        if (!r.source.relationship && !r.target.relationship) {
            add(r, r.source.element, r.target.element, false);
        }
    }
    // The instances joined directly are drawn now: a lifted line does not join them again. A copy
    // between ancestors is drawn unless a direct one joins the same two.
    for (auto& [key, line, source] : deferred) {
        if (!direct.contains(key)) {
            push(std::move(line), *source);
            pairs.insert(std::move(key));
        }
    }
    for (const auto& key : direct) {
        pairs.insert(key);
    }
    // Each pair of elements a line is lifted between is worked out once: a later line between
    // elements inside the same two adds nothing, whatever it is.
    NameSet joined;
    for (const auto& r : model.relationships) {
        if (r.source.relationship || r.target.relationship) {
            continue;
        }
        const auto sources = with_instances(r.source.element);
        if (sources.empty()) {
            continue;
        }
        const auto targets = with_instances(r.target.element);
        for (std::string_view s : sources) {
            for (std::string_view t : targets) {
                if ((s != r.source.element || t != r.target.element)
                    && joined.insert(pair_key(s, t)).second) {
                    add(r, s, t, true);
                }
            }
        }
    }
}

} // namespace dd
