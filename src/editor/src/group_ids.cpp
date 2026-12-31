#include "group_ids.hpp"

#include <algorithm>
#include <set>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "diadraw/dsl/print.hpp"

namespace dd::editor::detail {

namespace {

    /// The path in front of a group's name in the id of one in no other group: the id less its `#n`
    /// and the name it ends with.
    std::string path_of(const Group& group)
    {
        std::string_view id = group.id;
        auto ends_with_name = [&] {
            return id.ends_with(group.name)
                && (id.size() == group.name.size() || id[id.size() - group.name.size() - 1] == '/');
        };
        if (!ends_with_name()) {
            id = id.substr(0, id.rfind('#'));
        }
        return ends_with_name() ? std::string(id.substr(0, id.size() - group.name.size()))
                                : std::string();
    }

} // namespace

GroupIds::GroupIds(const Model& model)
{
    items.reserve(model.groups.size());
    std::unordered_map<std::string_view, std::size_t> at;
    for (const Group& g : model.groups) {
        const auto outer = g.parent ? at.find(*g.parent) : at.end();
        at.emplace(g.id, items.size());
        items.push_back(
            { g.id, g.name, g.parent, outer == at.end() ? path_of(g) : items[outer->second].path });
    }
}

std::optional<ElementId> GroupIds::Item::container() const
{
    if (path.empty()) {
        return std::nullopt;
    }
    ElementId element = path.substr(0, path.size() - 1); // without the last `/`
    std::ranges::replace(element, '/', '.');
    return element;
}

std::map<GroupId, GroupId> GroupIds::after() const
{
    std::map<GroupId, GroupId> out;
    std::set<GroupId> taken;
    std::unordered_map<GroupId, int> last; // the last number given to a repeated id
    for (const Item& item : items) {
        const auto outer = item.parent ? out.find(*item.parent) : out.end();
        const std::string base
            = (item.parent ? (outer == out.end() ? *item.parent : outer->second) + "/" : item.path)
            + item.name;
        std::string id = base;
        if (taken.contains(id)) {
            int& n = last.try_emplace(base, 1).first->second;
            do {
                id = base + "#" + std::to_string(++n);
            } while (taken.contains(id));
        }
        taken.insert(id);
        out.emplace(item.id, std::move(id));
    }
    return out;
}

std::map<GroupId, GroupId> GroupIds::renames() const
{
    std::map<GroupId, GroupId> out = after();
    std::erase_if(out, [](const auto& ids) { return ids.first == ids.second; });
    return out;
}

std::map<RelationshipId, RelationshipId> renamed_lines(const dsl::SourceMap& map,
    const std::vector<const Relationship*>& lines,
    const std::function<Endpoint(const Endpoint&)>& end_of)
{
    std::map<RelationshipId, RelationshipId> out;
    std::set<RelationshipId> taken;
    for (const Relationship* line : lines) {
        const auto source = map.relationships.find(line->id);
        if (source == map.relationships.end() || source->second.id) {
            continue; // its id is its name
        }
        const Endpoint from = end_of(line->source);
        const Endpoint to = end_of(line->target);
        int index = 1;
        std::string id = dsl::relationship_id(from, to, index);
        while (taken.contains(id)) {
            id = dsl::relationship_id(from, to, ++index);
        }
        if (id != line->id) {
            out[line->id] = id;
        }
        taken.insert(std::move(id));
    }
    return out;
}

} // namespace dd::editor::detail
