#include "diadraw/dsl/names.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <set>
#include <unordered_map>
#include <unordered_set>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"

namespace dd::dsl {

namespace {

    const std::unordered_set<std::string_view> kReservedWords { "model", "view", "of", "group",
        "port", "classifier", "shape", "tag", "description", "include", "exclude", "layout",
        "direction", "spacing", "pin", "at", "below", "above", "left", "right", "up", "down",
        "align", "horizontally", "vertically", "order", "north", "south", "east", "west", "style",
        "prop", "size", "route", "via", "from", "to", "scenario", "activate", "deactivate", "over",
        "divider", "delay", "ref", "autonumber", "alt", "opt", "loop", "par", "critical", "break",
        "else", "in", "new", "lost", "found", "destroy", "coregion", "continuation", "invariant",
        "time", "duration", "before", "seq", "strict", "neg", "assert", "ignore", "consider" };

    struct Decomposition {
        std::uint32_t cp;
        const char* text;
    };

    /// NFKD of a code point without combining marks, where it can change an identifier.
    const Decomposition kNfkd[] = {
#include "nfkd_table.inc"
    };

    const char* decompose(std::uint32_t cp)
    {
        static const std::unordered_map<std::uint32_t, const char*> table = [] {
            std::unordered_map<std::uint32_t, const char*> m;
            for (const auto& d : kNfkd) {
                m.emplace(d.cp, d.text);
            }
            return m;
        }();
        auto it = table.find(cp);
        return it == table.end() ? nullptr : it->second;
    }

    /// Words a line's name would read as where it stands: a statement's or a clause's, or a value.
    bool is_statement_word(std::string_view name)
    {
        static constexpr std::string_view kWords[] = { "use", "kind", "theme", "notation", "rotate",
            "connector", "note", "text", "box", "relationship", "around", "as", "true", "false" };
        return kReservedWords.contains(name) || is_clause_keyword(name)
            || std::find(std::begin(kWords), std::end(kWords), name) != std::end(kWords);
    }

    std::string_view end_name(const Endpoint& e)
    {
        return e.relationship ? std::string_view(*e.relationship) : last_name(e.element);
    }

} // namespace

std::string to_identifier(std::string_view text, std::string_view fallback)
{
    // normalize('NFKD').replace(/[̀-ͯ]/g, '')
    std::string decomposed;
    for (std::size_t i = 0; i < text.size();) {
        std::uint32_t cp = next_code_point(text, i);
        if (cp >= 0x300 && cp <= 0x36F) {
            continue;
        }
        if (const char* d = decompose(cp)) {
            decomposed += d;
        } else {
            append_utf8(decomposed, cp);
        }
    }
    // .replace(/[^A-Za-z0-9_]+/g, '_').replace(/^_+|_+$/g, '')
    std::string id;
    bool in_run = false;
    for (char c : decomposed) {
        if (is_ascii_word(c)) {
            id.push_back(c);
            in_run = false;
        } else if (!in_run) {
            id.push_back('_');
            in_run = true;
        }
    }
    std::size_t start = id.find_first_not_of('_');
    if (start == std::string::npos) {
        id.clear();
    } else {
        id = id.substr(start, id.find_last_not_of('_') - start + 1);
    }
    if (id.empty()) {
        id = std::string(fallback);
    }
    if (id.empty()) {
        return id; // an empty fallback: nothing to keep
    }
    if (id.front() >= '0' && id.front() <= '9') {
        id = "n" + id;
    }
    if (kReservedWords.count(id)) {
        id += "_";
    }
    return id;
}

std::string ends_name(const Endpoint& source, const Endpoint& target)
{
    std::string out(end_name(source));
    out += '_';
    out += end_name(target);
    return out;
}

std::string unique_line_name(const Model& model, std::string_view text, const NameSet* kinds_in_use,
    const NameSet& taken, std::string_view fallback)
{
    const std::string base
        = to_identifier(text, fallback.empty() ? std::string_view("line") : fallback);
    std::string name = base;
    auto kind = [&](const std::string& n) {
        return kinds_in_use ? is_kind_name(model, n, *kinds_in_use) : is_kind_name(model, n);
    };
    for (int n = 2; model.relationships.contains(name) || model.elements.contains(name)
        || taken.contains(name) || kind(name);
        ++n) {
        name = base + std::to_string(n);
    }
    return name;
}

NameSet taken_line_names(const Model& model)
{
    NameSet taken;
    for (const auto& e : model.elements) {
        taken.emplace(last_name(e.id));
    }
    for (const auto& rule : model.styles) {
        if (rule.kind) {
            taken.insert(*rule.kind);
        }
    }
    return taken;
}

std::string routed_line_name(const Model& model, const Relationship& line, const NameSet& taken)
{
    const std::string ends = to_identifier(ends_name(line.source, line.target), "line");
    // At most four words of the label: the name is written again in every route that uses it.
    std::string label;
    if (line.label) {
        const std::string whole = to_identifier(*line.label, "");
        std::size_t at = 0;
        for (int words = 0; words < 4 && at != std::string::npos; ++words) {
            at = whole.find('_', at == 0 ? 0 : at + 1);
        }
        label = whole.substr(0, at);
    }
    std::string name = unique_line_name(model, label.empty() ? ends : label, nullptr, taken, ends);
    // Nor a word of a statement or a value (`use`, `true`), which a reader would take for one.
    for (int n = 2; is_statement_word(name); ++n) {
        name = unique_line_name(
            model, (label.empty() ? ends : label) + std::to_string(n), nullptr, taken, ends);
    }
    return name;
}

op::RenameRelationships rederive_relationship_ids(
    const Model& model, const std::map<std::string, std::string, std::less<>>& names)
{
    op::RenameRelationships out;
    std::set<std::string, std::less<>> assigned;
    for (const auto& r : model.relationships) {
        std::string now;
        auto it = names.find(r.id);
        if (it != names.end() && !it->second.empty()) {
            now = it->second;
        } else if (it == names.end() && is_identifier(r.id)) {
            now = r.id;
        } else {
            int index = 1;
            while (assigned.contains(relationship_id(r.source, r.target, index))) {
                ++index;
            }
            now = relationship_id(r.source, r.target, index);
        }
        assigned.insert(now);
        if (now != r.id) {
            out.renames.push_back({ r.id, std::move(now) });
        }
    }
    return out;
}

} // namespace dd::dsl
