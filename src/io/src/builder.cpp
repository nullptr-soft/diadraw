// Port of packages/import/src/builder.ts.

#include "diadraw/io/builder.hpp"

#include <algorithm>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/model/views.hpp"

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

} // namespace

std::string decode_entities(std::string_view text)
{
    std::string out;
    for (std::size_t i = 0; i < text.size();) {
        if (text[i] == '&') {
            auto semi = text.find(';', i + 1);
            if (semi != std::string_view::npos) {
                std::string_view e = text.substr(i + 1, semi - i - 1);
                std::string lower;
                for (char c : e) {
                    lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
                }
                auto all = [&](std::size_t from, auto pred) {
                    return lower.size() > from
                        && std::all_of(
                            lower.begin() + static_cast<std::ptrdiff_t>(from), lower.end(), pred);
                };
                std::optional<std::string> replacement;
                if (lower.rfind("#x", 0) == 0 && all(2, [](char c) {
                        return std::isxdigit(static_cast<unsigned char>(c));
                    })) {
                    std::string r;
                    append_utf8(
                        r, static_cast<std::uint32_t>(std::stoul(lower.substr(2), nullptr, 16)));
                    replacement = r;
                } else if (lower.rfind("#", 0) == 0
                    && all(1, [](char c) { return std::isdigit(static_cast<unsigned char>(c)); })) {
                    std::string r;
                    append_utf8(
                        r, static_cast<std::uint32_t>(std::stoul(lower.substr(1), nullptr, 10)));
                    replacement = r;
                } else if (lower == "amp") {
                    replacement = "&";
                } else if (lower == "lt") {
                    replacement = "<";
                } else if (lower == "gt") {
                    replacement = ">";
                } else if (lower == "quot") {
                    replacement = "\"";
                } else if (lower == "apos") {
                    replacement = "'";
                } else if (lower == "nbsp") {
                    replacement = " ";
                } else if (auto it = named_entities().find(e); it != named_entities().end()) {
                    std::string r;
                    append_utf8(r, it->second);
                    replacement = r;
                }
                if (replacement) {
                    out += *replacement;
                    i = semi + 1;
                    continue;
                }
            }
        }
        out.push_back(text[i++]);
    }
    return out;
}

std::string plain_text(std::string_view html)
{
    // .replace(/<br\s*\/?>/gi, ' ').replace(/<\/(div|p)>/gi, ' ').replace(/<[^>]*>/g, '')
    std::string s;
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
            auto close = html.find('>', i);
            if (close != std::string_view::npos) {
                i = close + 1;
                continue;
            }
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
    auto r = apply_in_place(model_, op, Inverse::Discarded);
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
    std::string local = to_identifier(init.local ? *init.local : source_id);
    std::string prefix = parent ? *parent + "." : "";
    // A kind's name is not an id, so `queue` imported as a queue becomes queue1 (or the source's
    // id with a number, whatever kind it is); a taken id gets the next number, from 2.
    kinds_in_use_.insert(init.kind);
    const bool numbered = is_kind_name(model_, local, kinds_in_use_);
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

std::optional<RelationshipId> ModelBuilder::add_relationship(Endpoint s, Endpoint t,
    RelationshipInit init,
    std::optional<int> /*line: its ends are resolved, so nothing is dropped*/)
{
    int index = 1;
    while (model_.relationships.contains(dsl::relationship_id(s, t, index))) {
        ++index;
    }
    std::string rid = dsl::relationship_id(s, t, index);
    if (init.named) {
        rid = dsl::unique_line_name(model_,
            init.label && !init.label->empty() ? *init.label : dsl::ends_name(s, t), &kinds_in_use_,
            nested_names_);
    } else if (init.style && !init.style->empty()
        && !(init.properties && keeps_inline_look(*init.properties))) {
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
    const NameSet& kinds = kinds_in_use_;
    for (const Element& e : model_.elements) {
        if ((!e.shape && !e.style) || keeps_inline_look(e.properties)) {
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
        if (!r.style || keeps_inline_look(r.properties)) {
            continue;
        }
        // add_relationship named the line; a kind added after it may have taken the name since (no
        // element does), and a block of that name would style it too.
        std::string name = r.id;
        auto strip = [&](const std::string& id) {
            Relationship bare = *model.relationships.find(id);
            bare.style.reset();
            model.relationships.set(id, std::move(bare));
        };
        // An empty look, or a line add_relationship gave none (only an empty style has no name).
        if (r.style->empty() || !dsl::is_identifier(name)) {
            strip(name);
            continue;
        }
        if (model.elements.contains(name) || is_kind_name(model, name, kinds)) {
            std::string base = name;
            for (int n = 2; model.relationships.contains(name) || model.elements.contains(name)
                || nested_names_.contains(name) || is_kind_name(model, name, kinds);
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
        strip(name);
        model.styles.push_back(StyleRule { StyleTarget::Elements, name, std::nullopt, *r.style });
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
        std::string scenario_id = is_kind_name(model_, base, kinds_in_use_) ? base + "1" : base;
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
    apply(op::AddView { std::move(v) });
    return view_id;
}

} // namespace dd::io
