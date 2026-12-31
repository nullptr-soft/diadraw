// Making a `group` block of a selection, dissolving one and changing its name: the operations, with
// the ids and the order that follow from the text.

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/editor/editor.hpp"

#include "group_ids.hpp"

namespace dd::editor {

namespace {

    using detail::GroupIds;

    /// What a declaration is directly in: an element's body, or a `model` block, and a `group` in
    /// it.
    struct Place {
        std::optional<ElementId> container;
        std::optional<GroupId> group;
        bool operator==(const Place&) const = default;
    };

    /// Finds what the elements and groups of a text are in.
    class Places {
    public:
        explicit Places(const Model& model)
            : model_(model)
        {
            for (const auto& item : GroupIds(model).items) {
                if (auto container = item.container()) {
                    containers_.emplace(item.id, std::move(*container));
                }
            }
        }
        [[nodiscard]] static Place of(const Element& e) { return { e.parent, e.group }; }
        [[nodiscard]] Place of(const Group& g) const
        {
            const auto in = containers_.find(g.id);
            return { in == containers_.end() ? std::nullopt : std::optional(in->second), g.parent };
        }
        /// Whether what is at `place` goes along with one of these elements or groups.
        template <class Ids>
        [[nodiscard]] bool within(Place place, const Ids& elements, const Ids& groups) const
        {
            while (true) {
                for (std::optional<GroupId> g = place.group; g;) {
                    if (groups.contains(*g)) {
                        return true;
                    }
                    const Group* found = model_.groups.find(*g);
                    g = found ? found->parent : std::nullopt;
                }
                const Element* container
                    = place.container ? model_.elements.find(*place.container) : nullptr;
                if (!container) {
                    return false;
                }
                if (elements.contains(container->id)) {
                    return true;
                }
                place = of(*container);
            }
        }

    private:
        const Model& model_;
        std::unordered_map<GroupId, ElementId> containers_; ///< of the groups in an element's body
    };

    /// The selected elements and groups that are in no other that is selected, in the model's
    /// order.
    struct Chosen {
        std::vector<const Element*> elements;
        std::vector<const Group*> groups;
    };

    /// What `selection` holds of `model`, without what goes along with something else in it.
    Chosen chosen_of(const Model& model, const Places& places, const Selection& selection)
    {
        const std::unordered_set<std::string> elements(
            selection.elements.begin(), selection.elements.end());
        const std::unordered_set<std::string> groups(
            selection.groups.begin(), selection.groups.end());
        Chosen out;
        for (const Element& e : model.elements) {
            if (elements.contains(e.id) && !places.within(Places::of(e), elements, groups)) {
                out.elements.push_back(&e);
            }
        }
        for (const Group& g : model.groups) {
            if (groups.contains(g.id) && !places.within(places.of(g), elements, groups)) {
                out.groups.push_back(&g);
            }
        }
        return out;
    }

    /// Why two selected items cannot be in one group.
    Error apart(const std::string& a, const Place& in_a, const std::string& b, const Place& in_b)
    {
        if (in_a.container != in_b.container) {
            return Error { "\"" + a + "\" and \"" + b
                + "\" are not in the same container: a group holds elements of one" };
        }
        return Error { "\"" + a + "\" and \"" + b
            + "\" are not in the same group: ungroup them first, or select elements of one group" };
    }

    /// The order of declarations once those at `moved` stand where the first of them is.
    class Gathered {
    public:
        /// `moved` in source order.
        explicit Gathered(std::vector<dsl::Span> moved)
            : moved_(std::move(moved))
        {
        }
        /// Adds the next item of the model's order, declared at `at` unless this text does not.
        void add(const std::string& id, const std::optional<dsl::Span>& at)
        {
            if (!at) {
                (after_.empty() ? before_ : after_).push_back(id);
                return;
            }
            const auto next = std::ranges::upper_bound(moved_, at->from, { }, &dsl::Span::from);
            if (next == moved_.begin()) {
                before_.push_back(id);
            } else {
                (at->to <= std::prev(next)->to ? in_ : after_).push_back(id);
            }
        }
        /// The items in the new order, with `made` in front of those that moved when there is one.
        [[nodiscard]] std::vector<std::string> order(std::string_view made = { }) const
        {
            std::vector<std::string> out = before_;
            if (!made.empty()) {
                out.emplace_back(made);
            }
            out.insert(out.end(), in_.begin(), in_.end());
            out.insert(out.end(), after_.begin(), after_.end());
            return out;
        }

    private:
        std::vector<dsl::Span> moved_;
        std::vector<std::string> before_, in_, after_;
    };

    /// Where `sources`, one map of a source map, has the declaration of `id`.
    template <class Sources>
    std::optional<dsl::Span> declared(const Sources& sources, const std::string& id)
    {
        const auto it = sources.find(id);
        return it == sources.end() ? std::nullopt : std::optional(it->second.decl);
    }

} // namespace

Result<GroupChange> group_operation(
    const dsl::ParseResult& parsed, const Selection& selection, std::string_view name)
{
    if (trim(name).empty()) {
        return Error { "A group needs a title" };
    }
    const Model& model = parsed.model;
    const dsl::SourceMap& map = parsed.source_map;
    const Places places(model);
    const Chosen chosen = chosen_of(model, places, selection);
    if (chosen.elements.empty() && chosen.groups.empty()) {
        return Error { "Select one or more elements to group them" };
    }
    // All in one body, which the block is then in.
    const std::string& first
        = chosen.elements.empty() ? chosen.groups.front()->name : chosen.elements.front()->name;
    const Place place = chosen.elements.empty() ? places.of(*chosen.groups.front())
                                                : Places::of(*chosen.elements.front());
    op::GroupElements op;
    std::vector<dsl::Span> moved;
    bool all_here = true; // and not in an imported file, which update_source refuses
    auto take = [&](const std::optional<dsl::Span>& at) {
        if (at) {
            moved.push_back(*at);
        } else {
            all_here = false;
        }
    };
    for (const Element* e : chosen.elements) {
        if (Places::of(*e) != place) {
            return apart(first, place, e->name, Places::of(*e));
        }
        op.elements.push_back(e->id);
        take(declared(map.elements, e->id));
    }
    for (const Group* g : chosen.groups) {
        if (places.of(*g) != place) {
            return apart(first, place, g->name, places.of(*g));
        }
        op.nested.push_back(g->id);
        take(declared(map.groups, g->id));
    }
    std::ranges::sort(moved, { }, &dsl::Span::from);
    if (!all_here) {
        moved.clear();
    }

    // The declarations go where the first of them is, so what they hold comes earlier in the
    // model's order, and what the order numbers changes.
    Gathered elements(moved), lines(moved), groups(moved);
    for (const Element& e : model.elements) {
        elements.add(e.id, declared(map.elements, e.id));
    }
    for (const Relationship& r : model.relationships) {
        lines.add(r.id, declared(map.relationships, r.id));
    }
    for (const Group& g : model.groups) {
        groups.add(g.id, declared(map.groups, g.id));
    }
    if (auto order = elements.order(); order != model.elements.keys()) {
        op.order.elements = std::move(order);
    }
    if (const auto order = lines.order(); order != model.relationships.keys()) {
        std::vector<const Relationship*> ordered;
        ordered.reserve(order.size());
        for (const RelationshipId& id : order) {
            ordered.push_back(model.relationships.find(id));
        }
        op.relationships
            = detail::renamed_lines(map, ordered, [](const Endpoint& end) { return end; });
        for (const RelationshipId& id : order) {
            const auto now = op.relationships.find(id);
            op.order.lines.push_back(now == op.relationships.end() ? id : now->second);
        }
    }

    GroupIds ids(model);
    std::unordered_map<GroupId, GroupIds::Item> was;
    for (auto& item : std::exchange(ids.items, { })) {
        GroupId id = item.id; // before the move: argument order is unspecified
        was.emplace(std::move(id), std::move(item));
    }
    std::string path;
    if (place.container) {
        path = *place.container + "/";
        std::ranges::replace(path, '.', '/');
    }
    // Stands for the id of the new group: any that no other has.
    GroupId made = "\n";
    while (model.groups.contains(made)) {
        made += '\n';
    }
    const std::unordered_set<GroupId> nested(op.nested.begin(), op.nested.end());
    for (const GroupId& id : groups.order(made)) {
        if (id == made) {
            ids.items.push_back({ id, std::string(name), place.group, path });
            continue;
        }
        ids.items.push_back(std::move(was.at(id)));
        if (nested.contains(id)) {
            ids.items.back().parent = made;
        }
    }
    const bool last = ids.items.back().id == made;
    const auto now = ids.after();
    op.group = { now.at(made), std::string(name),
        place.group ? std::optional(now.at(*place.group)) : std::nullopt, std::nullopt };
    op.groups = ids.renames();
    op.groups.erase(made);
    if (!last) {
        for (const auto& item : ids.items) {
            op.order.groups.push_back(now.at(item.id));
        }
    }
    GroupId id = op.group.id;
    return GroupChange { std::move(id), std::move(op) };
}

Result<Operation> ungroup_operation(const dsl::ParseResult& parsed, const Selection& selection)
{
    const std::unordered_set<std::string> chosen(selection.groups.begin(), selection.groups.end());
    std::vector<std::pair<dsl::Span, GroupId>> blocks;
    for (const Group& g : parsed.model.groups) {
        if (chosen.contains(g.id)) {
            // One of an imported file has no place here: update_source refuses it.
            const auto at = declared(parsed.source_map.groups, g.id);
            blocks.emplace_back(at.value_or(dsl::Span { }), g.id);
        }
    }
    if (blocks.empty()) {
        return Error { "Select a group to dissolve it" };
    }
    // The outer blocks first, all of them in one step, and then those in them, also in an element's
    // body there: the text is changed in place where no block of a step is in another.
    std::ranges::stable_sort(blocks, { }, [](const auto& block) { return block.first.from; });
    std::vector<std::vector<GroupId>> levels;
    std::vector<std::uint32_t> round; // where each of the blocks round this one ends
    for (auto& [at, id] : blocks) {
        while (!round.empty() && round.back() <= at.from) {
            round.pop_back();
        }
        levels.resize(std::max(levels.size(), round.size() + 1));
        levels[round.size()].push_back(std::move(id));
        round.push_back(at.to);
    }
    GroupIds ids(parsed.model);
    std::vector<Operation> steps;
    std::map<GroupId, GroupId> now; // each group's id after the steps so far
    for (const auto& item : ids.items) {
        now.emplace(item.id, item.id);
    }
    for (const std::vector<GroupId>& level : levels) {
        op::Ungroup step;
        for (const GroupId& id : level) {
            step.ids.push_back(now.at(id));
            now.erase(id);
        }
        std::unordered_map<GroupId, std::optional<GroupId>> gone; // and the group each was in
        const std::unordered_set<GroupId> goes(level.begin(), level.end());
        for (auto& item : ids.items) {
            if (goes.contains(item.id)) {
                gone.emplace(item.id, item.parent);
            } else if (const auto in = item.parent ? gone.find(*item.parent) : gone.end();
                in != gone.end()) {
                item.parent = in->second;
            }
        }
        std::erase_if(ids.items, [&](const auto& item) { return gone.contains(item.id); });
        for (auto& [from, to] : ids.after()) {
            GroupId& was = now.at(from);
            if (was != to) {
                step.groups.emplace(std::exchange(was, to), to);
            }
        }
        steps.emplace_back(std::move(step));
    }
    return steps.size() == 1 ? std::move(steps.front())
                             : Operation { op::Batch { std::move(steps) } };
}

Result<std::optional<GroupChange>> rename_group_operation(
    const dsl::ParseResult& parsed, const GroupId& id, std::string_view name)
{
    GroupIds ids(parsed.model);
    const auto group = std::ranges::find(ids.items, id, &GroupIds::Item::id);
    if (group == ids.items.end()) {
        return Error { "Group \"" + id + "\" not found" };
    }
    if (group->name == name) {
        return std::optional<GroupChange> { };
    }
    if (trim(name).empty()) {
        return Error { "A group needs a title" };
    }
    group->name = name;
    op::RenameGroup op { id, std::string(name), ids.renames() };
    const auto now = op.groups.find(id);
    GroupId after = now == op.groups.end() ? id : now->second;
    return std::optional<GroupChange> { GroupChange { std::move(after), std::move(op) } };
}

} // namespace dd::editor
