#include "diadraw/dsl/names.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"

#include "error_lines.hpp"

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

    /// What Unicode's compatibility decomposition makes of `cp`, or nullptr when it stays as it is.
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
        static constexpr std::string_view kWords[]
            = { "use", "import", "kind", "theme", "notation", "rotate", "connector", "note", "text",
                  "box", "relationship", "around", "as", "true", "false" };
        return kReservedWords.contains(name) || is_clause_keyword(name)
            || std::find(std::begin(kWords), std::end(kWords), name) != std::end(kWords);
    }

    /// What an end adds to a derived id: the line's name, or the last part of the element's.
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

// The words the parser reads before a name (syntax.cpp, `decoration`).
bool names_decoration(DecorationKind kind, std::string_view name)
{
    static constexpr std::string_view kBox[] = { "around", "at" };
    static constexpr std::string_view kLegend[]
        = { "below", "above", "left", "right", "at", "size" };
    const auto among = [&](const auto& words) {
        return std::find(std::begin(words), std::end(words), name) != std::end(words);
    };
    return kind == DecorationKind::Box   ? !among(kBox)
        : kind == DecorationKind::Legend ? !among(kLegend)
                                         : true;
}

NameSet names_on_error_lines(std::string_view text, const ParseResult& parsed)
{
    NameSet out;
    std::size_t read = 0; // up to here, so that a line with many errors is read once
    for (const patching::ErrorAt& e : patching::errors_of(text, parsed)) {
        const std::size_t error = *e.at;
        if (error < read || error >= text.size()) {
            continue;
        }
        const std::size_t before = text.substr(read, error - read).rfind('\n');
        const std::size_t from = before == std::string_view::npos ? read : read + before + 1;
        const std::size_t end = std::min(text.find('\n', error), text.size());
        for (std::size_t at = from; at < end; ++at) {
            const std::size_t start = at;
            while (at < end && is_ascii_word(text[at])) {
                ++at;
            }
            if (at > start) {
                out.emplace(text.substr(start, at - start));
            }
        }
        read = end;
    }
    return out;
}

std::string ends_name(const Endpoint& source, const Endpoint& target)
{
    std::string out(end_name(source));
    out += '_';
    out += end_name(target);
    return out;
}

std::string LineNamer::unique(std::string_view text, const NameSet* kinds_in_use,
    const NameSet& taken, std::string_view fallback) const
{
    const std::string base
        = to_identifier(text, fallback.empty() ? std::string_view("line") : fallback);
    std::string name = base;
    auto kind = [&](const std::string& n) {
        return kinds_in_use ? model_.is_kind_name(n, *kinds_in_use) : model_.is_kind_name(n);
    };
    for (int n = 2; model_.relationships.contains(name) || model_.elements.contains(name)
        || taken.contains(name) || others_.contains(name) || kind(name);
        ++n) {
        name = base + std::to_string(n);
    }
    return name;
}

NameSet& LineNamer::reserved()
{
    if (!reserved_) {
        NameSet& taken = reserved_.emplace();
        for (const auto& e : model_.elements) {
            taken.emplace(last_name(e.id));
        }
        for (const auto& rule : model_.styles) {
            if (rule.kind) {
                taken.insert(*rule.kind);
            }
        }
    }
    return *reserved_;
}

std::string LineNamer::routed(const Relationship& line)
{
    NameSet& taken = reserved();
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
    std::string name = unique(label.empty() ? ends : label, nullptr, taken, ends);
    // Nor a word of a statement or a value (`use`, `true`), which a reader would take for one.
    for (int n = 2; is_statement_word(name); ++n) {
        name = unique((label.empty() ? ends : label) + std::to_string(n), nullptr, taken, ends);
    }
    taken.insert(name);
    return name;
}

op::RenameRelationships LineNamer::rederive_ids(
    const std::map<std::string, std::string, std::less<>>& names) const
{
    op::RenameRelationships out;
    std::set<std::string, std::less<>> assigned;
    for (const auto& r : model_.relationships) {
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

std::size_t LineNamer::lines_between(const Relationship& line) const
{
    std::size_t n = 0;
    for (const auto& r : model_.relationships) {
        if ((r.source == line.source && r.target == line.target)
            || (r.bidirectional && r.source == line.target && r.target == line.source)) {
            ++n;
        }
    }
    return n;
}

op::RenameRelationships LineNamer::name_routed_lines() const
{
    // The unnamed lines a view's hint names, first: most models have none, and need no count.
    std::set<std::string, std::less<>> hinted;
    for (const auto& view : model_.views) {
        for (const auto& hint : view.hints) {
            if (const RelationshipId* line = hint_line(hint); line && !is_identifier(*line)) {
                hinted.insert(*line);
            }
        }
    }
    if (hinted.empty()) {
        return { };
    }
    // How many lines a route by its ends finds, by its ends, as RouteNumbers counts them.
    std::unordered_map<std::string, int> count;
    for (const auto& r : model_.relationships) {
        ++count[route_ends_key(r.source, r.target)];
        if (r.bidirectional && !(r.source == r.target)) {
            ++count[route_ends_key(r.target, r.source)];
        }
    }
    std::set<std::string, std::less<>> need_names;
    for (const auto& id : hinted) {
        if (const Relationship* r = model_.relationships.find(id);
            r && count[route_ends_key(r->source, r->target)] > 1) {
            need_names.insert(id);
        }
    }
    if (need_names.empty()) {
        return { };
    }

    LineNamer fresh(model_, others_); // the names print gives, whatever this namer gave before
    std::map<std::string, std::string, std::less<>> names;
    for (const auto& r : model_.relationships) {
        if (!need_names.contains(r.id)) {
            continue;
        }
        // From the label, else the ends, and not a name given here already; an accented label
        // folds its accents (`Prüfen` is `Prufen`).
        names.emplace(r.id, fresh.routed(r));
    }
    return rederive_ids(names);
}

} // namespace dd::dsl
