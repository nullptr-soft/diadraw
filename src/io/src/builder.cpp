// Port of packages/import/src/builder.ts.

#include "diadraw/io/builder.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/model/views.hpp"

#include "page_pins.hpp"

namespace dd::io {

namespace {

    /// The value `/<tag\s*\/?>/i`-style helpers below look for: does `s` at `i` start a tag named
    /// `name`?
    bool tag_at(std::string_view s, std::size_t i, std::string_view name)
    {
        return i <= s.size() && starts_with_ascii_icase(s.substr(i), name);
    }

} // namespace

std::string to_identifier(std::string_view text, std::string_view fallback)
{
    return dsl::to_identifier(text, fallback);
}

namespace {

    /// The named HTML entities labels use beyond the five of XML: quotes, dashes, arrows, signs and
    /// the Latin-1 symbols. Names are case-sensitive (`&rarr;` is not `&rArr;`).
    const std::unordered_map<std::string_view, std::uint32_t>& named_entities()
    {
        static const std::unordered_map<std::string_view, std::uint32_t> m {
            { "laquo", 0xAB },
            { "raquo", 0xBB },
            { "lsaquo", 0x2039 },
            { "rsaquo", 0x203A },
            { "lsquo", 0x2018 },
            { "rsquo", 0x2019 },
            { "sbquo", 0x201A },
            { "ldquo", 0x201C },
            { "rdquo", 0x201D },
            { "bdquo", 0x201E },
            { "ndash", 0x2013 },
            { "mdash", 0x2014 },
            { "hellip", 0x2026 },
            { "bull", 0x2022 },
            { "middot", 0xB7 },
            { "prime", 0x2032 },
            { "Prime", 0x2033 },
            { "dagger", 0x2020 },
            { "Dagger", 0x2021 },
            { "permil", 0x2030 },
            { "copy", 0xA9 },
            { "reg", 0xAE },
            { "trade", 0x2122 },
            { "deg", 0xB0 },
            { "plusmn", 0xB1 },
            { "times", 0xD7 },
            { "divide", 0xF7 },
            { "micro", 0xB5 },
            { "para", 0xB6 },
            { "sect", 0xA7 },
            { "cent", 0xA2 },
            { "pound", 0xA3 },
            { "yen", 0xA5 },
            { "euro", 0x20AC },
            { "curren", 0xA4 },
            { "iexcl", 0xA1 },
            { "iquest", 0xBF },
            { "not", 0xAC },
            { "shy", 0xAD },
            { "macr", 0xAF },
            { "acute", 0xB4 },
            { "cedil", 0xB8 },
            { "ordf", 0xAA },
            { "ordm", 0xBA },
            { "brvbar", 0xA6 },
            { "uml", 0xA8 },
            { "sup1", 0xB9 },
            { "sup2", 0xB2 },
            { "sup3", 0xB3 },
            { "frac14", 0xBC },
            { "frac12", 0xBD },
            { "frac34", 0xBE },
            { "larr", 0x2190 },
            { "uarr", 0x2191 },
            { "rarr", 0x2192 },
            { "darr", 0x2193 },
            { "harr", 0x2194 },
            { "lArr", 0x21D0 },
            { "uArr", 0x21D1 },
            { "rArr", 0x21D2 },
            { "dArr", 0x21D3 },
            { "hArr", 0x21D4 },
            { "le", 0x2264 },
            { "ge", 0x2265 },
            { "ne", 0x2260 },
            { "asymp", 0x2248 },
            { "equiv", 0x2261 },
            { "infin", 0x221E },
            { "minus", 0x2212 },
            { "forall", 0x2200 },
            { "exist", 0x2203 },
            { "isin", 0x2208 },
            { "notin", 0x2209 },
            { "sum", 0x2211 },
            { "prod", 0x220F },
            { "radic", 0x221A },
            { "and", 0x2227 },
            { "or", 0x2228 },
            { "cap", 0x2229 },
            { "cup", 0x222A },
            { "empty", 0x2205 },
            { "nabla", 0x2207 },
            { "part", 0x2202 },
            { "sdot", 0x22C5 },
            { "loz", 0x25CA },
            { "spades", 0x2660 },
            { "clubs", 0x2663 },
            { "hearts", 0x2665 },
            { "diams", 0x2666 },
            { "ensp", 0x2002 },
            { "emsp", 0x2003 },
            { "thinsp", 0x2009 },
            { "zwnj", 0x200C },
            { "zwj", 0x200D },
            { "alpha", 0x3B1 },
            { "beta", 0x3B2 },
            { "gamma", 0x3B3 },
            { "delta", 0x3B4 },
            { "epsilon", 0x3B5 },
            { "lambda", 0x3BB },
            { "mu", 0x3BC },
            { "pi", 0x3C0 },
            { "sigma", 0x3C3 },
            { "tau", 0x3C4 },
            { "phi", 0x3C6 },
            { "omega", 0x3C9 },
            { "Delta", 0x394 },
            { "Sigma", 0x3A3 },
            { "Omega", 0x3A9 },
        };
        return m;
    }

    /// What a digit counts for in a base up to 36: 0 to 9, then the letters, in either case, 10 to
    /// 35. Anything else is 36.
    constexpr std::uint32_t digit_value(char c)
    {
        if (c >= '0' && c <= '9') {
            return static_cast<std::uint32_t>(c - '0');
        }
        const char l = ascii_lower(c);
        return l >= 'a' && l <= 'z' ? static_cast<std::uint32_t>(l - 'a') + 10 : 36;
    }

    /// Whether the character is an ASCII letter or digit.
    constexpr bool is_letter_or_digit(char c) { return digit_value(c) < 36; }

    /// The code point `digits` write in base 10 or 16, or nullopt when they are not a number. What
    /// is no character (zero, a surrogate, anything past U+10FFFF however long) is U+FFFD, the
    /// replacement character, as HTML reads it.
    std::optional<std::uint32_t> numeric_code_point(std::string_view digits, std::uint32_t base)
    {
        constexpr std::uint32_t kLast = 0x10FFFF;
        if (digits.empty()) {
            return std::nullopt;
        }
        std::uint32_t cp = 0;
        for (char c : digits) {
            const std::uint32_t digit = digit_value(c);
            if (digit >= base) {
                return std::nullopt;
            }
            // Held just past the last code point, so no number of digits overflows.
            cp = std::min(cp * base + digit, kLast + 1);
        }
        return cp == 0 || cp > kLast || (cp >= 0xD800 && cp <= 0xDFFF) ? 0xFFFD : cp;
    }

    /// The character a reference (`amp`, `#65`, `#x41`: what stands between `&` and `;`) names, or
    /// nullopt when it names none. The names XML has, and nbsp, are read in any case.
    std::optional<std::uint32_t> referenced_code_point(std::string_view reference)
    {
        if (starts_with_ascii_icase(reference, "#x")) {
            return numeric_code_point(reference.substr(2), 16);
        }
        if (reference.starts_with('#')) {
            return numeric_code_point(reference.substr(1), 10);
        }
        static constexpr std::array<std::pair<std::string_view, char>, 6> kAnyCase { {
            { "amp", '&' },
            { "lt", '<' },
            { "gt", '>' },
            { "quot", '"' },
            { "apos", '\'' },
            { "nbsp", ' ' },
        } };
        for (const auto& [name, c] : kAnyCase) {
            if (ascii_iequals(reference, name)) {
                return static_cast<std::uint32_t>(c);
            }
        }
        const auto it = named_entities().find(reference);
        return it == named_entities().end() ? std::nullopt : std::optional(it->second);
    }

} // namespace

std::string decode_entities(std::string_view text)
{
    std::string out;
    for (std::size_t i = 0; i < text.size();) {
        // Most text has no `&`: each run up to one is copied at once.
        const std::size_t amp = std::min(text.find('&', i), text.size());
        out.append(text.substr(i, amp - i));
        if (amp == text.size()) {
            break;
        }
        // A reference is `&`, letters and digits (after a `#` for a character's number), `;`.
        // Looking no further than those keeps text full of `&` linear to read.
        std::size_t end = amp + 1;
        if (end < text.size() && text[end] == '#') {
            ++end;
        }
        while (end < text.size() && is_letter_or_digit(text[end])) {
            ++end;
        }
        std::optional<std::uint32_t> cp;
        if (end < text.size() && text[end] == ';') {
            cp = referenced_code_point(text.substr(amp + 1, end - amp - 1));
        }
        if (cp) {
            append_utf8(out, *cp);
            i = end + 1;
        } else {
            out.push_back('&');
            i = amp + 1;
        }
    }
    return out;
}

std::string plain_text(std::string_view html)
{
    // .replace(/<br\s*\/?>/gi, ' ').replace(/<\/(div|p)>/gi, ' ').replace(/<[^>]*>/g, '')
    std::string s;
    bool closes = true; // whether a `>` may still follow; without one, no later `<` has one either
    for (std::size_t i = 0; i < html.size();) {
        if (html[i] == '<') {
            // <br\s*/?>
            if (tag_at(html, i + 1, "br")) {
                std::size_t j = i + 3;
                while (j < html.size() && std::strchr(" \t\n\r\f\v", html[j])) {
                    ++j;
                }
                if (j < html.size() && html[j] == '/') {
                    ++j;
                }
                if (j < html.size() && html[j] == '>') {
                    s.push_back(' ');
                    i = j + 1;
                    continue;
                }
            }
            // </div> or </p>
            if (tag_at(html, i, "</div>") || tag_at(html, i, "</p>")) {
                s.push_back(' ');
                i += tag_at(html, i, "</p>") ? 4 : 6;
                continue;
            }
            // <[^>]*>
            const auto close = closes ? html.find('>', i) : std::string_view::npos;
            if (close != std::string_view::npos) {
                i = close + 1;
                continue;
            }
            closes = false;
        }
        s.push_back(html[i++]);
    }
    return std::string(js_trim(collapse_whitespace(decode_entities(s))));
}

// ── Report JSON ───────────────────────────────────────────────────────────────────────────────

Json to_json(const ImportReport& report)
{
    Json dropped = Json::array();
    for (const auto& d : report.dropped) {
        Json j(Json::Object { { "message", d.message } });
        if (d.line) {
            j.set("line", *d.line);
        }
        if (d.construct) {
            j.set("construct", *d.construct);
        }
        dropped.push(std::move(j));
    }
    Json notes = Json::array();
    for (const auto& n : report.notes) {
        notes.push(n);
    }
    Json out(Json::Object { { "dropped", dropped }, { "notes", notes } });
    auto counts = [](const auto& list) {
        Json j = Json::object();
        for (const auto& [k, v] : list) {
            j.set(k, v);
        }
        return j;
    };
    if (report.unknown_shapes) {
        out.set("unknownShapes", counts(*report.unknown_shapes));
    }
    if (report.unknown_styles) {
        out.set("unknownStyles", counts(*report.unknown_styles));
    }
    if (report.stats) {
        out.set("stats", counts(*report.stats));
    }
    return out;
}

Json to_json(const ImportResult& result)
{
    return Json(Json::Object {
        { "model", dd::to_json(result.model) }, { "report", to_json(result.report) } });
}

// ── ModelBuilder ──────────────────────────────────────────────────────────────────────────────

void ModelBuilder::apply(const Operation& op)
{
    // Importers only issue operations they have checked; a refusal is a bug in the importer.
    auto r = apply_in_place(model_, op);
    if (!r) {
        drop("Internal: " + r.error().message);
    }
}

void ModelBuilder::drop(
    std::string message, std::optional<int> line, std::optional<std::string> construct)
{
    dropped_.push_back({ line, std::move(message), std::move(construct) });
}

void ModelBuilder::note(const std::string& message)
{
    if (std::find(notes_.begin(), notes_.end(), message) == notes_.end()) {
        notes_.push_back(message);
    }
}

void ModelBuilder::set_theme(const std::string& name)
{
    apply(op::SetTheme { std::nullopt, name });
}

std::string ModelBuilder::use_library(
    const std::string& name, const std::string& range, const std::string& alias)
{
    if (auto used = library_alias(model_, name)) {
        return *used; // `alias` is the parameter
    }
    // An alias names the library where an element or scenario name could stand (`fc:data`), so it
    // takes none of theirs, nor another library's: `fc` taken, the library is `fc2`.
    // The last name of an element at any depth counts, as lowering reads it (`pool.fc`).
    auto taken = [&](const std::string& a) {
        auto named = [&](const auto& item) { return last_name(item.id) == a; };
        if (std::any_of(model_.elements.begin(), model_.elements.end(), named)
            || std::any_of(model_.scenarios.begin(), model_.scenarios.end(), named)) {
            return true;
        }
        return model_.libraries
            && std::any_of(model_.libraries->begin(), model_.libraries->end(),
                [&](const auto& u) { return u.alias == a; });
    };
    std::string candidate = alias;
    for (int n = 2; taken(candidate); ++n) {
        candidate = alias + std::to_string(n);
    }
    apply(op::UseLibrary { { name, range, candidate }, std::nullopt });
    return candidate;
}

const KindBaseResolver& ModelBuilder::kind_bases()
{
    const std::size_t used = model_.libraries ? model_.libraries->size() : 0;
    if (kind_bases_for_ != used) {
        kind_bases_ = library::builtin_kind_bases(model_.libraries);
        kind_bases_for_ = used;
    }
    return kind_bases_;
}

bool ModelBuilder::can_hold(std::string_view source_id)
{
    const auto element_id = id(source_id);
    const Element* e = element_id ? model_.elements.find(*element_id) : nullptr;
    return !e || can_contain(model_.kinds, e->kind, kind_bases());
}

std::optional<ElementId> ModelBuilder::id(std::string_view source_id) const
{
    auto it = ids_.find(source_id);
    if (it == ids_.end()) {
        return std::nullopt;
    }
    return it->second;
}

bool ModelBuilder::has(std::string_view source_id) const
{
    return ids_.find(source_id) != ids_.end();
}

std::optional<std::string> ModelBuilder::key_of(std::string_view id) const
{
    auto it = keys_.find(id);
    if (it == keys_.end()) {
        return std::nullopt;
    }
    return it->second;
}

ElementId ModelBuilder::add_element(const std::string& source_id, ElementInit init)
{
    if (auto existing = id(source_id)) {
        return *existing;
    }
    std::optional<ElementId> parent = init.parent ? id(*init.parent) : std::nullopt;
    // What the source draws inside an element of a kind that can't contain others goes beside it:
    // in the same container, and in its group.
    bool moved = false;
    if (parent && !is_port_kind(model_.kinds, init.kind, kind_bases())) {
        const Element* owner = model_.elements.find(*parent);
        while (owner && !can_contain(model_.kinds, owner->kind, kind_bases())) {
            if (!init.group) {
                init.group = owner->group;
            }
            parent = owner->parent;
            moved = true;
            owner = parent ? model_.elements.find(*parent) : nullptr;
        }
    }
    std::string local = to_identifier(init.local ? *init.local : source_id);
    std::string prefix = parent ? *parent + "." : "";
    // A kind's name is not an id, so `queue` imported as a queue becomes queue1 (or the source's
    // id with a number, whatever kind it is); a taken id gets the next number, from 2.
    kinds_in_use_.insert(init.kind);
    const bool numbered = model_.is_kind_name(local, kinds_in_use_);
    // A line keeps its name, which the text would give the element instead.
    // A nested one does not take a line's name either: in its block, `on` the line would name it.
    auto taken = [&](const std::string& id) {
        return model_.elements.contains(id) || model_.scenarios.contains(id)
            || model_.relationships.contains(id)
            || (!prefix.empty()
                && model_.relationships.contains(std::string_view(id).substr(prefix.size())));
    };
    std::string element_id = numbered ? prefix + local + "1" : prefix + local;
    for (int n = 2; taken(element_id); ++n) {
        element_id = prefix + local + std::to_string(n);
    }
    Element e = make_element(element_id, init.kind, init.name, parent);
    e.group = init.group;
    std::erase(init.classifiers, std::string()); // init is ours: move the list over
    e.classifiers = std::move(init.classifiers);
    e.description = init.description;
    e.shape = init.shape;
    if (init.tags) {
        e.tags = *init.tags;
    }
    e.style = init.style;
    if (init.properties) {
        e.properties = *init.properties;
    }
    e.facts = std::move(init.facts);
    apply(op::AddElement { std::move(e) });
    if (!prefix.empty()) {
        nested_names_.insert(element_id.substr(prefix.size()));
    }
    if (moved) {
        moved_out_.push_back(element_id);
    }
    ids_[source_id] = element_id;
    keys_[element_id] = source_id;
    return element_id;
}

void ModelBuilder::set_property(
    std::string_view source_id, const std::string& key, const std::string& value)
{
    patch(source_id, [&](Element& e) { e.properties.set(key, value); });
}

std::string ModelBuilder::add_port(std::string_view source_id, const std::string& port)
{
    // A separator no source id has, so the key cannot clash with an element's.
    std::string key = std::string(source_id) + '\x1f' + port;
    ElementInit init;
    init.kind = std::string(kPortKind);
    init.name = port;
    init.parent = std::string(source_id);
    init.local = port;
    add_element(key, std::move(init));
    return key;
}

void ModelBuilder::set_view_spacing(std::string_view view_id, double spacing)
{
    const View* v = model_.views.find(view_id);
    if (!v) {
        return;
    }
    View copy = *v;
    copy.layout.spacing = spacing;
    std::string id = copy.id; // before the move: argument order is unspecified
    model_.views.set(std::move(id), std::move(copy));
}

GroupId ModelBuilder::add_group(const std::string& name, const std::optional<GroupId>& parent)
{
    std::string base = parent ? *parent + "/" + name : name;
    std::string group_id = base;
    for (int n = 2; model_.groups.contains(group_id); ++n) {
        group_id = base + "#" + std::to_string(n);
    }
    apply(op::AddGroup { { group_id, name, parent } });
    return group_id;
}

std::optional<RelationshipId> ModelBuilder::add_relationship(
    const std::string& from, const std::string& to, RelationshipInit init, std::optional<int> line)
{
    auto source = id(from);
    auto target = id(to);
    if (!source || !target) {
        drop("Relationship " + from + " \xE2\x86\x92 " + to + ": unknown " + (source ? to : from),
            line);
        return std::nullopt;
    }
    return add_relationship(Endpoint { *source }, Endpoint { *target }, std::move(init), line);
}

void ModelBuilder::attach_to_line(std::string_view source_id, const RelationshipId& line)
{
    patch(source_id, [&](Element& e) {
        e.on.reset();
        e.on_relationship = line;
    });
}

bool ModelBuilder::needs_naming_block(const Style& style) const
{
    if (!is_drawio_theme(model_.theme, model_.themes)) {
        return !style.empty();
    }
    return std::ranges::any_of(
        style, [](const auto& entry) { return is_item_style_key(entry.first); });
}

std::optional<RelationshipId> ModelBuilder::add_relationship(const Endpoint& s, const Endpoint& t,
    RelationshipInit init,
    std::optional<int> /*line: its ends are resolved, so nothing is dropped*/)
{
    int index = 1;
    while (model_.relationships.contains(dsl::relationship_id(s, t, index))) {
        ++index;
    }
    std::string rid = dsl::relationship_id(s, t, index);
    if (init.named) {
        rid = dsl::LineNamer(model_).unique(
            init.label && !init.label->empty() ? *init.label : dsl::ends_name(s, t), &kinds_in_use_,
            nested_names_);
    } else if (init.style && needs_naming_block(*init.style)) {
        std::string base = dsl::ends_name(s, t);
        rid = base;
        // An element's name is not a line's (and no element added later takes the line's); kinds
        // that take the name, now or later, are seen to in result().
        for (int n = 2; model_.relationships.contains(rid) || model_.elements.contains(rid)
            || nested_names_.contains(rid);
            ++n) {
            rid = base + std::to_string(n);
        }
    }
    Relationship r = make_relationship(rid, s, t);
    if (init.label && !init.label->empty()) {
        r.label = init.label;
    }
    std::erase(init.classifiers, std::string());
    r.classifiers = std::move(init.classifiers);
    r.kind = std::move(init.kind);
    if (r.kind) {
        kinds_in_use_.insert(*r.kind);
    }
    r.bidirectional = init.bidirectional;
    r.style = init.style;
    if (init.properties) {
        r.properties = *init.properties;
    }
    for (RelationshipEnd* end : { &init.source_end, &init.target_end }) {
        if (end->role && end->role->empty()) {
            end->role.reset();
        }
        if (end->multiplicity && end->multiplicity->empty()) {
            end->multiplicity.reset();
        }
    }
    r.source_end = std::move(init.source_end);
    r.target_end = std::move(init.target_end);
    r.facts = std::move(init.facts);
    apply(op::AddRelationship { std::move(r) });
    return rid;
}

double& ImportStats::operator[](std::string_view key)
{
    for (auto& [k, v] : counts) {
        if (k == key) {
            return v;
        }
    }
    return counts.emplace_back(std::string(key), 0).second;
}

ImportResult ModelBuilder::result() const
{
    Model model = model_;
    std::vector<std::string> notes = notes_;
    if (!moved_out_.empty()) {
        constexpr std::size_t kNamed = 5;
        const std::string names
            = join({ moved_out_.begin(),
                       moved_out_.begin()
                           + static_cast<std::ptrdiff_t>(std::min(moved_out_.size(), kNamed)) },
                ", ");
        notes.push_back(std::to_string(moved_out_.size())
            + " element(s) drawn inside one that can't contain others are beside it: " + names
            + (moved_out_.size() > kNamed ? ", …" : ""));
    }
    const NameSet& kinds = kinds_in_use_;
    // A draw.io import shares its looks among its items (share_looks in drawio.cpp), so only the
    // lines' names are seen to here.
    const bool shared_looks = is_drawio_theme(model_.theme, model_.themes);
    for (const Element& e : model_.elements) {
        if ((!e.shape && !e.style) || shared_looks) {
            continue;
        }
        Element bare = e;
        bare.shape.reset();
        bare.style.reset();
        model.elements.set(e.id, std::move(bare));
        // add_element gave no element a kind's name, so the block names the element alone.
        StyleRule rule { StyleTarget::Elements, e.id, std::nullopt, { } };
        if (e.shape) {
            rule.style.set("shape", *e.shape);
        }
        if (e.style) {
            for (const auto& [k, v] : *e.style) {
                rule.style.set(k, v);
            }
        }
        model.styles.push_back(std::move(rule));
    }
    for (const Relationship& r : model_.relationships) {
        if (!r.style || (shared_looks && !needs_naming_block(*r.style))) {
            continue;
        }
        // add_relationship named the line; a kind added after it may have taken the name since (no
        // element does), and a block of that name would style it too.
        std::string name = r.id;
        auto strip = [&](const std::string& id) {
            Relationship bare = *model.relationships.find(id);
            std::optional<Style> kept;
            if (shared_looks && bare.style) { // the look goes to its tag's block all the same
                for (const auto& [key, value] : *bare.style) {
                    if (!is_item_style_key(key)) {
                        if (!kept) {
                            kept.emplace();
                        }
                        kept->set(key, value);
                    }
                }
            }
            bare.style = std::move(kept);
            model.relationships.set(id, std::move(bare));
        };
        // An empty look, or a line add_relationship gave none (only an empty style has no name).
        if (r.style->empty() || !dsl::is_identifier(name)) {
            strip(name);
            continue;
        }
        if (model.elements.contains(name) || model.is_kind_name(name, kinds)) {
            std::string base = name;
            for (int n = 2; model.relationships.contains(name) || model.elements.contains(name)
                || nested_names_.contains(name) || model.is_kind_name(name, kinds);
                ++n) {
                name = base + std::to_string(n);
            }
            if (!apply_in_place(model, op::RenameRelationships { { { r.id, name } } })) {
                notes.push_back(
                    "Relationship " + r.id + ": its name is taken, so its style was left out");
                strip(r.id);
                continue;
            }
        }
        if (shared_looks) {
            continue;
        }
        strip(name);
        model.styles.push_back(StyleRule { StyleTarget::Elements, name, std::nullopt, *r.style });
    }
    PagePins pins(model);
    const std::vector<ViewId> views = model.views.keys();
    for (const ViewId& id : views) {
        if (auto hints = pins.from_page(*model.views.find(id))) {
            View view = *model.views.find(id);
            view.hints = std::move(*hints);
            model.views.set(id, std::move(view));
        }
    }
    return { std::move(model), { dropped_, std::move(notes), { }, { }, { } } };
}

namespace {

    /// An importer lists a scenario view's lifelines in `include`, in the order it read them; some
    /// steps may name others, which it expects after them. A view's `include` picks exactly what it
    /// lists and its `order` orders the lifelines, so the view keeps `include` only for elements no
    /// step names (all of the lifelines then), and gets an `order` where the steps alone would put
    /// the lifelines in another order.
    void lifelines_by_order(View& v, const Scenario& scenario, const Model& model)
    {
        const std::vector<ElementId> participants = sequence_participants(scenario.steps);
        auto has = [](const std::vector<std::string>& in, const std::string& id) {
            return std::find(in.begin(), in.end(), id) != in.end();
        };
        std::vector<ElementId> lifelines, extras;
        bool wildcard = false;
        for (const auto& s : v.include) {
            if (is_wildcard_selector(s)) {
                wildcard = true;
            } else if (!has(lifelines, s)) {
                lifelines.push_back(s);
                if (!has(participants, s)) {
                    extras.push_back(s);
                }
            }
        }
        for (const auto& id : participants) {
            if (!has(lifelines, id)) {
                lifelines.push_back(id);
            }
        }
        // A name the model does not have draws no lifeline, so an `order` leaves it out.
        std::erase_if(lifelines, [&](const ElementId& id) { return !model.elements.contains(id); });
        if (wildcard || !extras.empty()) {
            for (const auto& id : participants) {
                if (!has(v.include, id)) {
                    v.include.push_back(id);
                }
            }
        } else {
            v.include.clear();
        }
        if (v.layout.algorithm != "sequence" || lifelines.size() < 2) {
            return;
        }
        // Without a hint the view draws them as unhinted_lifelines has them, the elements in the
        // model's order.
        std::vector<std::string_view> drawn;
        for (const auto& e : model.elements) {
            if (has(lifelines, e.id)) {
                drawn.push_back(e.id);
            }
        }
        if (unhinted_lifelines(scenario.steps, drawn) != lifelines) {
            v.hints.emplace_back(OrderHint { std::move(lifelines) });
        }
    }

} // namespace

ViewId ModelBuilder::add_view(const std::string& name, ViewInit init)
{
    std::string base = to_identifier(name, "main");
    std::string view_id = base;
    for (int n = 2; model_.views.contains(view_id); ++n) {
        view_id = base + std::to_string(n);
    }
    View v = make_view(view_id, init.scope ? id(*init.scope) : std::nullopt);
    if (init.sequence) {
        // The steps go into the model as a scenario, in the elements' namespace, which this view
        // draws.
        std::string scenario_id = model_.is_kind_name(base, kinds_in_use_) ? base + "1" : base;
        for (int n = 2;
            model_.elements.contains(scenario_id) || model_.scenarios.contains(scenario_id); ++n) {
            scenario_id = base + std::to_string(n);
        }
        apply(op::AddScenario {
            { scenario_id, name.empty() ? scenario_id : name, std::move(*init.sequence) } });
        v.scope.reset();
        v.scenario = scenario_id;
        v.include.clear();
    }
    if (init.include) {
        v.include.clear();
        for (const auto& s : *init.include) {
            if (is_wildcard_selector(s)) {
                v.include.push_back(s);
            } else if (auto mapped = id(s)) {
                v.include.push_back(*mapped);
            }
        }
        if (v.include.empty() && !v.scenario) {
            v.include = { "*" };
            // A view of only notes and texts shows none of the model's elements.
            if (init.include->empty() && !init.decorations.empty()) {
                v.exclude = { "*" };
            }
        }
    }
    v.layout.algorithm = init.algorithm.value_or("layered");
    v.layout.direction = init.direction.value_or(Direction::Down);
    v.hints = std::move(init.hints);
    if (v.scenario) {
        if (const Scenario* scenario = model_.scenarios.find(*v.scenario)) {
            lifelines_by_order(v, *scenario, model_);
        }
    }
    if (init.autonumber) {
        v.autonumber = true;
    }
    v.notation = std::move(init.notation);
    for (auto& d : init.decorations) {
        // A note or a text without words prints as `note ""`: one with no text would not read back.
        // (PlantUML's `note "" as N` is one; draw.io keeps its empty notes as elements.)
        if ((d.kind == DecorationKind::Note || d.kind == DecorationKind::Text) && !d.text) {
            d.text = "";
        }
        if (d.reference) {
            if (auto mapped = id(*d.reference)) {
                d.reference = *mapped;
            } else {
                d.reference.reset();
                d.placement.reset();
            }
        }
        std::vector<ElementId> around;
        for (const auto& s : d.around) {
            if (auto mapped = id(s)) {
                around.push_back(*mapped);
            }
        }
        d.around = std::move(around);
        // A box with nothing left to go around, and no place of its own, has nowhere to be drawn.
        if (d.kind == DecorationKind::Box && d.around.empty() && !d.at) {
            continue;
        }
        v.decorations.push_back(std::move(d));
    }
    apply(op::AddView { std::move(v) });
    return view_id;
}

} // namespace dd::io
