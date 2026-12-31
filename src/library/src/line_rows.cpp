// Names written in an element's compartment, and the lines that say the same.

#include "diadraw/library/line_rows.hpp"

#include <algorithm>
#include <set>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "diadraw/library/builtin.hpp"
#include "library_json.hpp"

namespace dd::library {

namespace {

    /// The library's entry of `ref` (`alias:id`) in `member`, or nullptr.
    const Json* entry_of(const LibraryLookup& manifests, std::string_view ref, const char* member)
    {
        const auto colon = ref.find(':');
        if (colon == std::string_view::npos || !manifests) {
            return nullptr;
        }
        const Json* library = manifests(ref.substr(0, colon));
        const Json* entries = library && library->is_object() ? library->get(member) : nullptr;
        const Json* entry
            = entries && entries->is_object() ? entries->get(ref.substr(colon + 1)) : nullptr;
        return entry && entry->is_object() ? entry : nullptr;
    }

    /// Whether a notation of `library` draws its kind `id` as rows.
    bool listed_in(const Json& library, std::string_view id)
    {
        return std::ranges::any_of(members(library.get("notations")), [&](const auto& notation) {
            const Json* kinds
                = notation.second.is_object() ? notation.second.get("kinds") : nullptr;
            const Json* drawing = kinds && kinds->is_object() ? kinds->get(id) : nullptr;
            return drawing && drawing->is_object() && js_truthy(drawing->get("listed"));
        });
    }

} // namespace

LibraryLookup known_manifests(const Model& model, LibraryLookup given)
{
    return [&model, given = std::move(given)](std::string_view alias) -> const Json* {
        if (given) {
            if (const Json* manifest = given(alias)) {
                return manifest;
            }
        }
        if (model.libraries) {
            const auto use = std::ranges::find(*model.libraries, alias, &LibraryUse::alias);
            if (use != model.libraries->end()) {
                return builtin_bundle(use->name);
            }
        }
        return nullptr;
    };
}

LineRows::LineRows(const Model& model, LibraryLookup manifests, KindBaseResolver bases)
    : model_(model)
    , manifests_(std::move(manifests))
    , kinds_(model.kinds, std::move(bases))
{
}

std::optional<LineRows::Row> LineRows::of(const Relationship& r)
{
    if (!r.kind || r.source.relationship || r.target.relationship) {
        return std::nullopt;
    }
    auto it = lines_.find(*r.kind);
    if (it == lines_.end()) {
        const Json* entry
            = entry_of(manifests_, relationship_kind_root(model_.kinds, *r.kind), "relationships");
        const std::string* row = entry ? string_of(entry->get("row")) : nullptr;
        it = lines_.emplace(*r.kind, row ? *row : std::string()).first;
    }
    if (it->second.empty()) {
        return std::nullopt;
    }
    const Element* source = model_.elements.find(r.source.element);
    if (source && source->parent && kinds_.is_port(source->kind)) {
        source = model_.elements.find(*source->parent);
    }
    if (!source || !model_.elements.contains(r.target.element)) {
        return std::nullopt;
    }
    return Row { source, it->second };
}

bool LineRows::lists(const Element& e)
{
    auto it = listed_.find(e.kind);
    if (it == listed_.end()) {
        const std::string root = kind_root(model_.kinds, e.kind);
        const auto colon = root.find(':');
        const Json* library = colon == std::string::npos || !manifests_
            ? nullptr
            : manifests_(std::string_view(root).substr(0, colon));
        it = listed_
                 .emplace(e.kind,
                     library && library->is_object()
                         && listed_in(*library, std::string_view(root).substr(colon + 1)))
                 .first;
    }
    return it->second;
}

std::vector<UnjoinedName> unjoined_names(
    const Model& model, const LibraryLookup& manifests, const KindBaseResolver& bases)
{
    if (!model.libraries || !manifests) {
        return { };
    }
    // The kind of line that each compartment's names stand for, by the library's alias: the first
    // that says it.
    std::map<std::pair<std::string_view, std::string_view>, std::string> lines;
    std::set<std::string_view> compartments;
    for (const LibraryUse& use : *model.libraries) {
        const Json* library = manifests(use.alias);
        if (!library || !library->is_object()) {
            continue;
        }
        for (const auto& [id, r] : members(library->get("relationships"))) {
            const std::string* row = r.is_object() ? string_of(r.get("row")) : nullptr;
            if (row && !row->empty()) {
                lines.try_emplace({ use.alias, *row }, use.alias + ":" + id);
                compartments.insert(*row);
            }
        }
    }
    if (lines.empty()) {
        return { };
    }
    struct Written {
        const Element* element;
        const Compartment* compartment;
        const std::string* line;
    };
    std::vector<Written> written;
    // The names written, each with the first element drawn as rows that has it.
    std::unordered_map<std::string, const Element*> named;
    for (const Element& e : model.elements) {
        if (e.imported_from || e.compartments.empty()) {
            continue;
        }
        std::optional<std::string> root; // looked up once it has such a compartment
        for (const Compartment& c : e.compartments) {
            if (!compartments.contains(c.name)) {
                continue;
            }
            if (!root) {
                root = kind_root(model.kinds, e.kind);
            }
            const std::string_view alias = std::string_view(*root).substr(0, root->find(':'));
            const auto line = lines.find({ alias, c.name });
            if (line == lines.end()) {
                continue;
            }
            written.push_back({ &e, &c, &line->second });
            for (const std::string& name : c.lines) {
                if (!name.empty()) { // which names nothing
                    named.try_emplace(row_text(name), nullptr);
                }
            }
        }
    }
    if (written.empty()) {
        return { };
    }
    LineRows rows(model, manifests, bases);
    bool any = false;
    for (const Element& e : model.elements) {
        if (const auto it = named.find(row_text(e.name));
            it != named.end() && !it->second && rows.lists(e)) {
            it->second = &e;
            any = true;
        }
    }
    if (!any) {
        return { };
    }
    // By the target's name, not its id: one lookup for each written name, however many have it.
    std::set<std::tuple<std::string_view, std::string_view, std::string>> joined;
    for (const Relationship& r : model.relationships) {
        if (const auto row = rows.of(r)) {
            const Element& target = *model.elements.find(r.target.element);
            if (rows.lists(target)) {
                joined.emplace(row->element->id, row->compartment, row_text(target.name));
            }
        }
    }
    std::vector<UnjoinedName> unjoined;
    for (const Written& w : written) {
        std::unordered_set<std::string_view> told; // the names of `named`
        for (const std::string& line : w.compartment->lines) {
            const auto name = named.find(row_text(line));
            if (name == named.end() || !name->second || !told.insert(name->first).second
                || joined.contains({ w.element->id, w.compartment->name, name->first })) {
                continue;
            }
            unjoined.push_back(
                { w.element->id, w.compartment->name, line, name->second->id, *w.line });
        }
    }
    return unjoined;
}

} // namespace dd::library
