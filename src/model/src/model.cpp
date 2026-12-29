#include "diadraw/model/model.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <map>
#include <memory>
#include <set>
#include <type_traits>
#include <unordered_map>

#include "diadraw/base/text.hpp"

namespace dd {

namespace {

    std::string_view trim_space(std::string_view s)
    {
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
            s.remove_prefix(1);
        }
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
            s.remove_suffix(1);
        }
        return s;
    }

    bool is_ident_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

    /// Whether a step of `steps` (frames and coregions included) is a message named `name`.
    bool names_message(const std::vector<SequenceItem>& steps, std::string_view name)
    {
        return std::any_of(steps.begin(), steps.end(), [&](const SequenceItem& item) {
            if (const auto* m = std::get_if<SequenceMessage>(&item)) {
                return m->name && *m->name == name;
            }
            if (const auto* f = std::get_if<SequenceFrame>(&item)) {
                return std::any_of(f->sections.begin(), f->sections.end(),
                    [&](const FrameSection& s) { return names_message(s.items, name); });
            }
            if (const auto* c = std::get_if<SequenceCoregion>(&item)) {
                return names_message(c->items, name);
            }
            return false;
        });
    }

} // namespace

Selector KindSelector::text() const
{
    std::string out;
    if (kind) {
        out = "kind:" + *kind;
    }
    if (tag) {
        out += (out.empty() ? "tag:" : " tag:") + *tag;
    }
    return out;
}

std::optional<KindSelector> parse_kind_selector(std::string_view selector)
{
    constexpr std::string_view kKind = "kind:";
    constexpr std::string_view kTag = "tag:";
    KindSelector out;
    if (selector.starts_with(kKind)) {
        selector.remove_prefix(kKind.size());
        // A kind is a name, so it never holds a space; a tag after it is ` tag:…`.
        auto space = selector.find(' ');
        out.kind = std::string(selector.substr(0, space));
        if (space == std::string_view::npos) {
            return out;
        }
        selector.remove_prefix(space + 1);
        if (!selector.starts_with(kTag)) {
            return std::nullopt;
        }
    } else if (!selector.starts_with(kTag)) {
        return std::nullopt;
    }
    out.tag = std::string(selector.substr(kTag.size()));
    return out;
}

namespace {

    /// Whether `kind` is in `lineage`, or is `written` when there is no lineage.
    bool in_lineage(
        std::span<const std::string> lineage, std::string_view written, std::string_view kind)
    {
        // One compare for the usual kind built on nothing, as before lineages.
        if (lineage.size() <= 1) {
            return lineage.empty() ? written == kind : lineage.front() == kind;
        }
        for (const auto& k : lineage) {
            if (k == kind) {
                return true;
            }
        }
        return false;
    }

} // namespace

bool KindSelector::matches(const Element& e, std::span<const std::string> lineage) const
{
    if (kind && !in_lineage(lineage, e.written_kind(), *kind)) {
        return false;
    }
    return !tag || std::find(e.tags.begin(), e.tags.end(), *tag) != e.tags.end();
}

LibrarySpec parse_library_spec(std::string_view spec)
{
    auto at = spec.rfind('@');
    if (at == std::string_view::npos || at == 0) {
        return { std::string(trim_space(spec)), "*" };
    }
    auto range = trim_space(spec.substr(at + 1));
    return { std::string(trim_space(spec.substr(0, at))),
        range.empty() ? "*" : std::string(range) };
}

std::string default_library_alias(std::string_view name)
{
    auto slash = name.rfind('/');
    std::string_view base = slash == std::string_view::npos ? name : name.substr(slash + 1);
    // Runs of other characters become one underscore, as /[^A-Za-z0-9_]+/g does.
    std::string id;
    bool in_run = false;
    for (char c : base) {
        if (is_ident_char(c)) {
            id.push_back(c);
            in_run = false;
        } else if (!in_run) {
            id.push_back('_');
            in_run = true;
        }
    }
    if (!id.empty() && std::isdigit(static_cast<unsigned char>(id.front()))) {
        id.insert(0, "_");
    }
    return id.empty() ? "lib" : id;
}

std::optional<std::string> library_alias(
    const std::optional<std::vector<LibraryUse>>& uses, std::string_view name)
{
    if (uses) {
        for (const auto& use : *uses) {
            if (use.name == name) {
                return use.alias;
            }
        }
    }
    return std::nullopt;
}

std::optional<std::string> library_alias(const Model& model, std::string_view name)
{
    return library_alias(model.libraries, name);
}

std::string LibraryUse::spec() const { return range == "*" ? name : name + "@" + range; }

std::string library_uses_key(const std::optional<std::vector<LibraryUse>>& uses)
{
    std::string key;
    if (uses) {
        for (const auto& use : *uses) {
            key += use.spec() + " as " + use.alias + "\n";
        }
    }
    return key;
}

const Fact* find_fact(const Facts& facts, std::string_view name)
{
    for (const auto& f : facts) {
        if (f.name == name) {
            return &f;
        }
    }
    return nullptr;
}

Fact* find_fact(Facts& facts, std::string_view name)
{
    for (auto& f : facts) {
        if (f.name == name) {
            return &f;
        }
    }
    return nullptr;
}

bool fact_holds(const Facts& facts, std::string_view name)
{
    const Fact* fact = find_fact(facts, name);
    return fact && !fact->values.empty() && fact->values.back() != "false";
}

const FactSpec* find_fact_spec(std::span<const FactSpec> specs, std::string_view name)
{
    for (const auto& s : specs) {
        if (s.name == name) {
            return &s;
        }
    }
    return nullptr;
}

std::optional<std::string> fact_value(
    const Facts& facts, std::span<const FactSpec> specs, std::string_view name)
{
    if (const Fact* f = find_fact(facts, name); f && !f->values.empty()) {
        return f->values.back();
    }
    if (const FactSpec* s = find_fact_spec(specs, name)) {
        return s->default_value;
    }
    return std::nullopt;
}

std::string_view fact_type_name(FactType type)
{
    switch (type) {
    case FactType::Values:
        return "values";
    case FactType::Bool:
        return "bool";
    case FactType::Text:
        return "text";
    case FactType::Element:
        return "element";
    case FactType::Elements:
        return "elements";
    }
    return "values";
}

FactValueKind fact_value_kind(FactType type)
{
    switch (type) {
    case FactType::Text:
        return FactValueKind::Text;
    case FactType::Element:
    case FactType::Elements:
        return FactValueKind::Element;
    case FactType::Values:
    case FactType::Bool:
        return FactValueKind::Word;
    }
    return FactValueKind::Word;
}

std::vector<ElementId> Model::descendants_of(std::string_view id) const
{
    std::vector<ElementId> result { std::string(id) };
    // A model read from JSON may have parents in a cycle: each id once, so the walk ends.
    std::set<std::string, std::less<>> seen { std::string(id) };
    for (std::size_t i = 0; i < result.size(); ++i) {
        // Copy: push_back below may reallocate `result`.
        const std::string current = result[i];
        for (const auto& el : elements) {
            if (el.parent && *el.parent == current && seen.insert(el.id).second) {
                result.push_back(el.id);
            }
        }
    }
    return result;
}

std::vector<ElementId> Model::removed_with(std::string_view id) const
{
    std::vector<ElementId> result = descendants_of(id);
    // What sits on each element. Most models have nothing on anything, and pay only this pass.
    std::map<std::string_view, std::vector<std::string_view>, std::less<>> sitting;
    for (const auto& el : elements) {
        if (el.on) {
            sitting[*el.on].push_back(el.id);
        }
    }
    if (sitting.empty()) {
        return result;
    }
    std::set<std::string, std::less<>> seen(result.begin(), result.end());
    for (std::size_t i = 0; i < result.size(); ++i) {
        auto it = sitting.find(result[i]);
        if (it == sitting.end()) {
            continue;
        }
        for (std::string_view on : it->second) {
            if (seen.contains(on)) {
                continue;
            }
            // `it` points into `sitting`, which does not change; `result` may reallocate here.
            for (auto& d : descendants_of(on)) {
                if (seen.insert(d).second) {
                    result.push_back(std::move(d));
                }
            }
        }
    }
    return result;
}

std::vector<RelationshipId> Model::lines_on(const std::set<std::string, std::less<>>& ids) const
{
    std::vector<RelationshipId> result;
    // Most models have no line on a line, and pay only this pass.
    bool any = false;
    for (const auto& r : relationships) {
        any = any || r.source.relationship || r.target.relationship;
    }
    if (!any) {
        return result;
    }
    std::set<std::string, std::less<>> gone = ids;
    // A pass per level of lines on lines; each pass adds at least one, or stops.
    for (bool added = true; added;) {
        added = false;
        for (const auto& r : relationships) {
            if (gone.contains(r.id)) {
                continue;
            }
            const bool on_gone = (r.source.relationship && gone.contains(*r.source.relationship))
                || (r.target.relationship && gone.contains(*r.target.relationship));
            if (!on_gone) {
                continue;
            }
            gone.insert(r.id);
            added = true;
        }
    }
    for (const auto& r : relationships) {
        if (gone.contains(r.id) && !ids.contains(r.id)) {
            result.push_back(r.id);
        }
    }
    return result;
}

bool Model::ends_on(std::string_view id, std::string_view target) const
{
    // Each line once, so a model read from JSON with a loop of its own still ends.
    std::set<std::string_view> seen;
    std::vector<std::string_view> todo { id };
    while (!todo.empty()) {
        const std::string_view at = todo.back();
        todo.pop_back();
        if (at == target) {
            return true;
        }
        if (!seen.insert(at).second) {
            continue;
        }
        const Relationship* r = relationships.find(at);
        if (!r) {
            continue;
        }
        for (const Endpoint* end : { &r->source, &r->target }) {
            if (end->relationship) {
                todo.emplace_back(*end->relationship);
            }
        }
    }
    return false;
}

bool is_within(std::string_view id, std::string_view ancestor)
{
    return id.starts_with(ancestor) && (id.size() == ancestor.size() || id[ancestor.size()] == '.');
}

bool Model::is_inside(std::string_view inner, std::string_view outer) const
{
    const Element* at = elements.find(inner);
    for (std::size_t step = 0; at && at->parent && step <= elements.size(); ++step) {
        if (*at->parent == outer) {
            return true;
        }
        at = elements.find(*at->parent);
    }
    return false;
}

std::map<ElementId, ElementId, std::less<>> Model::renamed_ids(
    std::string_view id, std::string_view to) const
{
    std::map<ElementId, ElementId, std::less<>> moved;
    for (auto& e : descendants_of(id)) {
        std::string now = is_within(e, id) ? std::string(to).append(e, id.size()) : e;
        moved.emplace(std::move(e), std::move(now));
    }
    return moved;
}

Element make_element(ElementId id, std::string kind, std::optional<std::string> name,
    std::optional<ElementId> parent)
{
    Element e;
    e.name = name ? *name : id;
    e.id = std::move(id);
    e.kind = std::move(kind);
    e.parent = std::move(parent);
    return e;
}

Relationship make_relationship(
    RelationshipId id, Endpoint source, Endpoint target, std::optional<std::string> label)
{
    Relationship r;
    r.id = std::move(id);
    r.source = std::move(source);
    r.target = std::move(target);
    r.label = std::move(label);
    return r;
}

View make_view(ViewId id, std::optional<ElementId> scope)
{
    View v;
    v.id = std::move(id);
    v.scope = std::move(scope);
    return v;
}

namespace {

    bool tagged(const std::vector<std::string>& tags, const std::optional<std::string>& tag)
    {
        return !tag || std::find(tags.begin(), tags.end(), *tag) != tags.end();
    }

    /// The cascade's levels (specificity) from the tag step on.
    constexpr int kTagLevel = 2, kKindTagLevel = 3, kNamedLevel = 4, kNamedTaggedLevel = 5;

    /// `*` 0, kind 1, tag 2, kind and tag 3: from the rule alone, no string compared.
    int specificity(const StyleRule& rule) { return (rule.kind ? 1 : 0) + (rule.tag ? 2 : 0); }
    /// How far down `lineage` a kind rule's kind sits: 0 for the kind written, 1 for its base, …;
    /// 0 for any other rule, and when there is no lineage.
    std::size_t distance(const StyleRule& rule, std::span<const std::string> lineage)
    {
        if (lineage.size() < 2 || !rule.kind) {
            return 0;
        }
        for (std::size_t i = 0; i < lineage.size(); ++i) {
            if (lineage[i] == *rule.kind) {
                return i;
            }
        }
        return 0;
    }
    /// Whether the rule names the item itself, by its id; such a rule comes after all others.
    bool names(const StyleRule& rule, const Element& element)
    {
        return rule.kind && *rule.kind == element.id;
    }
    bool names(const StyleRule& rule, const Relationship& relationship)
    {
        return rule.names_by_id() && *rule.kind == relationship.id;
    }
    /// The levels above, then 4 for a rule that names the element and 5 for one with a tag too.
    int specificity(const StyleRule& rule, const Element& element)
    {
        return specificity(rule) + (names(rule, element) ? 3 : 0);
    }

    /// The rules that apply to `item` drawn over `out`, least specific first; `notation` (a
    /// relationship kind's) goes over the general blocks (level 0) and under the rest.
    /// Calls `f` on every rule, or on the rules at `only` (ascending indices) when given.
    template <class F>
    void each_rule(const std::vector<StyleRule>& rules, const std::vector<std::size_t>* only, F&& f)
    {
        if (!only) {
            for (const auto& rule : rules) {
                f(rule);
            }
            return;
        }
        for (std::size_t i : *only) {
            f(rules[i]);
        }
    }

    /// Levels `from` to `to` only (4 and 5 are the blocks that name the item, without a tag and
    /// with one); `applied`, when given, is set when a rule applied.
    template <class Item>
    Style merged(const std::vector<StyleRule>& rules, const std::vector<std::size_t>* only,
        const Item& item, std::span<const std::string> lineage, Style out = { },
        const Style* notation = nullptr, int from = 0, int to = 5, bool* applied = nullptr)
    {
        auto apply = [&](const Style& style) {
            if (applied) {
                *applied = true;
            }
            for (const auto& [k, v] : style) {
                out.set(k, v);
            }
        };
        // Levels 0..3 test the integer first, so the id compare runs only for rules at that level.
        // A level with a kind goes from the farthest kind in the lineage to the kind written, so
        // that a rule for a kind wins over one for the kind it is built on.
        const std::size_t depth = std::max<std::size_t>(lineage.size(), 1);
        for (int level = from; level <= std::min(to, kKindTagLevel); ++level) {
            if (level == 1 && notation) {
                apply(*notation);
            }
            const bool by_kind = level == 1 || level == 3;
            for (std::size_t d = by_kind ? depth : 1; d-- > 0;) {
                each_rule(rules, only, [&](const StyleRule& rule) {
                    if (specificity(rule) == level && !names(rule, item)
                        && rule.applies_to(item, lineage)
                        && (!by_kind || depth == 1 || distance(rule, lineage) == d)) {
                        apply(rule.style);
                    }
                });
            }
        }
        for (bool with_tag : { false, true }) {
            if (const int level = with_tag ? kNamedTaggedLevel : kNamedLevel;
                level < from || level > to) {
                continue;
            }
            each_rule(rules, only, [&](const StyleRule& rule) {
                if (rule.tag.has_value() == with_tag && names(rule, item)
                    && rule.applies_to(item, lineage)) {
                    apply(rule.style);
                }
            });
        }
        return out;
    }

    void rule_shape(const std::vector<StyleRule>& rules, const std::vector<std::size_t>* only,
        Element& element, std::span<const std::string> lineage, int from = 0)
    {
        if (element.shape) {
            return;
        }
        const std::string* shape = nullptr;
        int level = -1;
        std::size_t nearest = 0;
        each_rule(rules, only, [&](const StyleRule& rule) {
            const std::string* s = rule.style.find("shape");
            if (!s || !rule.applies_to(element, lineage)) {
                return;
            }
            // The most specific rule wins (of two kind rules, the nearer kind's), and the later one
            // of two as specific.
            const int l = specificity(rule, element);
            if (l < from) {
                return;
            }
            const std::size_t d = distance(rule, lineage);
            if (l > level || (l == level && d <= nearest)) {
                shape = s;
                level = l;
                nearest = d;
            }
        });
        if (shape && !shape->empty()) {
            element.shape = *shape;
        }
    }

} // namespace

std::optional<SharedEnd> shared_end(const std::vector<const Relationship*>& lines)
{
    std::optional<SharedEnd> best;
    std::size_t most = 0;
    std::unordered_map<std::string_view, std::size_t> count; // one pass, not a scan per line
    count.reserve(lines.size());
    for (const bool target : { true, false }) {
        auto end = [&](const Relationship* r) -> const ElementId& {
            return target ? r->target.element : r->source.element;
        };
        count.clear();
        for (const Relationship* r : lines) {
            ++count[end(r)];
        }
        for (const Relationship* r : lines) { // the first written wins a tie
            if (const std::size_t n = count[end(r)]; n > most) {
                most = n;
                best = SharedEnd { end(r), target };
            }
        }
        if (most == lines.size()) {
            break; // every line shares it: no source can do better
        }
    }
    return best;
}

const ElementId* common_end(const std::vector<const Relationship*>& lines)
{
    if (lines.empty()) {
        return nullptr;
    }
    for (const ElementId* candidate :
        { &lines.front()->source.element, &lines.front()->target.element }) {
        if (std::ranges::all_of(lines, [&](const Relationship* r) {
                return r->source.element == *candidate || r->target.element == *candidate;
            })) {
            return candidate;
        }
    }
    return nullptr;
}

bool Relationship::line_in(std::string_view group) const
{
    return group != source.element && group != target.element
        && std::ranges::find(member_of, group) != member_of.end();
}

bool is_name(std::string_view s)
{
    auto letter
        = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
    return !s.empty() && letter(s[0]) && std::all_of(s.begin(), s.end(), [&](char c) {
        return letter(c) || (c >= '0' && c <= '9');
    });
}

bool is_clause_keyword(std::string_view name)
{
    // `in` is membership, `source` and `target` a line's ends and the words after them an end's
    // facts, which the parser reads as such wherever they stand; the top-level keywords, `port`,
    // `group` and `compartment` start statements. `attribute` and `method` are reserved for
    // compatibility: they were clauses before compartments, and UML's kinds still declare them.
    static constexpr std::string_view kWords[] = { "classifier", "shape", "tag", "description",
        "style", "prop", "attribute", "method", "multiplicity", "on", "in", "source", "target",
        "navigable", "not", "composite", "shared", "owned", "qualifier", "port", "group",
        "compartment", "kind", "use", "import", "model", "view", "theme", "scenario" };
    return std::ranges::find(kWords, name) != std::end(kWords);
}

const std::vector<std::string>& element_style_keys()
{
    static const std::vector<std::string> keys { "fill", "stroke", "strokeWidth", "dashed",
        "dashPattern", "rounded", "opacity", "fontColor", "fontSize", "fontStyle", "bold", "italic",
        "lineFontStyles", "fontRuns", "align", "verticalAlign", "labelPosition",
        "verticalLabelPosition", "spacingTop", "spacingLeft", "spacingRight", "spacingBottom",
        "boundedLbl", "size", "direction", "tabWidth", "tabHeight", "tabPosition", "jettyWidth",
        "jettyHeight", "participant", "lifelineDashed", "anchor", "anchorOffset", "horizontal",
        "aspect", "whiteSpace", "abstract", "interface", "iconBackground", "bodyFill", "side",
        "gatewayMarker", "double", "fontFamily", "labelAt", "kindText" };
    return keys;
}

bool is_item_style_key(std::string_view key)
{
    static constexpr std::array<std::string_view, 6> kKeys { "labelAt", "labelOffset", "anchor",
        "anchorOffset", "fontRuns", "lineFontStyles" };
    return std::ranges::find(kKeys, key) != kKeys.end();
}

bool is_number_list_key(std::string_view key)
{
    return is_place_key(key) || key == "lineFontStyles";
}

bool is_align_word(std::string_view key, std::string_view value)
{
    return key == "align" ? value == "left" || value == "center" || value == "right"
                          : value == "top" || value == "middle" || value == "bottom";
}

bool is_place_key(std::string_view key)
{
    return key == "labelAt" || key == "labelOffset" || key == "anchor" || key == "anchorOffset";
}

std::optional<LabelSpot> label_spot_of(std::string_view word)
{
    if (word == "start") {
        return LabelSpot::Start;
    }
    if (word == "middle") {
        return LabelSpot::Middle;
    }
    if (word == "end") {
        return LabelSpot::End;
    }
    if (word == "inside") {
        return LabelSpot::Inside;
    }
    if (word == "outside") {
        return LabelSpot::Outside;
    }
    return std::nullopt;
}

bool is_element_style_key(std::string_view word)
{
    const auto& keys = element_style_keys();
    return std::find(keys.begin(), keys.end(), word) != keys.end();
}

bool is_compartment_name(std::string_view word)
{
    // An element's and a line's clauses and a line's end facts, the statements a word on a line of
    // its own starts
    // (`group "Build" { … }`, `use "…"`, `import "…"`, `view …`), and the kind body's own word:
    // each reads as itself wherever a compartment's line is written.
    static constexpr std::string_view kTaken[] = { "classifier", "shape", "tag", "description",
        "style", "prop", "multiplicity", "on", "in", "source", "target", "navigable", "not",
        "composite", "shared", "owned", "qualifier", "group", "use", "import", "model", "view",
        "theme", "kind", "compartment" };
    if (!is_name(word)
        || std::find(std::begin(kTaken), std::end(kTaken), word) != std::end(kTaken)) {
        return false;
    }
    // A style key and its value are a look written on the declaration.
    return !is_element_style_key(word);
}

bool ends_a_group_list(std::string_view word)
{
    static constexpr std::string_view kWords[] = { "classifier", "shape", "tag", "description",
        "style", "prop", "on", "in", "source", "target", "multiplicity", "navigable", "not",
        "composite", "shared", "owned", "qualifier" };
    return std::find(std::begin(kWords), std::end(kWords), word) != std::end(kWords);
}

/// A scope's prefixes, innermost first, as Lowering::resolve tries them.
std::vector<std::string_view> scope_prefixes(std::string_view scope)
{
    std::vector<std::string_view> prefixes;
    prefixes.reserve(static_cast<std::size_t>(std::count(scope.begin(), scope.end(), '.')) + 2);
    for (std::string_view p = scope;;) {
        prefixes.push_back(p);
        if (p.empty()) {
            break;
        }
        auto dot = p.rfind('.');
        p = dot == std::string_view::npos ? std::string_view() : p.substr(0, dot);
    }
    return prefixes;
}

std::string Model::name_in_scope(
    const std::vector<std::string_view>& prefixes, const ElementId& id, NameUse use) const
{
    // Whether `full` names an element, which resolve would take first.
    auto claims = [&](const std::string& full) { return elements.contains(full); };
    for (std::size_t i = 0; i < prefixes.size(); ++i) {
        std::string_view p = prefixes[i];
        if (!p.empty() && !(id.size() > p.size() && id.starts_with(p) && id[p.size()] == '.')) {
            continue;
        }
        std::string rel = p.empty() ? id : id.substr(p.size() + 1);
        bool shadowed = false;
        for (std::size_t j = 0; j < i && !shadowed; ++j) {
            shadowed = claims(std::string(prefixes[j]) + "." + rel);
        }
        // A scenario step keeps a bare `lost`, `found` or `new` longer (a message end reads the
        // first two as keywords, and `new` before a name), and an `in` list after its first group
        // ends at a clause's word: keep a longer path.
        const bool keyword
            = use == NameUse::Step && (rel == "lost" || rel == "found" || rel == "new");
        if (!shadowed && !keyword && !(use == NameUse::LaterGroup && ends_a_group_list(rel))) {
            return rel;
        }
    }
    return anchored_at_root(id);
}

std::optional<std::string_view> root_anchored(std::string_view written)
{
    if (written.size() > 1 && written.front() == '.') {
        return written.substr(1);
    }
    return std::nullopt;
}

bool is_root_anchored(const std::vector<std::string>& path)
{
    return path.size() > 1 && path.front().empty();
}

std::string anchored_at_root(std::string_view id)
{
    std::string out;
    out.reserve(id.size() + 1);
    out += '.';
    out += id;
    return out;
}

std::optional<ElementId> Model::resolve_in_scope(
    const std::vector<std::string_view>& prefixes, std::string_view written) const
{
    if (auto full = root_anchored(written)) {
        return elements.contains(*full) ? std::optional<ElementId>(*full) : std::nullopt;
    }
    for (std::string_view p : prefixes) {
        std::string full
            = p.empty() ? std::string(written) : std::string(p) + "." + std::string(written);
        if (elements.contains(full)) {
            return full;
        }
    }
    return std::nullopt;
}

std::optional<std::string> clause_meant(std::string_view word, bool near)
{
    static constexpr std::pair<std::string_view, std::string_view> kClauses[]
        = { { "tech", "classifier" }, { "technology", "classifier" },
              { "stereotype", "classifier" }, { "desc", "description" }, { "property", "prop" },
              { "properties", "prop" }, { "tags", "tag" }, { "styles", "style" } };
    static constexpr std::string_view kWords[]
        = { "classifier", "shape", "tag", "description", "style", "prop" };
    for (const auto& [from, to] : kClauses) {
        if (word == from) {
            return std::string(to);
        }
    }
    return near ? closest(word, kWords) : std::nullopt;
}

std::string table_parts(std::string_view drawn)
{
    return drawn == "table" ? "its rows are elements inside it"
                            : "the rows set in under it are elements inside it";
}

std::string no_compartment_message(std::string_view kind, std::string_view word,
    const std::vector<std::string>& names, std::string_view drawn)
{
    const std::string k(kind), w(word);
    // A table's rows are elements inside it, and so are the rows set in under a row: a line in a
    // compartment, even one the kind declares, is never drawn. A misspelt clause gets its own hint.
    if ((drawn == "table" || drawn == "row")
        && (!clause_meant(word) || std::find(names.begin(), names.end(), word) != names.end())) {
        return "\"" + k + "\" is drawn as a " + std::string(drawn)
            + ", which takes no compartment lines: " + table_parts(drawn) + "; \"" + w
            + "\" cannot be one";
    }
    if (auto near = closest(word, names)) {
        return "\"" + k + "\" has no compartment \"" + w + "\"; did you mean " + *near + "?";
    }
    // A clause misspelled or misnamed reads as a compartment's line: say which clause it is.
    if (auto clause = clause_meant(word)) {
        return "Unknown clause \"" + w + "\"; did you mean " + *clause + "?";
    }
    if (names.empty()) {
        std::string out = "Unknown clause \"" + w + "\": \"" + k + "\" has no compartments";
        // Members written on any element before kinds declared them.
        if (word == "attribute" || word == "method") {
            return out + "; a class of the uml library has " + w + " lines";
        }
        return out + "; a kind of your own can declare one: compartment " + w;
    }
    std::string list;
    for (const auto& n : names) {
        list += (list.empty() ? "" : ", ") + n;
    }
    return "\"" + k + "\" has no compartment \"" + w + "\"; its compartments are " + list;
}

const std::vector<std::string>* Element::compartment_lines(std::string_view compartment) const
{
    for (const auto& c : compartments) {
        if (c.name == compartment) {
            return &c.lines;
        }
    }
    return nullptr;
}

void Element::add_compartment_line(std::string_view compartment, std::string line)
{
    for (auto& c : compartments) {
        if (c.name == compartment) {
            c.lines.push_back(std::move(line));
            return;
        }
    }
    compartments.push_back({ std::string(compartment), { std::move(line) } });
}

void Element::set_compartment_lines(std::string_view compartment, std::vector<std::string> lines)
{
    auto it = std::find_if(compartments.begin(), compartments.end(),
        [&](const Compartment& c) { return c.name == compartment; });
    if (lines.empty()) {
        if (it != compartments.end()) {
            compartments.erase(it);
        }
    } else if (it != compartments.end()) {
        it->lines = std::move(lines);
    } else {
        compartments.push_back({ std::string(compartment), std::move(lines) });
    }
}

std::vector<std::string> declared_compartments(
    const std::vector<KindDef>& kinds, std::string_view kind)
{
    // The chain from `kind` to its furthest declared base, stopping at a cycle.
    std::vector<const KindDef*> chain;
    for (const KindDef* def = find_kind(kinds, kind); def;
        def = def->base ? find_kind(kinds, *def->base) : nullptr) {
        if (std::find(chain.begin(), chain.end(), def) != chain.end()) {
            break;
        }
        chain.push_back(def);
    }
    std::vector<std::string> out;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        for (const auto& name : (*it)->compartments) {
            if (std::find(out.begin(), out.end(), name) == out.end()) {
                out.push_back(name);
            }
        }
    }
    return out;
}

bool is_dotted_name(std::string_view s)
{
    for (std::size_t from = 0;;) {
        auto dot = s.find('.', from);
        if (!is_name(s.substr(
                from, dot == std::string_view::npos ? std::string_view::npos : dot - from))) {
            return false;
        }
        if (dot == std::string_view::npos) {
            return true;
        }
        from = dot + 1;
    }
}

std::string library_named(const std::optional<std::vector<LibraryUse>>& uses, std::string_view ref)
{
    auto dot = ref.find(':');
    if (dot == std::string_view::npos || !uses) {
        return std::string(ref);
    }
    for (const auto& use : *uses) {
        if (use.alias == ref.substr(0, dot)) {
            return use.name + std::string(ref.substr(dot));
        }
    }
    return std::string(ref);
}

const KindDef* find_kind(const std::vector<KindDef>& kinds, std::string_view name)
{
    auto it = std::find_if(
        kinds.begin(), kinds.end(), [&](const KindDef& k) { return k.name == name; });
    return it == kinds.end() ? nullptr : &*it;
}

void apply_declared_kind(const std::vector<KindDef>& kinds, Element& element)
{
    if (kinds.empty() || !element.declared_kinds.empty()) {
        return;
    }
    const KindDef* def = find_kind(kinds, element.kind);
    if (!def) {
        return;
    }
    std::optional<std::string> shape;
    while (def) {
        if (std::find(element.declared_kinds.begin(), element.declared_kinds.end(), def->name)
            != element.declared_kinds.end()) {
            break; // a cycle: `kind a = b`, `kind b = a`
        }
        element.declared_kinds.push_back(def->name);
        if (!shape) {
            shape = def->shape;
        }
        if (!def->base) {
            break;
        }
        const KindDef* next = find_kind(kinds, *def->base);
        if (!next) {
            element.kind = *def->base;
        }
        def = next;
    }
    if (!element.shape) {
        element.shape = std::move(shape);
    }
    if (element.compartments.size() > 1) {
        element.order_compartments(declared_compartments(kinds, element.declared_kinds.front()));
    }
}

void Element::order_compartments(const std::vector<std::string>& order)
{
    if (compartments.size() < 2 || order.empty()) {
        return;
    }
    auto rank = [&](const Compartment& c) {
        return static_cast<std::size_t>(
            std::find(order.begin(), order.end(), c.name) - order.begin());
    };
    std::stable_sort(compartments.begin(), compartments.end(),
        [&](const Compartment& a, const Compartment& b) { return rank(a) < rank(b); });
}

bool is_drawio_theme(const std::optional<std::string>& theme, const std::vector<ThemeDef>& declared)
{
    // As resolve_theme follows `extends`: the last declaration of a name wins, a theme without
    // `extends` extends `default`, and a cycle is no theme. A built-in name ends the chain.
    if (!theme) {
        return false;
    }
    std::string_view name = *theme;
    for (int depth = 0; depth <= kMaxThemeExtends; ++depth) {
        const auto def = std::find_if(
            declared.rbegin(), declared.rend(), [&](const ThemeDef& d) { return d.name == name; });
        if (def == declared.rend()) {
            return name == kDrawioTheme;
        }
        name = def->base ? std::string_view(*def->base) : std::string_view("default");
    }
    return false;
}

ImportedLooks::ImportedLooks(const std::vector<StyleRule>& rules, const std::vector<KindDef>& kinds,
    KindBaseResolver library)
    : index_(rules, kinds, std::move(library))
{
}

template <class Item>
std::optional<Style> ImportedLooks::fold(
    const Item& item, std::string_view kind, std::optional<Style> own)
{
    const std::vector<StyleRule>& rules = index_.rules();
    const auto& lineage = index_.lineage(kind);
    bool applied = false;
    Style out;
    // Tag blocks, then kind-and-tag blocks (levels 2 and 3), are the same for every item of one
    // kind and tag list, so they are merged once for each.
    if (!item.tags.empty()) {
        auto& by_kind = cache_[std::is_same_v<Item, Element> ? 0 : 1];
        auto k = by_kind.find(kind);
        if (k == by_kind.end()) {
            k = by_kind.emplace(std::string(kind), Cache::mapped_type { }).first;
        }
        auto it = k->second.find(item.tags);
        if (it == k->second.end()) {
            std::vector<std::size_t> only;
            index_.candidates(lineage, { }, item.tags, only);
            bool any = false;
            Style tagged
                = merged(rules, &only, item, lineage, { }, nullptr, kTagLevel, kKindTagLevel, &any);
            // Where one item's label or box is, only a block that names it says.
            for (const std::string_view key : { "labelOffset", "anchor", "anchorOffset" }) {
                tagged.erase(key);
            }
            if (const std::string* at = tagged.find("labelAt"); at && !is_label_spot(*at)) {
                tagged.erase("labelAt");
            }
            any = any && !tagged.empty();
            it = k->second
                     .emplace(
                         item.tags, any ? std::optional<Style>(std::move(tagged)) : std::nullopt)
                     .first;
        }
        if (it->second) {
            out = *it->second;
            applied = true;
        }
    }
    // Without one, it is an item added by hand or one read as a library's kind: a block that names
    // it changes what it says and nothing else, as under any theme.
    if (!applied) {
        return own;
    }
    // A library's shape alone leaves the item to the library's drawing, its name under it (an AWS
    // user's icon); with any other key it is a draw.io cell drawn with that artwork.
    if (!own && out.size() == 1) {
        const std::string* shape = out.find("shape");
        if (shape && shape->find(':') != std::string::npos) {
            return std::nullopt;
        }
    }
    // Then the blocks that name it, without a tag and with one of its tags (levels 4 and 5).
    if (const std::vector<std::size_t>* named = index_.named(item.id)) {
        out = merged(rules, named, item, lineage, std::move(out), nullptr, kNamedLevel,
            kNamedTaggedLevel, nullptr);
    }
    if (own) {
        for (const auto& [k, v] : *own) {
            out.set(k, v);
        }
    }
    return out;
}

std::optional<Style> ImportedLooks::look(const Element& element, std::optional<Style> own)
{
    return fold(element, element.written_kind(), std::move(own));
}
std::optional<Style> ImportedLooks::look(const Relationship& relationship, std::optional<Style> own)
{
    return fold(relationship,
        relationship.kind ? std::string_view(*relationship.kind) : std::string_view(),
        std::move(own));
}

NamedLooks::NamedLooks(const std::vector<StyleRule>& rules)
    : rules_(rules)
{
    for (const StyleRule& rule : rules) {
        if (rule.target == StyleTarget::Elements && rule.kind
            && std::ranges::any_of(
                rule.style, [](const auto& entry) { return is_item_style_key(entry.first); })) {
            by_name_[*rule.kind].push_back(&rule);
        }
    }
}

template <class Item>
const StyleRule* NamedLooks::saying(const Item& item, std::string_view key) const
{
    if (by_name_.empty()) {
        return nullptr;
    }
    const auto named = by_name_.find(item.id);
    if (named == by_name_.end()) {
        return nullptr;
    }
    const StyleRule* plain = nullptr;
    const StyleRule* with_tag = nullptr;
    for (const StyleRule* rule : named->second) {
        if (rule->style.find(key) && tagged(item.tags, rule->tag)) {
            (rule->tag ? with_tag : plain) = rule;
        }
    }
    return with_tag ? with_tag : plain;
}

template <class Item>
const std::string* NamedLooks::value(const Item& item, std::string_view key) const
{
    if (item.style) {
        if (const std::string* own = item.style->find(key)) {
            return own;
        }
    }
    const StyleRule* rule = saying(item, key);
    return rule ? rule->style.find(key) : nullptr;
}

std::optional<std::size_t> NamedLooks::block(const Element& element, std::string_view key) const
{
    const StyleRule* rule = saying(element, key);
    return rule ? std::optional(static_cast<std::size_t>(rule - rules_.data())) : std::nullopt;
}

const std::string* NamedLooks::find(const Element& element, std::string_view key) const
{
    return value(element, key);
}
const std::string* NamedLooks::find(const Relationship& relationship, std::string_view key) const
{
    return value(relationship, key);
}

bool StyleRule::applies_to(const Element& element, std::span<const std::string> lineage) const
{
    // A rule picks the elements of its kind and of every kind built on it, or the element by its
    // id. No id is a kind's name, so the two never meet.
    return target == StyleTarget::Elements
        && (!kind || *kind == element.id || in_lineage(lineage, element.written_kind(), *kind))
        && tagged(element.tags, tag);
}

bool StyleRule::applies_to(
    const Relationship& relationship, std::span<const std::string> lineage) const
{
    // `style relationship async { … }` picks the relationships of that kind and of the kinds built
    // on it; a bare name picks the one relationship of that name (`style checkout { … }` for
    // `checkout = a -> b`); `style relationship` alone picks every relationship.
    if (!tagged(relationship.tags, tag)) {
        return false;
    }
    if (target == StyleTarget::Relationships) {
        return !kind || (relationship.kind && in_lineage(lineage, *relationship.kind, *kind));
    }
    return names(*this, relationship);
}

Style rule_style(const std::vector<StyleRule>& rules, const Element& element,
    std::span<const std::string> lineage)
{
    return merged(rules, nullptr, element, lineage);
}
Style rule_style(const std::vector<StyleRule>& rules, const Element& element, Style base,
    std::span<const std::string> lineage)
{
    return merged(rules, nullptr, element, lineage, std::move(base));
}
Style rule_style(const std::vector<StyleRule>& rules, const Relationship& relationship,
    const Style& kind, std::span<const std::string> lineage)
{
    // `style relationship` blocks, then the kind's notation over them (a block for every line
    // leaves an inheritance's triangle alone), then kind and tag blocks.
    return merged(rules, nullptr, relationship, lineage, { }, &kind);
}

void apply_rule_shape(
    const std::vector<StyleRule>& rules, Element& element, std::span<const std::string> lineage)
{
    rule_shape(rules, nullptr, element, lineage);
}

const std::vector<KindDef>& RuleIndex::no_kinds()
{
    static const std::vector<KindDef> none;
    return none;
}

RuleIndex::RuleIndex(const std::vector<StyleRule>& rules, const std::vector<KindDef>& kinds,
    KindBaseResolver library)
    : rules_(&rules)
    , kinds_(&kinds)
    , library_(std::move(library))
{
    named_.reserve(rules.size());
    tagged_.reserve(rules.size());
    for (std::size_t i = 0; i < rules.size(); ++i) {
        if (rules[i].kind) {
            named_[*rules[i].kind].push_back(i);
        } else if (rules[i].tag) {
            tagged_[*rules[i].tag].push_back(i);
        } else {
            unnamed_.push_back(i);
        }
    }
}

const std::vector<std::size_t>* RuleIndex::named(std::string_view name) const
{
    auto it = named_.find(name);
    return it == named_.end() ? nullptr : &it->second;
}

const std::vector<std::string>& RuleIndex::lineage(std::string_view kind) const
{
    static const std::vector<std::string> none;
    if (kind.empty()) {
        return none;
    }
    auto it = lineages_.find(kind);
    if (it == lineages_.end()) {
        it = lineages_.emplace(std::string(kind), kind_lineage(*kinds_, kind, library_)).first;
    }
    return it->second;
}

void RuleIndex::candidates(std::span<const std::string> lineage, std::string_view id,
    std::span<const std::string> tags, std::vector<std::size_t>& out) const
{
    out.assign(unnamed_.begin(), unnamed_.end());
    auto add = [&](const auto& map, std::string_view name) {
        if (name.empty()) {
            return;
        }
        if (auto it = map.find(name); it != map.end()) {
            out.insert(out.end(), it->second.begin(), it->second.end());
        }
    };
    for (const auto& kind : lineage) {
        add(named_, kind);
    }
    // An id is never a kind's name in a valid document; one that is must not add its rules twice.
    if (std::find(lineage.begin(), lineage.end(), id) == lineage.end()) {
        add(named_, id);
    }
    // Only the tag blocks of its own tags: an import writes a block per look, about one for every
    // few items, and visiting them all for each item would grow with items times looks.
    // An empty tag is a tag (`tag ""`); only an empty id or kind means none, so no guard here.
    for (const auto& tag : tags) {
        if (auto it = tagged_.find(tag); it != tagged_.end()) {
            out.insert(out.end(), it->second.begin(), it->second.end());
        }
    }
    // Each list is ascending; joined, they are sorted again (they are short) for document order,
    // and a tag written twice adds its blocks once.
    std::sort(out.begin(), out.end());
    if (tags.size() > 1) {
        out.erase(std::unique(out.begin(), out.end()), out.end());
    }
}

namespace {

    /// The rules' blocks from level `from`, with `between`'s tag and kind-and-tag rules (a theme's,
    /// say) after the rules' kind step and before their tag step.
    template <class Item>
    Style layered(const RuleIndex& rules, const RuleIndex* between, const Item& item,
        std::string_view kind, Style out, const Style* notation, int from)
    {
        std::vector<std::size_t> only;
        const auto& lineage = rules.lineage(kind);
        rules.candidates(lineage, item.id, item.tags, only);
        if (!between) {
            return merged(rules.rules(), &only, item, lineage, std::move(out), notation, from);
        }
        out = merged(rules.rules(), &only, item, lineage, std::move(out), notation, from, 1);
        std::vector<std::size_t> theirs;
        const auto& their_lineage = between->lineage(kind);
        between->candidates(their_lineage, item.id, item.tags, theirs);
        out = merged(between->rules(), &theirs, item, their_lineage, std::move(out), nullptr,
            kTagLevel, kKindTagLevel);
        return merged(rules.rules(), &only, item, lineage, std::move(out), nullptr, kTagLevel);
    }

} // namespace

Style rule_style(
    const RuleIndex& rules, const Element& element, Style base, const RuleIndex* between)
{
    if (const InstanceLook* instance = element.instance.look.get()) {
        // Styled as what it is an instance of, then the blocks for the instance as written from the
        // kind step on (the `*` blocks are in that element's look already), a kind declared on it
        // first, as a declared kind's look is.
        const Element& written = instance->written;
        return layered(rules, between, written, written.written_kind(),
            rule_style(rules, *instance->of, std::move(base), between),
            instance->declared.empty() ? nullptr : &instance->declared, 1);
    }
    return layered(rules, between, element, element.written_kind(), std::move(base), nullptr, 0);
}
Style rule_style(const RuleIndex& rules, const Relationship& relationship, const Style& kind,
    const RuleIndex* between)
{
    return layered(rules, between, relationship,
        relationship.kind ? std::string_view(*relationship.kind) : std::string_view(), { }, &kind,
        0);
}
void apply_rule_shape(const RuleIndex& rules, Element& element, int from)
{
    if (element.shape) {
        return;
    }
    std::vector<std::size_t> only;
    const auto& lineage = rules.lineage(element.written_kind());
    rules.candidates(lineage, element.id, element.tags, only);
    rule_shape(rules.rules(), &only, element, lineage, from);
}

bool InstanceOf::operator==(const InstanceOf& other) const
{
    return look == other.look || (look && other.look && *look == *other.look);
}

bool InstanceLook::operator==(const InstanceLook& other) const
{
    return written == other.written && declared == other.declared
        && (of == other.of || (of && other.of && *of == *other.of));
}

Style declared_kind_style(const std::vector<KindDef>& kinds, std::span<const std::string> declared)
{
    Style out;
    for (auto it = declared.rbegin(); it != declared.rend(); ++it) {
        if (const KindDef* def = find_kind(kinds, *it)) {
            for (const auto& [k, v] : def->style) {
                out.set(k, v);
            }
        }
    }
    return out;
}

KindBaseResolver first_of(KindBaseResolver first, KindBaseResolver then)
{
    if (!first) {
        return then;
    }
    if (!then) {
        return first;
    }
    const auto both = std::make_shared<const std::pair<KindBaseResolver, KindBaseResolver>>(
        std::move(first), std::move(then));
    return { [both](const std::string& kind) {
                auto base = both->first(kind);
                return base ? base : both->second(kind);
            },
        [both](const std::string& kind) {
            return both->first.is_closed(kind) || both->second.is_closed(kind);
        },
        [both](const std::string& kind) -> std::optional<bool> {
            for (const KindBaseResolver* from : { &both->first, &both->second }) {
                if (const auto said = from->can_contain ? from->can_contain(kind) : std::nullopt) {
                    return said;
                }
            }
            return std::nullopt;
        } };
}

std::vector<std::string> kind_lineage(
    const std::vector<KindDef>& kinds, std::string_view kind, const KindBaseResolver& library)
{
    std::vector<std::string> out;
    std::string next(kind);
    while (!next.empty() && next != kRelationshipBase
        && std::find(out.begin(), out.end(), next) == out.end()) {
        out.push_back(next);
        if (const KindDef* def = find_kind(kinds, next)) {
            next = def->base.value_or(std::string());
        } else if (library && next.find(':') != std::string::npos) {
            next = library(next).value_or(std::string());
        } else {
            break;
        }
    }
    return out;
}

bool has_element_drawn_as_note(const Model& model)
{
    return std::ranges::any_of(model.elements, [&](const Element& e) {
        std::string_view kind = e.kind;
        // Declared kinds only, so a loop of bases ends after as many steps as there are of them.
        for (std::size_t step = 0; step <= model.kinds.size() && !kind.empty(); ++step) {
            if (kind == kNoteBase) {
                return true;
            }
            const KindDef* def = find_kind(model.kinds, kind);
            if (!def || !def->base) {
                return false;
            }
            kind = *def->base;
        }
        return false;
    });
}

namespace {

    /// Calls `visit` with `kind` and each kind it is built on, nearest first, until it returns
    /// true: kind_lineage's steps without keeping them, as only a library's base is a new string.
    /// A loop of bases ends after as many steps as there are declared kinds, plus a library
    /// chain's longest; what is deeper in a library is not visited.
    template <class Visit>
    void walk_kind_lineage(const std::vector<KindDef>& kinds, std::string_view kind,
        const KindBaseResolver& library, Visit&& visit)
    {
        constexpr std::size_t kMaxLibraryDepth = 16;
        std::string owned;
        for (std::size_t step = 0;
            step <= kinds.size() + kMaxLibraryDepth && !kind.empty() && kind != kRelationshipBase;
            ++step) {
            if (visit(kind)) {
                return;
            }
            if (const KindDef* def = find_kind(kinds, kind)) {
                if (!def->base) {
                    return;
                }
                kind = *def->base;
            } else if (library && kind.find(':') != std::string_view::npos) {
                auto base = library(std::string(kind));
                if (!base) {
                    return;
                }
                owned = std::move(*base);
                kind = owned;
            } else {
                return;
            }
        }
    }

} // namespace

bool is_port_kind(
    const std::vector<KindDef>& kinds, std::string_view kind, const KindBaseResolver& library)
{
    bool port = false;
    walk_kind_lineage(kinds, kind, library, [&](std::string_view k) {
        port = k == kPortKind;
        return port;
    });
    return port;
}

bool can_contain(
    const std::vector<KindDef>& kinds, std::string_view kind, const KindBaseResolver& library)
{
    static constexpr std::array<std::string_view, 5> kHoldNothing { "person", "decision", "start",
        "end", kPortKind };
    // The nearest answer, `true` unless the kind turns out to be a port further up.
    std::optional<bool> can;
    walk_kind_lineage(kinds, kind, library, [&](std::string_view k) {
        if (k == kPortKind) {
            can = false;
        } else if (!can && k.find(':') == std::string_view::npos) {
            // A declared kind cannot take a built-in's name, so the name is the built-in's.
            if (std::ranges::find(kHoldNothing, k) != kHoldNothing.end()) {
                can = false;
            }
        } else if (!can && library.can_contain) {
            can = library.can_contain(std::string(k));
        }
        return can == false;
    });
    return can.value_or(true);
}

namespace {

    /// is_kind_name without the kinds in use, which callers look up in their own way.
    bool is_fixed_kind_name(const Model& model, std::string_view name)
    {
        // `tag` too: a selector reads it as the start of a tag.
        if (name == kRelationshipBase || name == kAsyncKind || name == kTagKeyword
            || name == kNoteBase) {
            return true;
        }
        if (std::find(std::begin(kBuiltinKinds), std::end(kBuiltinKinds), name)
            != std::end(kBuiltinKinds)) {
            return true;
        }
        if (model.libraries) {
            for (const auto& use : *model.libraries) {
                if (use.alias == name) {
                    return true;
                }
            }
        }
        return find_kind(model.kinds, name) != nullptr;
    }

} // namespace

bool Model::is_kind_name(std::string_view name) const
{
    return is_fixed_kind_name(*this, name) || kind_in_use(name);
}

bool Model::is_kind_name(std::string_view name, const NameSet& in_use) const
{
    return is_fixed_kind_name(*this, name) || in_use.contains(name);
}

bool is_relationship_kind(const std::vector<KindDef>& kinds, std::string_view name)
{
    // At most one step per declared kind, so a cycle of bases ends.
    for (std::size_t n = 0; n <= kinds.size(); ++n) {
        if (name == kAsyncKind) {
            return true;
        }
        const KindDef* def = find_kind(kinds, name);
        if (!def || !def->base) {
            return false;
        }
        if (*def->base == kRelationshipBase) {
            return true;
        }
        name = *def->base;
    }
    return false;
}

std::string kind_root(const std::vector<KindDef>& kinds, std::string_view kind)
{
    for (std::size_t n = 0; n <= kinds.size(); ++n) { // a cycle stops after every kind
        const KindDef* def = find_kind(kinds, kind);
        if (!def || !def->base) {
            break;
        }
        kind = *def->base;
    }
    return std::string(kind);
}

std::string relationship_kind_root(const std::vector<KindDef>& kinds, std::string_view kind)
{
    return kind_root(kinds, kind);
}

Style relationship_kind_style(const std::vector<KindDef>& kinds,
    const std::optional<std::string>& kind, const RelationshipKindResolver& library)
{
    Style out;
    if (!kind) {
        return out;
    }
    // The chain from the kind as written down to its root; the root's look goes first.
    std::vector<const KindDef*> chain;
    std::string_view name = *kind;
    while (const KindDef* def = find_kind(kinds, name)) {
        if (std::find(chain.begin(), chain.end(), def) != chain.end()) {
            break; // a cycle of bases
        }
        chain.push_back(def);
        if (!def->base) {
            break;
        }
        name = *def->base;
    }
    if (chain.empty() || (chain.back()->base && !find_kind(kinds, *chain.back()->base))) {
        if (name == kAsyncKind) {
            out.set("dashed", "1");
        } else if (library && name.find(':') != std::string_view::npos) {
            if (auto style = library(std::string(name))) {
                for (const auto& [k, v] : *style) {
                    out.set(k, v);
                }
            }
        }
    }
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        for (const auto& [k, v] : (*it)->style) {
            out.set(k, v);
        }
    }
    return out;
}

RelationshipEnd RelationshipEnd::over_preset(const RelationshipEnd& preset) const
{
    RelationshipEnd out = preset;
    if (role) {
        out.role = role;
    }
    if (multiplicity) {
        out.multiplicity = multiplicity;
    }
    if (navigable) {
        out.navigable = navigable;
    }
    if (aggregation != Aggregation::None) {
        out.aggregation = aggregation;
    }
    out.owned = out.owned || owned;
    if (!qualifiers.empty()) {
        out.qualifiers = qualifiers;
    }
    return out;
}

bool is_arrowhead(std::string_view arrow, std::optional<std::string_view> fill)
{
    if (arrow.ends_with("Thin")) {
        arrow.remove_suffix(4);
    }
    return arrow == "classic" || arrow == "open" || (arrow == "block" && fill != "0");
}

void put_end_arrows(Style& look, const RelationshipEnd& source, const RelationshipEnd& target)
{
    auto put = [&](const RelationshipEnd& end, const char* arrow, const char* fill) {
        if (end.aggregation != Aggregation::None) {
            look.set(arrow, "diamondThin");
            look.set(fill, end.aggregation == Aggregation::Composite ? "1" : "0");
        } else if (end.navigable) {
            look.set(arrow, *end.navigable ? "open" : "cross");
            look.set(fill, "1");
        }
    };
    put(source, "startArrow", "startFill");
    put(target, "endArrow", "endFill");
}

std::optional<std::pair<RelationshipEnd, RelationshipEnd>> kind_ends(
    const std::vector<KindDef>& kinds, std::string_view kind,
    const RelationshipEndsResolver& library)
{
    if (!library) {
        return std::nullopt;
    }
    // Declared kinds preset no ends of their own (yet): the library kind they come down to does.
    std::string root = relationship_kind_root(kinds, kind);
    if (root.find(':') == std::string::npos) {
        return std::nullopt;
    }
    return library(root);
}

std::optional<LineNotation> kind_line_notation(
    const std::vector<KindDef>& kinds, std::string_view kind, const LineNotationResolver& library)
{
    if (!library) {
        return std::nullopt;
    }
    const std::string root = relationship_kind_root(kinds, kind);
    if (root.find(':') == std::string::npos) {
        return std::nullopt;
    }
    return library(root);
}

std::pair<RelationshipEnd, RelationshipEnd> effective_ends(const std::vector<KindDef>& kinds,
    const Relationship& r, const RelationshipEndsResolver& library)
{
    auto preset = r.kind ? kind_ends(kinds, *r.kind, library) : std::nullopt;
    if (!preset) {
        return { r.source_end, r.target_end };
    }
    return { r.source_end.over_preset(preset->first), r.target_end.over_preset(preset->second) };
}

bool Model::kind_in_use(std::string_view name) const
{
    return find_kind(kinds, name)
        || std::any_of(
            elements.begin(), elements.end(), [&](const Element& e) { return e.kind == name; })
        || std::any_of(relationships.begin(), relationships.end(),
            [&](const Relationship& r) { return r.kind == name; });
}

NameSet Model::kinds_in_use() const
{
    NameSet out;
    for (const auto& k : kinds) {
        out.insert(k.name);
    }
    for (const auto& e : elements) {
        out.insert(e.kind);
    }
    for (const auto& r : relationships) {
        if (r.kind) {
            out.insert(*r.kind);
        }
    }
    return out;
}

bool Model::id_taken(std::string_view id) const
{
    const std::string_view name = last_name(id);
    // The text refuses a kind's name at any level, judged on the last part of the id.
    if (elements.contains(id) || scenarios.contains(id) || relationships.contains(id)
        || is_kind_name(name)) {
        return true;
    }
    if (std::any_of(
            styles.begin(), styles.end(), [&](const StyleRule& r) { return r.kind == id; })) {
        return true;
    }
    return std::any_of(scenarios.begin(), scenarios.end(),
        [&](const Scenario& sc) { return names_message(sc.steps, name); });
}

ElementId Model::fresh_element_id(
    std::string_view base, const std::optional<ElementId>& parent) const
{
    std::string local;
    for (char c : base) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
            || c == '_') {
            local.push_back(c);
        }
    }
    if (local.empty()) {
        local = "node";
    }
    // The new last name is no element's, scenario's or line's last name anywhere, so a later move
    // into another container never meets a namesake there. Only names starting with `local` can
    // match a candidate.
    std::set<std::string_view> last_names;
    auto add_last = [&](std::string_view id) {
        if (auto last = last_name(id); last.starts_with(local)) {
            last_names.insert(last);
        }
    };
    for (const auto& e : elements) {
        add_last(e.id);
    }
    for (const auto& s : scenarios) {
        add_last(s.id);
    }
    for (const auto& r : relationships) {
        add_last(r.id);
    }
    std::string prefix = parent ? *parent + "." : "";
    for (int n = 1;; ++n) {
        std::string name = local + std::to_string(n);
        if (last_names.contains(name)) {
            continue;
        }
        std::string id = prefix + name;
        if (!id_taken(id)) {
            return id;
        }
    }
}

ViewId Model::fresh_view_id() const
{
    for (int n = 1;; ++n) {
        std::string id = "view" + std::to_string(n);
        if (!views.contains(id)) {
            return id;
        }
    }
}

std::vector<std::size_t> decorations_going(const View& view,
    const std::function<bool(std::size_t, const Decoration&)>& goes,
    const std::function<bool(std::string_view)>& element_goes)
{
    std::vector<std::size_t> out;
    std::set<std::string_view> names; // of the picked decorations, which their arrows name
    for (std::size_t i = 0; i < view.decorations.size(); ++i) {
        const Decoration& d = view.decorations[i];
        if (goes(i, d)) {
            out.push_back(i);
            if (d.name) {
                names.insert(*d.name);
            }
        }
    }
    auto gone = [&](const std::optional<DecorationEnd>& e) {
        return e && (e->decoration ? names.contains(e->id) : element_goes(e->id));
    };
    const auto picked = static_cast<std::ptrdiff_t>(out.size());
    for (std::size_t i = 0; i < view.decorations.size(); ++i) {
        const Decoration& d = view.decorations[i];
        if (d.kind == DecorationKind::Arrow && (gone(d.from) || gone(d.to))
            && !std::binary_search(out.begin(), out.begin() + picked, i)) {
            out.push_back(i);
        }
    }
    std::inplace_merge(out.begin(), out.begin() + picked, out.end());
    return out;
}

} // namespace dd
